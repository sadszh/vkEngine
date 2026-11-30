#include <asset/asset_db_json.hpp>

namespace vke_common
{
    Result<void> AssetDBJSON::ClearAll()
    {
#define VKE_CLEAR_CACHE(numericId, typeId, tp, label, cache, suffix, table, loader, field) clearAssetCache(cache);
        VKE_ASSET_TYPES(VKE_CLEAR_CACHE)
#undef VKE_CLEAR_CACHE
        for (auto &id : ids)
            id = stID;
        return {};
    }

#define LOAD_LUT_CASE(tpid, tp, assets)          \
    case tpid:                                   \
        assets[id] = tp(id, asset);              \
        ids[type] = std::max(ids[type], id + 1); \
        break;

    Result<void> AssetDBJSON::bulkLoad(const std::filesystem::path &pth)
    {
        auto loaded = LoadJSON(pth);
        if (!loaded)
            return std::unexpected(loaded.error());
        const auto &json = *loaded;
        if (auto valid = ValidateAssetListJSON(json); !valid)
            return std::unexpected(PathToUTF8(pth) + ": " + valid.error());
        for (const auto &asset : json)
        {
            AssetType type = asset["type"];
            AssetHandle id = asset["id"];
            switch (type)
            {
#define VKE_LOAD_JSON(numericId, typeId, tp, label, cache, suffix, table, loader, field) LOAD_LUT_CASE(typeId, tp, cache)
                VKE_ASSET_TYPES(VKE_LOAD_JSON)
#undef VKE_LOAD_JSON
            default:
                break;
            }
        }
        return {};
    }

#define ASSET_TO_JSON(cache)                \
    for (auto &kv : cache)                  \
        if (kv.first >= CUSTOM_ASSET_ID_ST) \
            ret.push_back(kv.second.ToJSON());

    Result<void> AssetDBJSON::saveAll(const std::filesystem::path &pth)
    {
        nlohmann::json ret = nlohmann::json::array();

#define VKE_SAVE_JSON(numericId, typeId, tp, label, cache, suffix, table, loader, field) ASSET_TO_JSON(cache)
        VKE_BATCH_ASSET_TYPES(VKE_SAVE_JSON)
#undef VKE_SAVE_JSON
        for (auto &kv : sceneCache)
            ret.push_back(kv.second.ToJSON());

        const std::string data = ret.dump(4);
        auto temporary = pth;
        temporary += ".tmp";
        std::ofstream ofs(temporary, std::ios::out | std::ios::binary | std::ios::noreplace);
        if (!ofs)
            return std::unexpected(PathToUTF8(temporary) + ": cannot create temporary asset database");
        ofs << data;
        ofs.close();
        std::string error;
        if (ofs.fail())
            error = PathToUTF8(temporary) + ": failed to write asset database";
        else
        {
            std::error_code replaceError;
            std::filesystem::rename(temporary, pth, replaceError);
            if (!replaceError)
                return {};
            error = PathToUTF8(pth) + ": replace asset database: " + replaceError.message();
        }

        std::error_code cleanupError;
        std::filesystem::remove(temporary, cleanupError);
        if (cleanupError)
            error += "; remove temporary file: " + cleanupError.message();
        return std::unexpected(std::move(error));
    }
}
