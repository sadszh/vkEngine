#include <asset/asset_db_sqlite.hpp>
#include <sqlite/sqlite3.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <vector>
#include <string>

namespace vke_common
{
    namespace
    {
        using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
    }

    std::string AssetDBSQLite::databaseError(const std::string &operation) const
    {
        return PathToUTF8(path) + ": " + operation + ": " + sqlite3_errmsg(db);
    }

    Result<void> AssetDBSQLite::rollback(std::string error)
    {
        if (!sqlite3_get_autocommit(db))
            if (auto result = execSQL("ROLLBACK"); !result)
                error += "; " + result.error() + "; database must be discarded";
        return std::unexpected(std::move(error));
    }

    AssetDBSQLite::AssetDBSQLite(const std::filesystem::path &dbPath, AssetHandle stid)
        : AssetDBBase(dbPath, stid)
    {
        for (int i = 0; i < ASSET_CNT_FLAG; ++i)
            ids[i] = stid;
    }

    void AssetDBSQLite::clearCaches()
    {
#define VKE_CLEAR_CACHE(numericId, typeId, tp, label, cache, suffix, table, loader, field) clearAssetCache(cache);
        VKE_ASSET_TYPES(VKE_CLEAR_CACHE)
#undef VKE_CLEAR_CACHE
    }

    AssetDBSQLite::~AssetDBSQLite()
    {
        clearCaches();
        if (db)
        {
            sqlite3_close(db);
            db = nullptr;
        }
    }

    static const char *TABLE_NAMES[] = {
#define VKE_TABLE_NAME(numericId, typeId, tp, label, cache, suffix, table, loader, field) table,
        VKE_ASSET_TYPES(VKE_TABLE_NAME)
#undef VKE_TABLE_NAME
    };

