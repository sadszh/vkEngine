#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <navigation/navmesh_config.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <component/transform.hpp>
#include <navigation/navmesh_manager.hpp>

class dtObstacleAvoidanceQuery;

namespace vke_component
{
    struct NavMeshAgentData
    {
        vke_common::AssetRef<vke_navmesh::NavAgentConfig> agentConfig;
        uint32_t navMeshId = 1;
        float maxSpeed = 3.5f;
        float maxAcceleration = 8.0f;
        float stoppingDistance = 0.1f;
        bool avoidanceEnabled = true;

        NavMeshAgentData() = default;
        NavMeshAgentData(const nlohmann::json &json)
        {
            agentConfig.SetHandle(json["agentConfig"]);
            navMeshId = json["navMeshId"];
            maxSpeed = json.value("maxSpeed", maxSpeed);
            maxAcceleration = json.value("maxAcceleration", maxAcceleration);
            stoppingDistance = json.value("stoppingDistance", stoppingDistance);
            avoidanceEnabled = json.value("avoidanceEnabled", avoidanceEnabled);
        }
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            auto result = Object(json).Require({"agentConfig", "navMeshId"}).Unsigneds({"agentConfig"}).Unsigneds({"navMeshId"}, UINT32_MAX).Numbers({"maxSpeed", "maxAcceleration", "stoppingDistance"}).Booleans({"avoidanceEnabled"}).Result();
            if (result)
                for (auto key : {"maxSpeed", "maxAcceleration", "stoppingDistance"})
                    if (json.contains(key) && json[key].get<float>() < 0)
                        return std::unexpected(std::string("negative ") + key);
            return result;
        }
        vke_common::Result<void> ValidateAssets() const
        {
            if (!agentConfig.Get())
                return vke_common::AssetManager::ValidateNavAgentConfig(agentConfig.Handle());
            return {};
        }
        void ConstructAssetLoadBatch(vke_common::LoadBatch &batch) const
        {
            if (!agentConfig.Get())
                batch[vke_common::ASSET_NAV_AGENT].insert(agentConfig.Handle());
        }
        vke_common::Result<void> LoadAssets()
        {
            if (!agentConfig.Get())
            {
                auto loaded = vke_common::AssetManager::LoadNavAgentConfig(agentConfig.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                agentConfig.Resolve(std::move(*loaded));
            }
            return {};
        }
        vke_common::Result<void> ResolveAssets(const vke_common::BatchResult &loaded)
        {
            if (!agentConfig.Get())
                agentConfig.Resolve(*loaded.navAgentConfigs.at(agentConfig.Handle()));
            return {};
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::NavMeshAgent.jsonName},
                    {"agentConfig", agentConfig.Handle()},
                    {"navMeshId", navMeshId},
                    {"maxSpeed", maxSpeed},
                    {"maxAcceleration", maxAcceleration},
                    {"stoppingDistance", stoppingDistance},
                    {"avoidanceEnabled", avoidanceEnabled}};
        }
    };

    enum class NavAgentMoveState
    {
        Idle,
        Planning,
        Following,
        Arrived,
        Unreachable
    };

    class NavMeshAgent
    {
    public:
        NavMeshAgent(entt::entity entity, const vke_common::Transform &transform, const NavMeshAgentData &data);
        ~NavMeshAgent();
        NavMeshAgent(NavMeshAgent &&) noexcept;
        NavMeshAgent &operator=(NavMeshAgent &&) noexcept;
        void OnTransformed(const vke_common::Transform &transform) { position = transform.GetGlobalPosition(); }
        void Unload(entt::entity entity);
        void FillData(NavMeshAgentData &value) const
        {
            value.agentConfig.SetAsset(agentConfig);
            value.navMeshId = navMeshId;
            value.maxSpeed = maxSpeed;
            value.maxAcceleration = maxAcceleration;
            value.stoppingDistance = stoppingDistance;
            value.avoidanceEnabled = avoidanceEnabled;
        }

        vke_common::Result<bool> SetDestination(const glm::vec3 &goal, const glm::vec3 &halfExtents, const dtQueryFilter &queryFilter);
        void Stop();
        NavAgentMoveState GetMoveState() const { return state; }
        bool GetPositionSuggestion(bool pathCorner, glm::vec3 &out) const;
        float maxSpeed;
        float maxAcceleration;
        float stoppingDistance;
        bool avoidanceEnabled;

    private:
        std::shared_ptr<vke_navmesh::NavAgentConfig> agentConfig;
        uint32_t navMeshId;
        glm::vec3 position, previous;
        glm::vec3 velocity{}, desired{}, corner{}, suggestion{};
        glm::vec3 destination{}, extent{};
        dtQueryFilter filter;
        struct Route;
        std::unique_ptr<Route> route;
        uint64_t generation = 0, revision = 0;
        NavAgentMoveState state = NavAgentMoveState::Idle;
        bool partial = false;
        dtPolyRef crossing = 0;
        glm::vec3 linkStart{}, linkEnd{};

        friend class vke_navmesh::NavMeshState;
        void suggest(dtNavMeshQuery &query, dtObstacleAvoidanceQuery *avoidance, float dt);
        const vke_navmesh::NavMeshState *getMesh() const;
        vke_common::Result<bool> plan(const vke_navmesh::NavMeshState &mesh);
        void prepare(const vke_navmesh::NavMeshState &mesh, float dt);
    };
}
