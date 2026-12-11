#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <component/transform.hpp>
#include <navigation/navmesh_manager.hpp>
#include <logger.hpp>

namespace vke_component
{
    struct NavMeshObstacleData
    {
        uint32_t navMeshId = 1;
        bool enabled = true;
        bool useOrientedBox = true;
        vke_navmesh::ObstacleShape shape = vke_navmesh::ObstacleShape::Box;
        glm::vec3 center{0};
        glm::vec3 halfExtents{0.5f};
        NavMeshObstacleData() = default;
        NavMeshObstacleData(const nlohmann::json &json)
            : navMeshId(json["navMeshId"]), enabled(json.value("enabled", true)), useOrientedBox(json.value("useOrientedBox", true)), shape(static_cast<vke_navmesh::ObstacleShape>(json["shape"].get<int>()))
        {
            for (int i = 0; i < 3; ++i)
            {
                center[i] = json["center"][i];
                halfExtents[i] = json["halfExtents"][i];
            }
        }
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            auto result = Object(json).Require({"navMeshId", "shape", "center", "halfExtents"}).Booleans({"enabled", "useOrientedBox"}).Unsigneds({"navMeshId"}, UINT32_MAX).Unsigneds({"shape"}, 1).Vectors({"center", "halfExtents"}, 3).Result();
            if (!result)
                return result;
            for (const auto &extent : json["halfExtents"])
                if (extent.get<float>() <= 0)
                    return std::unexpected("obstacle dimensions must be positive");
            if (json["shape"] == 1 && json["halfExtents"][0] != json["halfExtents"][2])
                return std::unexpected("cylinder X/Z radii must match");
            return {};
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::NavMeshObstacle.jsonName},
                    {"navMeshId", navMeshId},
                    {"enabled", enabled},
                    {"useOrientedBox", useOrientedBox},
                    {"shape", static_cast<int>(shape)},
                    {"center", {center.x, center.y, center.z}},
                    {"halfExtents", {halfExtents.x, halfExtents.y, halfExtents.z}}};
        }
    };

    class NavMeshObstacle
    {
    public:
        NavMeshObstacle(vke_common::Transform &transform, const NavMeshObstacleData &data) : data(data)
        {
            updateBounds(transform);
        }
        void Start()
        {
            if (started)
                return;
            if (data.enabled)
            {
                auto result = insert();
                VKE_FATAL_IF(!result, "Cannot start NavMeshObstacle: {}", result.error())
            }
            started = true;
        }
        bool IsEnabled() const { return data.enabled; }
        vke_common::Result<void> SetEnabled(bool enabled)
        {
            if (data.enabled == enabled)
                return {};
            if (started)
            {
                auto result = enabled ? insert() : remove();
                if (!result)
                    return result;
            }
            data.enabled = enabled;
            return {};
        }
        void Unload()
        {
            auto result = remove();
            VKE_FATAL_IF(!result, "Cannot unload NavMeshObstacle: {}", result.error())
            started = false;
        }
        void OnTransformed(const vke_common::Transform &transform)
        {
            if (started)
            {
                auto result = remove();
                VKE_FATAL_IF(!result, "Cannot remove transformed NavMeshObstacle: {}", result.error())
            }
            updateBounds(transform);
            if (started && data.enabled)
            {
                auto result = insert();
                VKE_FATAL_IF(!result, "Cannot insert transformed NavMeshObstacle: {}", result.error())
            }
        }
        void FillData(NavMeshObstacleData &value) const { value = data; }

    private:
        NavMeshObstacleData data;
        vke_navmesh::NavObstacle bounds;
        vke_navmesh::ObstacleHandle handle = 0;
        bool started = false;

        void updateBounds(const vke_common::Transform &transform)
        {
            bounds.shape = data.shape;
            bounds.center = glm::vec3(transform.model * glm::vec4(data.center, 1));
            if (data.shape == vke_navmesh::ObstacleShape::Box)
            {
                glm::mat3 axes(transform.model);
                if (data.useOrientedBox)
                {
                    bounds.shape = vke_navmesh::ObstacleShape::OrientedBox;
                    bounds.yRadians = std::atan2(-axes[0].z, axes[0].x);
                    axes = glm::mat3(glm::rotate(glm::mat4(1), -bounds.yRadians, glm::vec3(0, 1, 0))) * axes;
                }
                bounds.halfExtents = glm::abs(axes[0]) * data.halfExtents.x +
                                     glm::abs(axes[1]) * data.halfExtents.y +
                                     glm::abs(axes[2]) * data.halfExtents.z;
            }
            else
            {
                auto scale = transform.GetLossyScale();
                float radius = data.halfExtents.x * std::max(scale.x, scale.z);
                bounds.halfExtents = {radius, data.halfExtents.y * scale.y, radius};
            }
        }

        vke_common::Result<void> insert()
        {
            auto result = vke_navmesh::NavMeshManager::GetInstance()->AddObstacle(data.navMeshId, bounds);
            if (!result)
                return std::unexpected(result.error());
            handle = *result;
            return {};
        }

        vke_common::Result<void> remove()
        {
            if (!handle)
                return {};
            auto result = vke_navmesh::NavMeshManager::GetInstance()->RemoveObstacle(data.navMeshId, handle);
            if (!result)
                return result;
            handle = 0;
            return {};
        }
    };
}