    Result<void> AssetDBSQLite::execSQL(const std::string &sql)
    {
        char *errMsg = nullptr;
        const int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK)
        {
            const std::string error = PathToUTF8(path) + ": " + sql + ": " +
                                      (errMsg ? errMsg : sqlite3_errmsg(db));
            sqlite3_free(errMsg);
            return std::unexpected(error);
        }
        return {};
    }

    Result<void> AssetDBSQLite::createTables()
    {
        for (const auto &table : TABLE_NAMES)
        {
            auto result = execSQL(std::string("CREATE TABLE IF NOT EXISTS ") + table +
                                  " (id INTEGER PRIMARY KEY, data TEXT NOT NULL)");
            if (!result)
                return result;
        }
        return {};
    }

    Result<void> AssetDBSQLite::updateNextIds()
    {
        for (int type = 0; type < ASSET_CNT_FLAG; ++type)
        {
            const std::string sql = "SELECT MAX(id) FROM " + std::string(TABLE_NAMES[type]);
            sqlite3_stmt *raw = nullptr;
            const int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr);
            Statement stmt(raw, sqlite3_finalize);
            if (rc != SQLITE_OK || sqlite3_step(stmt.get()) != SQLITE_ROW)
                return std::unexpected(databaseError(sql));
            ids[type] = stID;
            if (sqlite3_column_type(stmt.get(), 0) != SQLITE_NULL)
            {
                const sqlite3_int64 maxId = sqlite3_column_int64(stmt.get(), 0);
                if (maxId >= 0)
                    ids[type] = std::max(stID, static_cast<AssetHandle>(maxId) + 1);
            }
        }
        return {};
    }

    Result<void> AssetDBSQLite::saveToDB(const std::string &table, AssetHandle id, const std::string &jsonData)
    {
        const std::string operation = "saveToDB: " + table + " asset " + std::to_string(id);
        if (id > INT64_MAX)
            return std::unexpected(PathToUTF8(path) + ": " + operation + ": id exceeds SQLite integer range");
        const std::string sql = "INSERT OR REPLACE INTO " + table + " (id, data) VALUES (?1, ?2)";
        sqlite3_stmt *raw = nullptr;
        const int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr);
        Statement stmt(raw, sqlite3_finalize);
        if (rc != SQLITE_OK)
            return std::unexpected(databaseError(operation));
        if (sqlite3_bind_int64(stmt.get(), 1, static_cast<sqlite3_int64>(id)) != SQLITE_OK ||
            sqlite3_bind_text(stmt.get(), 2, jsonData.c_str(), static_cast<int>(jsonData.size()), SQLITE_TRANSIENT) != SQLITE_OK)
            return std::unexpected(databaseError(operation));
        if (sqlite3_step(stmt.get()) != SQLITE_DONE)
            return std::unexpected(databaseError(operation));
        return {};
    }

    Result<void> AssetDBSQLite::removeFromDB(const std::string &table, AssetHandle id)
    {
        const std::string operation = "removeFromDB: " + table + " asset " + std::to_string(id);
        if (id > INT64_MAX)
            return std::unexpected(PathToUTF8(path) + ": " + operation + ": id exceeds SQLite integer range");
        const std::string sql = "DELETE FROM " + table + " WHERE id = ?1";
        sqlite3_stmt *raw = nullptr;
        const int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr);
        Statement stmt(raw, sqlite3_finalize);
        if (rc != SQLITE_OK)
            return std::unexpected(databaseError(operation));
        if (sqlite3_bind_int64(stmt.get(), 1, static_cast<sqlite3_int64>(id)) != SQLITE_OK)
            return std::unexpected(databaseError(operation));
        if (sqlite3_step(stmt.get()) != SQLITE_DONE)
            return std::unexpected(databaseError(operation));
        return {};
    }

    Result<void> AssetDBSQLite::Init()
    {
        const int rc = sqlite3_open_v2(PathToUTF8(path).c_str(), &db,
                                       SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
        Result<void> result;
        if (rc != SQLITE_OK)
            result = std::unexpected(databaseError("open database"));
        else
        {
            result = createTables();
            if (result)
                result = updateNextIds();
        }
        if (!result)
        {
            sqlite3_close(db);
            db = nullptr;
        }
        return result;
    }

    Result<void> AssetDBSQLite::ClearAll()
    {
        if (auto result = execSQL("BEGIN IMMEDIATE"); !result)
            return result;
        for (const auto &table : TABLE_NAMES)
            if (auto result = execSQL("DELETE FROM " + std::string(table)); !result)
                return rollback(result.error());
        if (auto result = execSQL("COMMIT"); !result)
            return rollback(result.error());

        clearCaches();

        for (auto &id : ids)
            id = stID;

#define VKE_CLEAR_CHANGES(numericId, typeId, tp, label, cache, suffix, table, loader, field) dirty##suffix.clear();
        VKE_ASSET_TYPES(VKE_CLEAR_CHANGES)
#undef VKE_CLEAR_CHANGES

#define VKE_CLEAR_CHANGES(numericId, typeId, tp, label, cache, suffix, table, loader, field) deleted##suffix.clear();
        VKE_ASSET_TYPES(VKE_CLEAR_CHANGES)
#undef VKE_CLEAR_CHANGES
        return {};
    }

    Result<void> AssetDBSQLite::BulkLoad(const std::filesystem::path &pth)
    {
        auto loaded = LoadJSON(pth);
        if (!loaded)
            return std::unexpected(loaded.error());
        const auto &assets = *loaded;
        if (auto valid = ValidateAssetListJSON(assets); !valid)
            return std::unexpected(PathToUTF8(pth) + ": " + valid.error());

        for (const auto &asset : assets)
            if (asset["id"].get<AssetHandle>() > INT64_MAX)
                return std::unexpected(PathToUTF8(pth) + ": asset id exceeds SQLite integer range");

        // BulkLoad only changes the in-memory layer. SyncAll/Sync* persists the
        // imported dirty entries to SQLite later.
#define CACHE_IMPORTED_ASSET(typeId, tp, cache, dirty, deleted) \
    case typeId:                                                \
        cache[id] = tp(id, asset);                              \
        dirty.insert(id);                                       \
        deleted.erase(id);                                      \
        break;

        for (const auto &asset : assets)
        {
            const int type = asset["type"].get<int>();
            const AssetHandle id = asset["id"].get<AssetHandle>();
            switch (type)
            {
#define VKE_IMPORT_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) CACHE_IMPORTED_ASSET(typeId, tp, cache, dirty##suffix, deleted##suffix)
                VKE_ASSET_TYPES(VKE_IMPORT_ASSET)
#undef VKE_IMPORT_ASSET
            }
            ids[type] = std::max(ids[type], id + 1);
        }

#undef CACHE_IMPORTED_ASSET
        return {};
    }

    Result<void> AssetDBSQLite::SyncAll()
    {
        if (auto result = execSQL("BEGIN IMMEDIATE"); !result)
            return result;
#define VKE_FLUSH_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) \
    if (auto result = flushChanges(table, cache, dirty##suffix, deleted##suffix); !result) \
        return rollback(result.error());
        VKE_ASSET_TYPES(VKE_FLUSH_ASSET)
#undef VKE_FLUSH_ASSET
        if (auto result = execSQL("COMMIT"); !result)
            return rollback(result.error());

#define VKE_CLEAR_CHANGES(numericId, typeId, tp, label, cache, suffix, table, loader, field) dirty##suffix.clear();
        VKE_ASSET_TYPES(VKE_CLEAR_CHANGES)
#undef VKE_CLEAR_CHANGES

#define VKE_CLEAR_CHANGES(numericId, typeId, tp, label, cache, suffix, table, loader, field) deleted##suffix.clear();
        VKE_ASSET_TYPES(VKE_CLEAR_CHANGES)
#undef VKE_CLEAR_CHANGES
        return {};
    }

    template <typename T>
    static Result<T> parseAssetRecord(const char *raw, int size, AssetHandle id)
    {
        if (!raw || size <= 0)
            return std::unexpected("empty JSON record");
        auto json = nlohmann::json::parse(raw, raw + size, nullptr, false);
        if (json.is_discarded())
            return std::unexpected("invalid JSON");
        if (auto valid = ValidateAssetJSON(json); !valid)
            return std::unexpected(valid.error());
        if (json["type"].get<AssetType>() != T::type || json["id"].get<AssetHandle>() != id)
            return std::unexpected("JSON type or id does not match the database record");
        return T(id, json);
    }

    template <typename T>
    Result<bool> AssetDBSQLite::loadAssetFromDB(const std::string &table, AssetHandle id, T &outAsset)
    {
        if (id > INT64_MAX)
            return false;
        const std::string operation = "read " + table + " asset " + std::to_string(id);
        const std::string sql = "SELECT data FROM " + table + " WHERE id = ?1";
        sqlite3_stmt *raw = nullptr;
        const int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr);
        Statement stmt(raw, sqlite3_finalize);
        if (rc != SQLITE_OK)
            return std::unexpected(databaseError(operation));
        if (sqlite3_bind_int64(stmt.get(), 1, static_cast<sqlite3_int64>(id)) != SQLITE_OK)
            return std::unexpected(databaseError(operation));
        const int step = sqlite3_step(stmt.get());
        if (step == SQLITE_DONE)
            return false;
        if (step != SQLITE_ROW)
            return std::unexpected(databaseError(operation));
        auto parsed = parseAssetRecord<T>(reinterpret_cast<const char *>(sqlite3_column_text(stmt.get(), 0)),
                                          sqlite3_column_bytes(stmt.get(), 0), id);
        if (!parsed)
            return std::unexpected(PathToUTF8(path) + ": " + operation + ": " + parsed.error());
        outAsset = std::move(*parsed);
        return true;
    }

    template <typename T>
    Result<void> AssetDBSQLite::loadCleanAssetsFromDB(const std::string &table, std::map<AssetHandle, T> &cache,
                                                      const std::set<AssetHandle> &deleted)
    {
        const std::string sql = "SELECT id, data FROM " + table;
        sqlite3_stmt *raw = nullptr;
        const int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr);
        Statement stmt(raw, sqlite3_finalize);
        if (rc != SQLITE_OK)
            return std::unexpected(databaseError(sql));
        int step;
        while ((step = sqlite3_step(stmt.get())) == SQLITE_ROW)
        {
            const AssetHandle id = static_cast<AssetHandle>(sqlite3_column_int64(stmt.get(), 0));
            if (cache.contains(id) || deleted.contains(id))
                continue;
            auto parsed = parseAssetRecord<T>(reinterpret_cast<const char *>(sqlite3_column_text(stmt.get(), 1)),
                                              sqlite3_column_bytes(stmt.get(), 1), id);
            if (!parsed)
                return std::unexpected(PathToUTF8(path) + ": read " + table + " asset " +
                                       std::to_string(id) + ": " + parsed.error());
            cache.emplace(id, std::move(*parsed));
        }
        if (step != SQLITE_DONE)
            return std::unexpected(databaseError(sql));
        return {};
    }

    template <typename T>
    Result<void> AssetDBSQLite::flushChanges(const std::string &table, std::map<AssetHandle, T> &cache,
                                             const std::set<AssetHandle> &dirty,
                                             const std::set<AssetHandle> &deleted)
    {
        for (const AssetHandle id : dirty)
            if (auto result = saveToDB(table, id, cache.at(id).ToJSON().dump()); !result)
                return result;
        for (const AssetHandle id : deleted)
            if (auto result = removeFromDB(table, id); !result)
                return result;
        return {};
    }

#define VKE_INSTANTIATE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) template Result<bool> AssetDBSQLite::loadAssetFromDB<tp>(const std::string &, AssetHandle, tp &);
    VKE_ASSET_TYPES(VKE_INSTANTIATE_ASSET)
#undef VKE_INSTANTIATE_ASSET

#define VKE_INSTANTIATE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) template Result<void> AssetDBSQLite::loadCleanAssetsFromDB<tp>(const std::string &, std::map<AssetHandle, tp> &, const std::set<AssetHandle> &);
    VKE_ASSET_TYPES(VKE_INSTANTIATE_ASSET)
#undef VKE_INSTANTIATE_ASSET

#define VKE_INSTANTIATE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) template Result<void> AssetDBSQLite::flushChanges<tp>(const std::string &, std::map<AssetHandle, tp> &, const std::set<AssetHandle> &, const std::set<AssetHandle> &);
    VKE_ASSET_TYPES(VKE_INSTANTIATE_ASSET)
#undef VKE_INSTANTIATE_ASSET

}
