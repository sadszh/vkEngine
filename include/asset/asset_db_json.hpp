#ifndef ASSET_DB_JSON_H
#define ASSET_DB_JSON_H

#include <asset/asset.hpp>
#include <asset/asset_db.hpp>

namespace vke_common
{

#define DBJSON_GET_ASSET_FUNC(tp, cache)                  \
protected:                                                \
    virtual Result<tp *> get##tp(AssetHandle id) override \
    {                                                     \
        auto it = cache.find(id);                         \
        if (it != cache.end())                            \
            return &it->second;                           \
        return nullptr;                                   \
    }                                                     \
                                                          \
public:

#define DBJSON_SET_ASSET_FUNC(tp, cache)              \
    virtual void Set##tp(tp &&asset) override         \
    {                                                 \
        const AssetHandle id = asset.id;              \
        cache.insert_or_assign(id, std::move(asset)); \
    }

#define DBJSON_SYNC_ASSET_FUNC(tp, cache) \
    virtual Result<void> Sync##tp(AssetHandle id) override { return std::unexpected("JSON asset database does not support syncing a single asset"); }

#define DBJSON_CREATE_ASSET_FUNC(tp, cache)              \
    virtual AssetHandle Create##tp(tp &&asset) override  \
    {                                                    \
        AssetHandle newId = ids[tp::type]++;             \
        asset.id = newId;                                \
        cache.insert_or_assign(newId, std::move(asset)); \
        return newId;                                    \
    }

#define DBJSON_REMOVE_ASSET_FUNC(tp, cache)          \
    virtual void Remove##tp(AssetHandle id) override \
    {                                                \
        eraseCachedAsset(cache, id);                 \
    }

#define DBJSON_ITERATE_ASSET_FUNC(tp, cache)                                      \
    virtual Result<void> Iterate##tp(std::function<void(const tp &)> op) override \
    {                                                                             \
        for (auto &kv : cache)                                                    \
            op(kv.second);                                                        \
        return {};                                                                \
    }

#define DBJSON_MARKDIRTY_ASSET_FUNC(tp) \
    virtual void MarkDirty##tp(AssetHandle id) override {}

#define DBJSON_ASSET_OP_FUNCS(tp, cache) \
    DBJSON_GET_ASSET_FUNC(tp, cache)     \
    DBJSON_SET_ASSET_FUNC(tp, cache)     \
    DBJSON_SYNC_ASSET_FUNC(tp, cache)    \
    DBJSON_CREATE_ASSET_FUNC(tp, cache)  \
    DBJSON_REMOVE_ASSET_FUNC(tp, cache)  \
    DBJSON_ITERATE_ASSET_FUNC(tp, cache) \
    DBJSON_MARKDIRTY_ASSET_FUNC(tp)

    class AssetDBJSON : public AssetDBBase
    {
        friend class AssetManager;

    public:
        AssetDBJSON(const std::filesystem::path &pth, AssetHandle stid = 1)
            : AssetDBBase(pth, stid)
        {
            for (int i = 0; i < ASSET_CNT_FLAG; ++i)
                ids[i] = stid;
        }

        virtual ~AssetDBJSON() { (void)ClearAll(); }

        virtual Result<void> Init() override { return bulkLoad(path); }
        virtual Result<void> ClearAll() override;
        virtual Result<void> BulkLoad(const std::filesystem::path &pth) override { return bulkLoad(pth); }
        virtual Result<void> SyncAll() override { return saveAll(path); }

#define VKE_DECLARE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) DBJSON_ASSET_OP_FUNCS(tp, cache)
        VKE_ASSET_TYPES(VKE_DECLARE_ASSET)
#undef VKE_DECLARE_ASSET

    private:
        AssetHandle ids[ASSET_CNT_FLAG] = {};
#define VKE_ASSET_CACHE(numericId, typeId, tp, label, cache, suffix, table, loader, field) std::map<AssetHandle, tp> cache;
        VKE_ASSET_TYPES(VKE_ASSET_CACHE)
#undef VKE_ASSET_CACHE

        Result<void> bulkLoad(const std::filesystem::path &pth);
        Result<void> saveAll(const std::filesystem::path &pth);
    };
}

#endif
