#pragma once
#include <navigation/navmesh_config.hpp>
#include <common.hpp>
#include <glm/vec3.hpp>
#include <cstdint>
#include <utility>
#include <vector>

namespace vke_navmesh
{
    inline constexpr uint32_t MaxNavMeshTiles = 1u << 16;

    struct NavSurfaceInfo
    {
        uint8_t area = 0;
        uint16_t flags = 1;
        bool operator==(const NavSurfaceInfo &) const = default;
    };

    struct NavOffMeshLink
    {
        uint32_t id = 1;
        glm::vec3 start{0};
        glm::vec3 end{0, 0, 1};
        float radius = 0.5f; // World-space horizontal attachment tolerance.
        NavSurfaceInfo surface;
        bool bidirectional = true;
        bool enabled = true;

        vke_common::Result<void> Validate() const;
    };

    struct NavMeshTile
    {
        int x = 0;
        int y = 0;
        int layer = 0;
        std::vector<unsigned char> data;
        std::vector<unsigned char> cacheData;
        std::vector<NavSurfaceInfo> cacheSurfaceInfos;
        std::vector<NavOffMeshLink> links;
    };

    struct NavMeshTilesData
    {
        vke_common::AssetHandle handle;
        uint32_t navMeshId;
        vke_common::AssetHandle agentConfig;
        NavMeshBuildSettings settings;
        std::vector<NavMeshTile> tiles;

        NavMeshTilesData(vke_common::AssetHandle handle, uint32_t navMeshId,
                         vke_common::AssetHandle agentConfig, const NavMeshBuildSettings &settings,
                         std::vector<NavMeshTile> tiles)
            : handle(handle), navMeshId(navMeshId), agentConfig(agentConfig),
              settings(settings), tiles(std::move(tiles)) {}
    };
}
