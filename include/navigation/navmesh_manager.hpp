#pragma once
#include <navigation/navmesh_query.hpp>
#include <navigation/navmesh_state.hpp>
#include <navigation/navmesh_obstacle.hpp>
#include <common.hpp>
#include <DetourNavMeshQuery.h>
#include <unordered_map>
#include <entt/entity/fwd.hpp>

namespace vke_navmesh
{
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
        void RegisterAgent(uint32_t id, entt::entity entity);
        void UnregisterAgent(uint32_t id, entt::entity entity);
        void UpdateAgents(entt::registry &registry, float dt);
        void Clear() { meshes.clear(); }
        vke_common::Result<ObstacleHandle> AddObstacle(uint32_t id, const NavObstacle &obstacle);
        vke_common::Result<void> RemoveObstacle(uint32_t id, ObstacleHandle handle);
        vke_common::Result<void> SetLinkEnabled(uint32_t id, uint32_t linkId, bool enabled);
        const NavMeshState *GetAgentMesh(uint32_t id, vke_common::AssetHandle agent) const;
        vke_common::Result<bool> SamplePosition(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter = {});
        vke_common::Result<NavPath> FindPath(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter = {});
        vke_common::Result<bool> Raycast(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, NavRaycast &hit, const dtQueryFilter &filter = {});

    private:
        static NavMeshManager *instance;
        NavMeshManager() = default;
        ~NavMeshManager() = default;
        NavMeshManager(const NavMeshManager &) = delete;
        NavMeshManager &operator=(const NavMeshManager &) = delete;

        std::unordered_map<uint32_t, NavMeshState> meshes;
        uint64_t nextGeneration = 1;
        ObstacleHandle nextObstacle = 1;
        vke_common::Result<const NavMeshState *> getMeshForQuery(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent) const;
    };
}
