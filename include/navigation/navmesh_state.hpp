#pragma once
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_query.hpp>
#include <navigation/navmesh_obstacle.hpp>
#include <navigation/navmesh_link_build.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <entt/entity/sparse_set.hpp>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>
#include <DetourObstacleAvoidance.h>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vke_component
{
    class NavMeshAgent;
}

namespace vke_navmesh
{
    inline constexpr int MaxNavPathPolys = 4096;
    struct NavCorridorResult
    {
        int count;
        bool partial;
    };

    class NavMeshState
    {
        friend class NavMeshManager;

    public:
        dtNavMeshQuery &Query() const { return *query; }
        static bool ValidQueryBounds(const glm::vec3 &position, const glm::vec3 &extent);
        vke_common::Result<bool> SamplePosition(const glm::vec3 &position, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter) const;
        vke_common::Result<NavPath> FindPath(const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter) const;
        vke_common::Result<bool> Raycast(const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, NavRaycast &hit, const dtQueryFilter &filter) const;
        vke_common::Result<NavCorridorResult> FindCorridor(const glm::vec3 &start, const glm::vec3 &end,
                                                           const glm::vec3 &extent, const dtQueryFilter &filter,
                                                           std::span<dtPolyRef> path, glm::vec3 &from, glm::vec3 &to) const;
        uint64_t Generation() const { return generation; }
        uint64_t Revision() const { return revision; }

    private:
        entt::sparse_set agentEntities;
        using Cell = std::pair<int64_t, int64_t>;
        static size_t hashCell(const Cell &cell);
        // Pointer contents are rebuilt before use in each updateAgents call; only storage capacity is reused.
        // NavMeshAgent storage must not be structurally modified during that call. Do not dereference these pointers between calls.
        std::vector<vke_component::NavMeshAgent *> followers;
        std::unordered_map<Cell, std::vector<vke_component::NavMeshAgent *>, decltype(&hashCell)> buckets{0, hashCell};
        std::unique_ptr<dtObstacleAvoidanceQuery, decltype(&dtFreeObstacleAvoidanceQuery)> avoidance{nullptr, dtFreeObstacleAvoidanceQuery};
        void updateAgents(entt::registry &registry, float dt);
        bool unused() const { return agentEntities.empty() && resources.empty() && obstacles.empty(); }
        uint64_t generation = 0;
        uint64_t revision = 0;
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

        vke_common::Result<dtPolyRef> nearestPoly(const glm::vec3 &position, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter) const;
        vke_common::Result<void> flushObstacles();
        vke_common::Result<void> attachObstacle(Obstacle &obstacle);
        vke_common::Result<void> detachObstacles();
        vke_common::Result<void> attachObstacles();
        void removeTiles(const Registration &registration);
    };
}
