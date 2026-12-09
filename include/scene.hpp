#ifndef SCENE_H
#define SCENE_H

#include <entt/entity/registry.hpp>
#include <ds/id_allocator.hpp>
#include <asset/asset_manager.hpp>
#include <component.hpp>
#include <script.hpp>
#include <gameobject.hpp>
#include <component/transform.hpp>
#include <component/script.hpp>
#include <component/catalog.hpp>
#include <scene_transform_system.hpp>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <type_traits>
#include <asset/asset_ref.hpp>

namespace vke_common
{
    enum class SceneDataStage
    {
        Parsed,
        Expanded,
        Ready
    };

    struct PrefabReference
    {
        AssetRef<const SceneData> scene;
        bool overrideName = false;
        bool overrideStatic = false;
        bool overrideTransform = false;
    };

    struct SceneData
    {
        using ScriptDataList = std::vector<vke_component::ScriptStateData>;

        vke_ds::id32_t maxID = 1;
        entt::registry registry;
        std::unordered_map<vke_ds::id32_t, entt::entity> idToEntity;
        std::unordered_map<entt::entity, entt::entity> parents;
        SceneDataStage stage = SceneDataStage::Parsed;
        entt::entity prefabRoot = entt::null;

        SceneData() = default;
        SceneData(const nlohmann::json &json);

        static Result<SceneData> FromJSON(const nlohmann::json &json);
        // Requires validated input; checks the additional prefab contract only.
        Result<void> ValidatePrefab() const;
        // Expansion postcondition, checked before advancing to Expanded.
        Result<void> ValidateExpanded() const;
        // Runtime prerequisites only; does not revalidate the source hierarchy.
        Result<void> ValidateReady(bool requireSingleRoot = false) const;
        SceneData Clone() const;
        void CopyComponents(entt::entity source, SceneData &target, entt::entity destination) const;

        Result<nlohmann::json> ToJSON() const;

    private:
        // Full structural check at ingestion; later stages preserve these invariants.
        Result<void> validateParsed() const;
        Result<void> loadComponent(entt::entity entity, const nlohmann::json &component);                                                                 // component.cpp
        Result<void> componentToJSON(entt::entity entity, nlohmann::json &components, const std::unordered_map<entt::entity, vke_ds::id32_t> &ids) const; // component.cpp
    };

    struct InstantiateOptions
    {
        entt::entity parent = entt::null;
        std::optional<TransformData> rootTransform;
    };

    class SceneManager
    {
    private:
        static SceneManager *instance;
        vke_ds::id32_t physicsUpdateListenerID;
        std::unordered_set<entt::entity> pendingDestroy;
        bool processingDestroy = false;
        bool shuttingDown = false;
        struct InstantiateRequest
        {
            AssetHandle prefab;
            InstantiateOptions options;
        };
        std::vector<InstantiateRequest> pendingInstantiations;
        bool processingInstantiations = false;

        SceneManager()
            : transformSystem(registry), physicsUpdateListenerID(0) {}
        ~SceneManager() {}

    public:
        using EntityMap = std::unordered_map<entt::entity, entt::entity>;
        entt::registry registry;
        SceneTransformSystem transformSystem;

        SceneManager(const SceneManager &) = delete;
        SceneManager &operator=(const SceneManager &) = delete;

        static SceneManager *GetInstance()
        {
            VKE_FATAL_IF(instance == nullptr, "SceneManager not initialized!")
            return instance;
        }

        static SceneManager *Init()
        {
            instance = new SceneManager();
            instance->physicsUpdateListenerID =
                vke_physics::PhysicsManager::RegisterUpdateListener(
                    instance, std::function<void(void *, void *)>(physicsUpdateCallback));
            return instance;
        }

        static void Dispose()
        {
            instance->dispose();
            delete instance;
            instance = nullptr;
        }

        // Reset all scene systems at a main-thread frame boundary. Leaves simulation paused.
        // No component Unload or script Unload/Dispose hooks are dispatched.
        static void Reset();

