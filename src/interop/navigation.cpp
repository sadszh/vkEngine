#include <interop/navigation.hpp>
#include <interop/entity_access.hpp>
#include <component/navmesh_agent.hpp>
#include <component/navmesh_obstacle.hpp>
#include <navigation/navmesh_manager.hpp>
#include <logger.hpp>
#include <scene.hpp>

namespace vke_interop
{
    NavQueryFilterReference *VKE_INTEROP_CDECL CreateNavQueryFilter()
    {
        return NavQueryFilterReference::Create(std::make_shared<dtQueryFilter>());
    }

    float VKE_INTEROP_CDECL GetNavAreaCost(const NavQueryFilterReference *reference, int32_t area)
    {
        return reference->owner->getAreaCost(area);
    }

    void VKE_INTEROP_CDECL SetNavAreaCost(const NavQueryFilterReference *reference, int32_t area, float cost)
    {
        reference->owner->setAreaCost(area, cost);
    }

    uint16_t VKE_INTEROP_CDECL GetNavIncludeFlags(const NavQueryFilterReference *reference)
    {
        return reference->owner->getIncludeFlags();
    }

    void VKE_INTEROP_CDECL SetNavIncludeFlags(const NavQueryFilterReference *reference, uint16_t flags)
    {
        reference->owner->setIncludeFlags(flags);
    }

    uint16_t VKE_INTEROP_CDECL GetNavExcludeFlags(const NavQueryFilterReference *reference)
    {
        return reference->owner->getExcludeFlags();
    }

    void VKE_INTEROP_CDECL SetNavExcludeFlags(const NavQueryFilterReference *reference, uint16_t flags)
    {
        reference->owner->setExcludeFlags(flags);
    }

    static const dtQueryFilter &GetNavQueryFilter(const NavQueryFilterReference *reference)
    {
        static const dtQueryFilter defaultFilter;
        return reference ? *reference->owner : defaultFilter;
    }

    static NavPathReference *createNavPathReference(vke_common::Result<vke_navmesh::NavPath> path)
    {
        return NavPathReference::Create(path ? std::make_shared<const vke_navmesh::NavPath>(std::move(*path))
                                             : std::make_shared<const vke_navmesh::NavPath>());
    }

    int32_t VKE_INTEROP_CDECL GetNavPathStatus(const NavPathReference *reference)
    {
        return static_cast<int32_t>(reference->owner->status);
    }

    int32_t VKE_INTEROP_CDECL GetNavPathPointCount(const NavPathReference *reference)
    {
        return static_cast<int32_t>(reference->owner->points.size());
    }

    void VKE_INTEROP_CDECL GetNavPathPoint(const NavPathReference *reference, uint32_t index, Vector3<float> *point)
    {
        const auto &value = reference->owner->points[index];
        *point = {value.x, value.y, value.z};
    }

    int32_t VKE_INTEROP_CDECL GetNavPathTraversalCount(const NavPathReference *reference)
    {
        return static_cast<int32_t>(reference->owner->traversals.size());
    }

    void VKE_INTEROP_CDECL GetNavPathTraversal(const NavPathReference *reference, uint32_t index, vke_navmesh::NavLinkTraversal *traversal)
    {
        static_assert(sizeof(vke_navmesh::NavLinkTraversal) == 3 * sizeof(uint32_t));
        static_assert(offsetof(vke_navmesh::NavLinkTraversal, linkId) == 0 &&
                      offsetof(vke_navmesh::NavLinkTraversal, entryPointIndex) == 4 &&
                      offsetof(vke_navmesh::NavLinkTraversal, exitPointIndex) == 8);
        *traversal = reference->owner->traversals[index];
    }

    NavPathReference *VKE_INTEROP_CDECL NavFindPath(uint32_t id, const Vector3<float> *start, const Vector3<float> *end,
                                                    const Vector3<float> *extent, const NavQueryFilterReference *reference)
    {
        const auto &filter = GetNavQueryFilter(reference);
        return createNavPathReference(vke_navmesh::NavMeshManager::GetInstance()->FindPath(id,
                                                                                           {start->x, start->y, start->z}, {end->x, end->y, end->z}, {extent->x, extent->y, extent->z}, filter));
    }

    static vke_component::NavMeshAgent *getAgent(uint32_t entity)
    {
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        return registry.try_get<vke_component::NavMeshAgent>(static_cast<entt::entity>(entity));
    }

