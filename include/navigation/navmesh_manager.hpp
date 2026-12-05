#pragma once
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>
#include <memory>
#include <unordered_map>

namespace vke_navmesh
{
    enum class PathStatus : int32_t
    {
        Failed,
        Complete,
        Partial
    };
    struct NavLinkTraversal
    {
        uint32_t linkId;
        uint32_t entryPointIndex;
        uint32_t exitPointIndex;
    };
    struct NavPath
    {
        PathStatus status = PathStatus::Failed;
        std::vector<glm::vec3> points;
        std::vector<NavLinkTraversal> traversals;
    };
    struct NavRaycast
    {
        bool blocked = false;
        glm::vec3 position{0};
        glm::vec3 normal{0};
    };

    using ObstacleHandle = uint64_t;
    enum class ObstacleShape : int32_t
    {
        Box,
        Cylinder,
        OrientedBox
    };

    struct NavObstacle
    {
        ObstacleShape shape = ObstacleShape::Box;
        glm::vec3 center{0};
        glm::vec3 halfExtents{0.5f};
        float yRadians = 0;
    };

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

    class NavMeshManager
    {
    public:
        static NavMeshManager *GetInstance() { return instance; }

        static NavMeshManager *Init()
        {
            instance = new NavMeshManager();
            return instance;
        }

        static void Dispose()
        {
            delete instance;
            instance = nullptr;
        }

        vke_common::Result<void> Register(const NavMeshTilesData &data);
        void Unregister(uint32_t id, vke_common::AssetHandle resource);
        void Clear() { meshes.clear(); }
        vke_common::Result<ObstacleHandle> AddObstacle(uint32_t id, const NavObstacle &obstacle);
        vke_common::Result<void> RemoveObstacle(uint32_t id, ObstacleHandle handle);
        vke_common::Result<void> SetLinkEnabled(uint32_t id, uint32_t linkId, bool enabled);
        bool MatchesAgent(uint32_t id, vke_common::AssetHandle agent) const;
        vke_common::Result<glm::vec3> SamplePosition(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent, const dtQueryFilter &filter = {});
        vke_common::Result<NavPath> FindPath(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter = {});
        vke_common::Result<NavRaycast> Raycast(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter = {});

    private:
        static NavMeshManager *instance;
        NavMeshManager() = default;
        ~NavMeshManager() = default;
        NavMeshManager(const NavMeshManager &) = delete;
        NavMeshManager &operator=(const NavMeshManager &) = delete;

        std::unordered_map<uint32_t, NavMeshState> meshes;
        ObstacleHandle nextObstacle = 1;
        vke_common::Result<dtNavMeshQuery *> getQuery(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent);
    };
}
