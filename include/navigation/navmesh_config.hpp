#pragma once
#include <common.hpp>
#include <glm/vec3.hpp>
#include <nlohmann/json.hpp>

namespace vke_navmesh
{
    struct NavAgentConfig
    {
        vke_common::AssetHandle handle = 0;
        float radius = 0.6f;
        float height = 2.0f;
        float maxSlopeAngle = 45.0f;
        float maxClimb = 0.9f;

        vke_common::Result<void> Validate() const;

        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json);

        NavAgentConfig() = default;
        NavAgentConfig(vke_common::AssetHandle handle, const NavAgentConfig &config)
            : handle(handle), radius(config.radius), height(config.height),
              maxSlopeAngle(config.maxSlopeAngle), maxClimb(config.maxClimb) {}
        NavAgentConfig(const nlohmann::json &json);

        void WriteJSON(nlohmann::json &json) const;
    };

    struct NavMeshBuildSettings
    {
        glm::vec3 boundsMin{0.0f};
        glm::vec3 boundsMax{0.0f};
        float cellSize = 0.3f;
        float cellHeight = 0.2f;
        int tileSize = 128; // Voxels along one tile edge.
        float maxEdgeLength = 12.0f;
        float maxSimplificationError = 0.39f;
        float minRegionArea = 5.76f;
        float mergeRegionArea = 36.0f;
        float detailSampleDistance = 1.8f;
        float detailSampleMaxError = 0.2f;
        int maxVertsPerPoly = 6; // Recast supports up to 6.

        vke_common::Result<void> Validate() const;

        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json);

        bool operator==(const NavMeshBuildSettings &) const = default;

        NavMeshBuildSettings() = default;
        NavMeshBuildSettings(const nlohmann::json &json);

        nlohmann::json ToJSON() const;
    };
}
