#pragma once
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_links.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <DetourTileCache.h>
#include <DetourTileCacheBuilder.h>
#include <DetourNavMeshBuilder.h>
#include <cstring>
#include <memory>
#include <map>

namespace vke_navmesh
{
    struct NavMeshLayerCompressor final : dtTileCacheCompressor
    {
        int maxCompressedSize(int size) override { return size * 2; }
        dtStatus compress(const unsigned char *source, int size, unsigned char *target,
                          int capacity, int *written) override
        {
            *written = 0;
            for (int i = 0; i < size;)
            {
                int count = 1;
                while (count < 255 && i + count < size && source[i + count] == source[i])
                    ++count;
                if (*written + 2 > capacity)
                    return DT_FAILURE | DT_BUFFER_TOO_SMALL;
                target[(*written)++] = static_cast<unsigned char>(count);
                target[(*written)++] = source[i];
                i += count;
            }
            return DT_SUCCESS;
        }
        dtStatus decompress(const unsigned char *source, int size, unsigned char *target,
                            int capacity, int *written) override
        {
            *written = 0;
            if (size % 2 != 0)
                return DT_FAILURE | DT_INVALID_PARAM;
            for (int i = 0; i < size; i += 2)
            {
                const int count = source[i];
                if (!count || count > capacity - *written)
                    return DT_FAILURE | DT_INVALID_PARAM;
                std::memset(target + *written, source[i + 1], count);
                *written += count;
            }
            return DT_SUCCESS;
        }
    };

    struct NavMeshCacheProcess final : dtTileCacheMeshProcess
    {
        std::map<NavTileKey, std::vector<NavSurfaceInfo>> surfaceInfosByTile;
        const NavLinksByTile *linksByTile = nullptr;
        NavLinkBuildData linkBuildData;

        void process(dtNavMeshCreateParams *params, unsigned char *areas, unsigned short *flags) override
        {
            const auto &surfaceInfoTable = surfaceInfosByTile.at({params->tileX, params->tileY, params->tileLayer});
            for (int i = 0; i < params->polyCount; ++i)
            {
                const auto &surfaceInfo = surfaceInfoTable[areas[i] - 1];
                areas[i] = surfaceInfo.area;
                flags[i] = surfaceInfo.flags;
            }
            if (linksByTile)
                if (auto found = linksByTile->find({params->tileX, params->tileY, params->tileLayer}); found != linksByTile->end())
                    linkBuildData.Apply(*params, found->second);
        }
    };

    struct NavMeshTileCache
    {
        dtTileCacheAlloc allocator;
        NavMeshLayerCompressor compressor;
        NavMeshCacheProcess process;
        std::unique_ptr<dtTileCache, decltype(&dtFreeTileCache)> cache{dtAllocTileCache(), dtFreeTileCache};

        bool Init(const NavMeshBuildSettings &settings, float height, float radius, float climb, int maxTiles)
        {
            dtTileCacheParams params{};
            params.cs = settings.cellSize;
            params.ch = settings.cellHeight;
            params.width = params.height = settings.tileSize;
            params.walkableHeight = height;
            params.walkableRadius = radius;
            params.walkableClimb = climb;
            params.maxSimplificationError = settings.maxSimplificationError / settings.cellSize;
            params.maxTiles = maxTiles;
            params.maxObstacles = 128;
            return cache && dtStatusSucceed(cache->init(&params, &allocator, &compressor, &process));
        }
    };
}
