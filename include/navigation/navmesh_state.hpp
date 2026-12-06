#pragma once
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_obstacle.hpp>
#include <navigation/navmesh_link_build.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>
#include <memory>
#include <unordered_map>
#include <vector>

namespace vke_navmesh
{
    class NavMeshState
    {
        friend class NavMeshManager;

        struct Registration
        {
            struct Tile
            {
                int x, y, layer;
                dtCompressedTileRef cacheRef = 0;
            };
            size_t users = 1;
            std::vector<Tile> tiles;
        };

        std::unique_ptr<dtNavMesh, decltype(&dtFreeNavMesh)> mesh{nullptr, dtFreeNavMesh};
        std::unique_ptr<dtNavMeshQuery, decltype(&dtFreeNavMeshQuery)> query{nullptr, dtFreeNavMeshQuery};
        std::unique_ptr<NavMeshTileCache> tileCache;
        vke_common::AssetHandle agent = 0;
        NavMeshBuildSettings settings;
        std::unordered_map<vke_common::AssetHandle, Registration> resources;

        struct Obstacle
        {
            NavObstacle data;
            dtObstacleRef ref = 0;
        };
        std::unordered_map<ObstacleHandle, Obstacle> obstacles;
        NavLinksByTile linksByTile;
        struct LinkLocation
        {
            NavTileKey tile;
            size_t index;
        };
        std::unordered_map<uint32_t, LinkLocation> links;

        vke_common::Result<void> flushObstacles();
        vke_common::Result<void> attachObstacle(Obstacle &obstacle);
        vke_common::Result<void> detachObstacles();
        vke_common::Result<void> attachObstacles();
        void removeTiles(const Registration &registration);
    };
}
