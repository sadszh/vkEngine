#ifndef INTEROP_NAVIGATION_H
#define INTEROP_NAVIGATION_H

#include <cstdint>
#include <memory>
#include <interop/interop.hpp>
#include <interop/math.hpp>
#include <interop/native_reference.hpp>

class dtQueryFilter;
namespace vke_navmesh
{
    struct NavLinkTraversal;
    struct NavPath;
}

namespace vke_interop
{
    using NavPathReference = SharedReference<std::shared_ptr<const vke_navmesh::NavPath>>;
    using NavQueryFilterReference = SharedReference<std::shared_ptr<dtQueryFilter>>;

    using CreateNavQueryFilterFn = NavQueryFilterReference *(VKE_INTEROP_CDECL *)();
    using GetNavAreaCostFn = float(VKE_INTEROP_CDECL *)(const NavQueryFilterReference *, int32_t);
    using SetNavAreaCostFn = void(VKE_INTEROP_CDECL *)(const NavQueryFilterReference *, int32_t, float);
    using GetNavIncludeFlagsFn = uint16_t(VKE_INTEROP_CDECL *)(const NavQueryFilterReference *);
    using SetNavIncludeFlagsFn = void(VKE_INTEROP_CDECL *)(const NavQueryFilterReference *, uint16_t);
    using GetNavExcludeFlagsFn = uint16_t(VKE_INTEROP_CDECL *)(const NavQueryFilterReference *);
    using SetNavExcludeFlagsFn = void(VKE_INTEROP_CDECL *)(const NavQueryFilterReference *, uint16_t);
    using GetNavPathStatusFn = int32_t(VKE_INTEROP_CDECL *)(const NavPathReference *);
    using GetNavPathPointCountFn = int32_t(VKE_INTEROP_CDECL *)(const NavPathReference *);
    using GetNavPathPointFn = void(VKE_INTEROP_CDECL *)(const NavPathReference *, uint32_t, Vector3<float> *);
    using GetNavPathTraversalCountFn = int32_t(VKE_INTEROP_CDECL *)(const NavPathReference *);
    using GetNavPathTraversalFn = void(VKE_INTEROP_CDECL *)(const NavPathReference *, uint32_t, vke_navmesh::NavLinkTraversal *);
    using NavFindPathFn = NavPathReference *(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, const Vector3<float> *, const NavQueryFilterReference *);
    using NavAgentSetDestinationFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, const NavQueryFilterReference *);
    using NavAgentStopFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using NavAgentGetMoveStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using NavAgentGetPositionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Vector3<float> *);
    using NavAgentGetMaxSpeedFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, float *);
    using NavAgentSetMaxSpeedFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, float);
    using NavAgentGetMaxAccelerationFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, float *);
    using NavAgentSetMaxAccelerationFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, float);
    using NavAgentGetStoppingDistanceFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, float *);
    using NavAgentSetStoppingDistanceFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, float);
    using NavAgentGetAvoidanceEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t *);
    using NavAgentSetAvoidanceEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t);
    using NavSamplePositionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, Vector3<float> *, const NavQueryFilterReference *);
    using NavRaycastFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, const Vector3<float> *, Vector3<float> *, Vector3<float> *, int32_t *, const NavQueryFilterReference *);
    using NavAddObstacleFn = uint64_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Vector3<float> *, const Vector3<float> *, float);
    using NavRemoveObstacleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint64_t);
    using NavSetLinkEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, int32_t);
    using NavGetObstacleEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using NavSetObstacleEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t);

    NavQueryFilterReference *VKE_INTEROP_CDECL CreateNavQueryFilter();
    float VKE_INTEROP_CDECL GetNavAreaCost(const NavQueryFilterReference *reference, int32_t area);
    void VKE_INTEROP_CDECL SetNavAreaCost(const NavQueryFilterReference *reference, int32_t area, float cost);
    uint16_t VKE_INTEROP_CDECL GetNavIncludeFlags(const NavQueryFilterReference *reference);
    void VKE_INTEROP_CDECL SetNavIncludeFlags(const NavQueryFilterReference *reference, uint16_t flags);
    uint16_t VKE_INTEROP_CDECL GetNavExcludeFlags(const NavQueryFilterReference *reference);
    void VKE_INTEROP_CDECL SetNavExcludeFlags(const NavQueryFilterReference *reference, uint16_t flags);
    int32_t VKE_INTEROP_CDECL GetNavPathStatus(const NavPathReference *reference);
    int32_t VKE_INTEROP_CDECL GetNavPathPointCount(const NavPathReference *reference);
    void VKE_INTEROP_CDECL GetNavPathPoint(const NavPathReference *reference, uint32_t index, Vector3<float> *point);
    int32_t VKE_INTEROP_CDECL GetNavPathTraversalCount(const NavPathReference *reference);
    void VKE_INTEROP_CDECL GetNavPathTraversal(const NavPathReference *reference, uint32_t index, vke_navmesh::NavLinkTraversal *traversal);
    NavPathReference *VKE_INTEROP_CDECL NavFindPath(uint32_t id, const Vector3<float> *start, const Vector3<float> *end, const Vector3<float> *extent, const NavQueryFilterReference *reference);
    int32_t VKE_INTEROP_CDECL NavAgentSetDestination(uint32_t entity, const Vector3<float> *end, const Vector3<float> *extent, const NavQueryFilterReference *reference);
    int32_t VKE_INTEROP_CDECL NavAgentStop(uint32_t entity);
    int32_t VKE_INTEROP_CDECL NavAgentGetMoveState(uint32_t entity);
    int32_t VKE_INTEROP_CDECL NavAgentGetPosition(uint32_t entity, int32_t pathCorner, Vector3<float> *point);
    int32_t VKE_INTEROP_CDECL NavAgentGetMaxSpeed(uint32_t entity, float *value);
    int32_t VKE_INTEROP_CDECL NavAgentSetMaxSpeed(uint32_t entity, float value);
    int32_t VKE_INTEROP_CDECL NavAgentGetMaxAcceleration(uint32_t entity, float *value);
    int32_t VKE_INTEROP_CDECL NavAgentSetMaxAcceleration(uint32_t entity, float value);
    int32_t VKE_INTEROP_CDECL NavAgentGetStoppingDistance(uint32_t entity, float *value);
    int32_t VKE_INTEROP_CDECL NavAgentSetStoppingDistance(uint32_t entity, float value);
    int32_t VKE_INTEROP_CDECL NavAgentGetAvoidanceEnabled(uint32_t entity, int32_t *value);
    int32_t VKE_INTEROP_CDECL NavAgentSetAvoidanceEnabled(uint32_t entity, int32_t value);
    int32_t VKE_INTEROP_CDECL NavSamplePosition(uint32_t id, const Vector3<float> *position, const Vector3<float> *extent, Vector3<float> *point, const NavQueryFilterReference *reference);
    int32_t VKE_INTEROP_CDECL NavRaycast(uint32_t id, const Vector3<float> *start, const Vector3<float> *end, const Vector3<float> *extent, Vector3<float> *point, Vector3<float> *normal, int32_t *blocked, const NavQueryFilterReference *reference);
    uint64_t VKE_INTEROP_CDECL NavAddObstacle(uint32_t id, int32_t shape, const Vector3<float> *center, const Vector3<float> *halfExtents, float yRadians);
    int32_t VKE_INTEROP_CDECL NavRemoveObstacle(uint32_t id, uint64_t handle);
    int32_t VKE_INTEROP_CDECL NavSetLinkEnabled(uint32_t id, uint32_t linkId, int32_t enabled);
    int32_t VKE_INTEROP_CDECL NavGetObstacleEnabled(uint32_t entity);
    int32_t VKE_INTEROP_CDECL NavSetObstacleEnabled(uint32_t entity, int32_t enabled);
}

#endif