    int32_t VKE_INTEROP_CDECL NavAgentSetDestination(uint32_t entity, const Vector3<float> *end,
                                                     const Vector3<float> *extent, const NavQueryFilterReference *reference)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        auto result = agent->SetDestination({end->x, end->y, end->z}, {extent->x, extent->y, extent->z}, GetNavQueryFilter(reference));
        return result && *result;
    }

    int32_t VKE_INTEROP_CDECL NavAgentStop(uint32_t entity)
    {
        auto *agent = getAgent(entity);
        if (agent)
            agent->Stop();
        return agent != nullptr;
    }

    int32_t VKE_INTEROP_CDECL NavAgentGetMoveState(uint32_t entity)
    {
        auto *agent = getAgent(entity);
        return agent ? static_cast<int32_t>(agent->GetMoveState()) : -1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentGetPosition(uint32_t entity, int32_t pathCorner, Vector3<float> *point)
    {
        auto *agent = getAgent(entity);
        glm::vec3 position;
        if (!agent || !agent->GetPositionSuggestion(pathCorner != 0, position))
            return 0;
        *point = {position.x, position.y, position.z};
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentGetMaxSpeed(uint32_t entity, float *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->maxSpeed;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentSetMaxSpeed(uint32_t entity, float value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->maxSpeed = value;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentGetMaxAcceleration(uint32_t entity, float *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->maxAcceleration;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentSetMaxAcceleration(uint32_t entity, float value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->maxAcceleration = value;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentGetStoppingDistance(uint32_t entity, float *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->stoppingDistance;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentSetStoppingDistance(uint32_t entity, float value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->stoppingDistance = value;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentGetAvoidanceEnabled(uint32_t entity, int32_t *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->avoidanceEnabled;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavAgentSetAvoidanceEnabled(uint32_t entity, int32_t value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->avoidanceEnabled = value != 0;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL NavSamplePosition(uint32_t id, const Vector3<float> *position, const Vector3<float> *extent, Vector3<float> *point, const NavQueryFilterReference *reference)
    {
        if (!position || !extent || !point)
            return 0;
        *point = {};
        const auto &filter = GetNavQueryFilter(reference);
        glm::vec3 projected;
        auto result = vke_navmesh::NavMeshManager::GetInstance()->SamplePosition(id,
                                                                                 {position->x, position->y, position->z}, {extent->x, extent->y, extent->z}, projected, filter);
        if (!result || !*result)
            return 0;
        *point = {projected.x, projected.y, projected.z};
        return 1;
    }
    int32_t VKE_INTEROP_CDECL NavRaycast(uint32_t id, const Vector3<float> *start, const Vector3<float> *end,
                                         const Vector3<float> *extent, Vector3<float> *point, Vector3<float> *normal, int32_t *blocked, const NavQueryFilterReference *reference)
    {
        if (!start || !end || !extent || !point || !normal || !blocked)
            return 0;
        *point = {};
        *normal = {};
        *blocked = 0;
        const auto &filter = GetNavQueryFilter(reference);
        vke_navmesh::NavRaycast hit;
        auto result = vke_navmesh::NavMeshManager::GetInstance()->Raycast(id,
                                                                          {start->x, start->y, start->z}, {end->x, end->y, end->z}, {extent->x, extent->y, extent->z}, hit, filter);
        if (!result || !*result)
            return 0;
        *point = {hit.position.x, hit.position.y, hit.position.z};
        *normal = {hit.normal.x, hit.normal.y, hit.normal.z};
        *blocked = hit.blocked;
        return 1;
    }

    uint64_t VKE_INTEROP_CDECL NavAddObstacle(uint32_t id, int32_t shape,
                                              const Vector3<float> *center, const Vector3<float> *halfExtents, float yRadians)
    {
        if (!center || !halfExtents)
            return 0;
        auto result = vke_navmesh::NavMeshManager::GetInstance()->AddObstacle(id,
                                                                              {static_cast<vke_navmesh::ObstacleShape>(shape),
                                                                               {center->x, center->y, center->z},
                                                                               {halfExtents->x, halfExtents->y, halfExtents->z},
                                                                               yRadians});
        if (!result)
        {
            VKE_LOG_ERROR("Navigation.AddObstacle: {}", result.error());
            return 0;
        }
        return *result;
    }

    int32_t VKE_INTEROP_CDECL NavRemoveObstacle(uint32_t id, uint64_t handle)
    {
        return vke_navmesh::NavMeshManager::GetInstance()->RemoveObstacle(id, handle).has_value();
    }

    int32_t VKE_INTEROP_CDECL NavSetLinkEnabled(uint32_t id, uint32_t linkId, int32_t enabled)
    {
        return vke_navmesh::NavMeshManager::GetInstance()->SetLinkEnabled(id, linkId, enabled != 0).has_value();
    }

    int32_t VKE_INTEROP_CDECL NavGetObstacleEnabled(uint32_t entity)
    {
        if (!IsEntityValid(entity))
            return -1;
        auto *obstacle = vke_common::SceneManager::GetInstance()->registry.try_get<vke_component::NavMeshObstacle>(static_cast<entt::entity>(entity));
        return obstacle ? int32_t(obstacle->IsEnabled()) : -1;
    }

    int32_t VKE_INTEROP_CDECL NavSetObstacleEnabled(uint32_t entity, int32_t enabled)
    {
        if (!IsEntityValid(entity))
            return 0;
        auto *obstacle = vke_common::SceneManager::GetInstance()->registry.try_get<vke_component::NavMeshObstacle>(static_cast<entt::entity>(entity));
        if (!obstacle)
            return 0;
        return obstacle->SetEnabled(enabled != 0).has_value();
    }
}