        static Result<void> Instantiate(
            const SceneData &data, const InstantiateOptions &options = {});
        static Result<void> RequestInstantiate(AssetHandle prefab, const InstantiateOptions &options = {});
        void ProcessInstantiationRequests();

        static bool IsRunning();
        void Start();
        void Update(float deltaTime);
        void FixedUpdate(float deltaTime);
        void LateUpdate(float deltaTime);
        void UpdateSocketAttachments();

        bool HasComponent(entt::entity entity, ComponentType componentType) const; // component.cpp

        // Synchronous, main-thread structural changes; do not call while iterating affected pools.
        // Transform is mandatory. Scripts use a separate managed lifecycle and are not supported here.
        Result<void> AddComponent(entt::entity entity, ComponentType componentType);
#define VKE_DECLARE_ADD(name, id, json, label, canAdd) \
    Result<void> AddComponent(entt::entity entity, const vke_component::name##Data &data);
        VKE_SCENE_COMPONENT_TYPES(VKE_DECLARE_ADD)
        VKE_JOINT_TYPES(VKE_DECLARE_ADD)
#undef VKE_DECLARE_ADD
        Result<void> RemoveComponent(entt::entity entity, ComponentType componentType);

        entt::entity CreateEntity(std::string &name, glm::vec3 pos, glm::vec3 scl, glm::quat rot, bool isStatic)
        {
            if (shuttingDown)
                return entt::null;
            entt::entity entity = registry.create();
            registry.emplace<GameObject>(entity, name, isStatic);
            registry.emplace<Transform>(entity, pos, scl, rot);
            return entity;
        }

        // Marks the entire subtree now; actual teardown happens at the next frame boundary.
        void DestroyEntity(entt::entity entity);
        void ProcessDestroyRequests();

        bool IsPendingDestroy(entt::entity entity) const { return pendingDestroy.contains(entity); }

        Result<SceneData> ExportAllEntities() const;                    // scene.cpp
        Result<SceneData> ExportEntitySubtree(entt::entity root) const; // scene.cpp

    private:
        template <typename Visitor>
        static void forEachNativeType(Visitor &&visit)
        {
            visit.template operator()<Transform>();
            ForEachSceneComponent(visit);
        }

        template <typename Component>
        Result<void> validateComponentAddition(entt::entity entity) const;
        Result<void> validateComponentMutation(entt::entity entity) const;
        template <typename Component, typename Data>
        Result<void> addComponent(entt::entity entity, Data data);
        template <typename Component>
        bool removeNativeComponent(entt::entity entity, bool waitForRendering);

        // Data resources are already resolved. Shared by scene instantiation and individual additions.
        template <typename Component, typename Data>
        void addPreparedComponent(entt::entity entity, const Data &data)
        {
            auto &transform = registry.get<Transform>(entity);
            if constexpr (std::is_empty_v<Component>)
            {
                // EnTT does not construct empty tags. Register through a temporary first.
                Component{entity, transform, data};
                registry.emplace<Component>(entity);
            }
            else if constexpr (std::is_constructible_v<Component, entt::registry &, entt::entity, Transform &, const Data &>)
                registry.emplace<Component>(entity, registry, entity, transform, data);
            else if constexpr (std::is_constructible_v<Component, entt::entity, Transform &, const Data &>)
                registry.emplace<Component>(entity, entity, transform, data);
            else if constexpr (std::is_constructible_v<Component, Transform &, const Data &>)
                registry.emplace<Component>(entity, transform, data);
            else
                registry.emplace<Component>(entity, data);
        }

        EntityMap instantiateSceneData(const SceneData &data, const InstantiateOptions &options);
        void loadScripts(const EntityMap &dataToRuntime, const SceneData &data);
        void unloadEntityFromEngine(entt::entity entity);
        Result<SceneData> exportEntities(const std::vector<entt::entity> &entities) const; // scene.cpp
        void dispose();

        static void physicsUpdateCallback(void *self, void *info);
    };
}

#endif
