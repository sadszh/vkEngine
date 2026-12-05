#ifndef NAVMESH_BAKE_H
#define NAVMESH_BAKE_H

#include <navigation/navmesh.hpp>
#include <common.hpp>
#include <entt/entity/entity.hpp>
#include <vector>

namespace vke_navmesh
{
    struct NavMeshBakeResult
    {
        uint32_t navMeshId = 1;
        vke_common::AssetHandle agentConfig = 0;
        NavMeshBuildSettings settings;
        std::vector<NavMeshTile> tiles;
    };

    vke_common::Result<NavMeshBakeResult> BakeNavMeshRegion(entt::entity regionEntity, vke_common::AssetHandle agentConfigHandle);
}

#endif
