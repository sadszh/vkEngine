#pragma once
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_link_build.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <DetourTileCache.h>
#include <DetourTileCacheBuilder.h>
#include <memory>
#include <map>

namespace vke_navmesh
{
    struct NavMeshLayerCompressor final : dtTileCacheCompressor
    {
        int maxCompressedSize(int size) override;
        dtStatus compress(const unsigned char *source, int size, unsigned char *target,
                          int capacity, int *written) override;
        dtStatus decompress(const unsigned char *source, int size, unsigned char *target,
                            int capacity, int *written) override;
    };

    struct NavMeshCacheProcess final : dtTileCacheMeshProcess
    {
        std::map<NavTileKey, std::vector<NavSurfaceInfo>> surfaceInfosByTile;
        const NavLinksByTile *linksByTile = nullptr;
        NavLinkBuildData linkBuildData;

        void process(dtNavMeshCreateParams *params, unsigned char *areas, unsigned short *flags) override;
    };

    struct NavMeshTileCache
    {
        dtTileCacheAlloc allocator;
        NavMeshLayerCompressor compressor;
        NavMeshCacheProcess process;
        std::unique_ptr<dtTileCache, decltype(&dtFreeTileCache)> cache{dtAllocTileCache(), dtFreeTileCache};

        vke_common::Result<void> Init(const NavMeshBuildSettings &settings, float height, float radius, float climb, int maxTiles);
    };
}
