#include <scene.hpp>
#include <engine_state.hpp>
#include <ui/ui_manager.hpp>
#include <algorithm>
#include <unordered_set>

#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif

namespace vke_common
{
    SceneManager *SceneManager::instance = nullptr;

    bool SceneManager::IsRunning()
    {
        return instance && !instance->shuttingDown &&
               EngineStateManager::GetState() == EngineState::Running;
    }

    void SceneManager::Start()
    {
        if (!IsRunning())
            return;
        forEachNativeType([&]<typename Component>()
                          {
            if constexpr (requires(Component &c) { c.Start(); })
                for (auto entity : registry.view<Component>())
                    registry.get<Component>(entity).Start(); });
        ScriptManager::StartAll();
    }

    void SceneManager::Update(float deltaTime)
    {
        if (!IsRunning())
            return;
        ProcessInstantiationRequests();
        if (!IsRunning())
            return;
        ScriptManager::Update();
        if (!IsRunning())
            return;
        forEachNativeType([&]<typename Component>()
                          {
            if constexpr (requires(Component &c) { c.Update(deltaTime); })
                for (auto entity : registry.view<Component>())
                    registry.get<Component>(entity).Update(deltaTime); });
    }

    void SceneManager::FixedUpdate(float deltaTime)
    {
        if (!IsRunning())
            return;
        vke_navmesh::NavMeshManager::GetInstance()->UpdateAgents(registry, deltaTime);
        for (auto entity : registry.view<vke_component::SkeletonAnimator>())
            registry.get<vke_component::SkeletonAnimator>(entity).FixedUpdate(deltaTime);
        ScriptManager::FixedUpdate(deltaTime);
        if (!IsRunning())
            return;
        forEachNativeType([&]<typename Component>()
                          {
            if constexpr (!std::is_same_v<Component, vke_component::SkeletonAnimator> &&
                          requires(Component &c) { c.FixedUpdate(deltaTime); })
                for (auto entity : registry.view<Component>())
                    registry.get<Component>(entity).FixedUpdate(deltaTime); });
    }

    void SceneManager::LateUpdate(float deltaTime)
    {
        if (!IsRunning())
            return;
        forEachNativeType([&]<typename Component>()
                          {
            if constexpr (requires(Component &c) { c.LateUpdate(deltaTime); })
                for (auto entity : registry.view<Component>())
                    registry.get<Component>(entity).LateUpdate(deltaTime); });
        for (auto entity : registry.view<vke_component::SkeletonAnimator>())
            registry.get<vke_component::SkeletonAnimator>(entity).PrepareIK();
        ScriptManager::LateUpdate();
        for (auto entity : registry.view<vke_component::SkeletonAnimator>())
            if (!IsPendingDestroy(entity))
                registry.get<vke_component::SkeletonAnimator>(entity).SolveIK();
        UpdateSocketAttachments();
    }

    void SceneManager::UpdateSocketAttachments()
    {
        using vke_component::SkeletonAnimator;
        using vke_component::SocketAttachment;
        for (auto entity : registry.view<SocketAttachment>())
        {
            auto &attachment = registry.get<SocketAttachment>(entity);
            if (attachment.data.socketName.empty() || IsPendingDestroy(entity))
                continue;
            const auto parent = registry.get<Transform>(entity).parent;
            const auto *animator = registry.try_get<SkeletonAnimator>(parent);
            if (!animator)
            {
                attachment.clearBinding();
                continue;
            }
            if (attachment.boundSkeleton.lock() != animator->skeleton)
            {
                attachment.socketIndex = animator->skeleton->FindSocket(attachment.data.socketName);
                attachment.boundSkeleton = animator->skeleton;
                if (attachment.socketIndex < 0)
                {
                    VKE_LOG_ERROR("Attachment socket not found: {}", attachment.data.socketName)
                    attachment.clearBinding();
                    continue;
                }
            }
            transformSystem.SetLocalTransform(entity, animator->GetSocketTransform(attachment.socketIndex));
        }
    }

    Result<void> SceneManager::RequestInstantiate(AssetHandle prefab, const InstantiateOptions &options)
    {
        if (!instance || instance->shuttingDown)
            return std::unexpected("SceneManager is unavailable");
        if (prefab == 0)
            return std::unexpected("prefab handle is empty");
        if (options.parent != entt::null && (!instance->registry.valid(options.parent) ||
                                             !instance->registry.all_of<Transform>(options.parent) || instance->IsPendingDestroy(options.parent)))
            return std::unexpected("invalid or pending-destroy parent");
        if (options.rootTransform)
        {
            const auto &t = *options.rootTransform;
            for (int i = 0; i < 3; ++i)
                if (!std::isfinite(t.localPosition[i]) || !std::isfinite(t.localScale[i]))
                    return std::unexpected("non-finite spawn transform");
            const float length = glm::dot(t.localRotation, t.localRotation);
            if (!std::isfinite(length) || length <= 0)
                return std::unexpected("invalid spawn rotation");
        }
        instance->pendingInstantiations.push_back({prefab, options});
        if (auto &transform = instance->pendingInstantiations.back().options.rootTransform)
            transform->localRotation = glm::normalize(transform->localRotation);
        return {};
    }

    void SceneManager::ProcessInstantiationRequests()
    {
        if (!IsRunning() || processingInstantiations)
            return;
        processingInstantiations = true;
        auto requests = std::move(pendingInstantiations);
        pendingInstantiations.clear();
        // Requests issued by Start stay in the next batch.
        for (const auto &request : requests)
        {
            auto result = [&]() -> Result<void>
            {
                if (request.options.parent != entt::null &&
                    (!registry.valid(request.options.parent) || IsPendingDestroy(request.options.parent)))
                    return std::unexpected("spawn parent was destroyed");
                auto asset = AssetManager::LoadSceneData(request.prefab);
                if (!asset)
                    return std::unexpected(asset.error());
                auto data = (*asset)->Clone();
                if (auto prepared = AssetManager::PrepareSceneData(data); !prepared)
                    return prepared;
                return Instantiate(data, request.options);
            }();
            if (!result)
                VKE_LOG_ERROR("Prefab {} instantiation failed: {}", request.prefab, result.error());
        }
        processingInstantiations = false;
    }

    Result<void> SceneManager::Instantiate(const SceneData &data, const InstantiateOptions &options)
    {
        if (!instance || instance->shuttingDown)
            return std::unexpected("SceneManager is unavailable");
        if (auto valid = data.ValidateReady(options.rootTransform.has_value()); !valid)
            return std::unexpected(valid.error());
        if (options.parent != entt::null && (!instance->registry.valid(options.parent) ||
                                             !instance->registry.all_of<Transform>(options.parent) || instance->IsPendingDestroy(options.parent)))
            return std::unexpected("invalid or pending-destroy parent");

        const auto scriptView = data.registry.view<const SceneData::ScriptDataList>();
        if (!ScriptManager::GetInstance() && std::any_of(scriptView.begin(), scriptView.end(), [&](const auto entity)
                                                         { return !data.registry.get<SceneData::ScriptDataList>(entity).empty(); }))
            return std::unexpected("ScriptManager is not initialized");
        if (!vke_render::Renderer::GetInstance()->lightManager->CanAdd(vke_render::LightType::DIRECTIONAL_LIGHT,
                                                                       data.registry.view<const vke_component::DirectionalLightData>().size()))
            return std::unexpected("Directional light capacity exceeded");
        if (!vke_render::Renderer::GetInstance()->lightManager->CanAdd(vke_render::LightType::POINT_LIGHT,
                                                                       data.registry.view<const vke_component::PointLightData>().size()))
            return std::unexpected("Point light capacity exceeded");
        if (!vke_render::Renderer::GetInstance()->lightManager->CanAdd(vke_render::LightType::SPOT_LIGHT,
                                                                       data.registry.view<const vke_component::SpotLightData>().size()))
            return std::unexpected("Spot light capacity exceeded");
        const auto dataToRuntime = instance->instantiateSceneData(data, options);
        instance->loadScripts(dataToRuntime, data);
        if (IsRunning())
        {
            // All components are available before this batch starts; native components go first.
            forEachNativeType([&]<typename Component>()
                              {
                if constexpr (requires(Component &c) { c.Start(); })
                    for (const auto &[dataEntity, runtimeEntity] : dataToRuntime)
                        if (instance->registry.all_of<Component>(runtimeEntity))
                            instance->registry.get<Component>(runtimeEntity).Start(); });

            // Each entity appears once, regardless of how many scripts it owns.
            std::vector<entt::entity> scriptEntities;
            for (const auto entity : data.registry.view<const SceneData::ScriptDataList>())
                if (!data.registry.get<SceneData::ScriptDataList>(entity).empty())
                    scriptEntities.push_back(dataToRuntime.at(entity));
            if (!scriptEntities.empty())
                ScriptManager::Start(scriptEntities);
        }
        return {};
    }

    Result<SceneData> SceneManager::ExportAllEntities() const
    {
        auto view = registry.view<const GameObject>();
        std::vector<entt::entity> entities;
        entities.reserve(view.size());
        for (const entt::entity entity : view)
            entities.push_back(entity);
        return exportEntities(entities);
    }

    Result<SceneData> SceneManager::ExportEntitySubtree(entt::entity root) const
    {
        std::vector<entt::entity> entities{root};
        transformSystem.CollectEntitySubtree(entities);
        auto data = exportEntities(entities);
        if (!data)
            return data;
        for (const auto &[entity, parent] : data->parents)
            if (parent == entt::null)
                data->prefabRoot = entity;
        return data;
    }

    Result<SceneData> SceneManager::exportEntities(const std::vector<entt::entity> &entities) const
    {
        SceneData data;

        std::unordered_map<entt::entity, entt::entity> runtimeToData;
        runtimeToData.reserve(entities.size());
        vke_ds::id32_t nextID = 1;

        for (const entt::entity runtimeEntity : entities)
        {
            if (!registry.valid(runtimeEntity) ||
                runtimeToData.contains(runtimeEntity))
                continue;

            const GameObject &object = registry.get<GameObject>(runtimeEntity);
            entt::entity dataEntity = data.registry.create();
            data.idToEntity[nextID++] = dataEntity;
            runtimeToData[runtimeEntity] = dataEntity;

            std::string name = object.name;
            data.registry.emplace<GameObject>(
                dataEntity, name, object.isStatic);
            const Transform &transform = registry.get<Transform>(runtimeEntity);
            auto &transformData = data.registry.emplace<TransformData>(dataEntity);
            transform.FillData(transformData);

            ForEachSceneComponent([&]<typename Component>()
                                  {
                using Data = typename SceneComponentTraits<Component>::Data;
                if constexpr (std::is_empty_v<Component>)
                {
                    if (registry.all_of<Component>(runtimeEntity))
                        Component::FillData(runtimeEntity, data.registry.emplace<Data>(dataEntity));
                }
                else if (const auto *component = registry.try_get<Component>(runtimeEntity))
                    component->FillData(data.registry.emplace<Data>(dataEntity)); });

            auto scripts = ScriptManager::GetEntityScriptsData(runtimeEntity);
            if (!scripts)
                return std::unexpected(scripts.error());
            if (!scripts->empty())
            {
                data.registry.emplace<SceneData::ScriptDataList>(
                    dataEntity, std::move(*scripts));
            }
        }

        for (const auto &[runtimeEntity, dataEntity] : runtimeToData)
        {
            bool missing = false;
            auto remapJointReferences = [&]<typename Joint>()
            {
                if (auto *joint = data.registry.try_get<typename Joint::Data>(dataEntity))
                    joint->VisitReferences([&](entt::entity &reference)
                                           {
                        if (reference == entt::null) return;
                        auto it = runtimeToData.find(reference);
                        if (it == runtimeToData.end()) missing = true;
                        else reference = it->second; });
            };
            ForEachJointType(remapJointReferences);
            if (missing)
                return std::unexpected("joint references a deleted entity or an entity outside the exported subtree");
            const entt::entity runtimeParent = registry.get<Transform>(runtimeEntity).parent;
            auto parentIt = runtimeToData.find(runtimeParent);
            data.parents[dataEntity] =
                parentIt == runtimeToData.end() ? entt::null : parentIt->second;
        }

        data.maxID = nextID;
        data.stage = SceneDataStage::Ready;

        return data;
    }

    SceneManager::EntityMap SceneManager::instantiateSceneData(const SceneData &data, const InstantiateOptions &options)
    {
        EntityMap dataToRuntime;
        dataToRuntime.reserve(data.idToEntity.size());

        /////////////////////////////////// alloc engine entity ///////////////////////////////////////////

        for (const auto &entry : data.idToEntity)
        {
            const entt::entity dataEntity = entry.second;
            const GameObject &object = data.registry.get<GameObject>(dataEntity);
            entt::entity runtimeEntity = registry.create();
            dataToRuntime[dataEntity] = runtimeEntity;

            std::string name = object.name;
            registry.emplace<GameObject>(
                runtimeEntity, name, object.isStatic);
            auto parent = data.parents.find(dataEntity);
            const bool root = parent == data.parents.end() || parent->second == entt::null;
            registry.emplace<Transform>(runtimeEntity, root && options.rootTransform
                                                           ? *options.rootTransform
                                                           : data.registry.get<TransformData>(dataEntity));
        }

        ///////////////////////////// construct parent relation & update transform /////////////////////////

        for (const auto &[dataEntity, runtimeEntity] : dataToRuntime)
        {
            Transform &transform = registry.get<Transform>(runtimeEntity);
            auto parentIt = data.parents.find(dataEntity);
            transform.parent = parentIt == data.parents.end() || parentIt->second == entt::null
                                   ? options.parent
                                   : dataToRuntime.at(parentIt->second);
            if (transform.parent != entt::null)
                registry.get<Transform>(transform.parent).children.insert(runtimeEntity);
        }

        std::unordered_set<entt::entity> visited;
        std::function<void(entt::entity)> updateHierarchy = [&](entt::entity entity)
        {
            if (!visited.insert(entity).second)
                return;
            Transform &transform = registry.get<Transform>(entity);
            if (transform.parent != entt::null)
                transform.SetParentFixedLocal(registry.get<Transform>(transform.parent));
            for (entt::entity child : transform.children)
                updateHierarchy(child);
        };
        for (const auto &[dataEntity, runtimeEntity] : dataToRuntime)
            if (registry.get<Transform>(runtimeEntity).parent == options.parent)
                updateHierarchy(runtimeEntity);

        /////////////////////////////////// construct components //////////////////////////////////////////

        ForEachNonJointComponent([&]<typename Component>()
                                 {
            using Data = typename SceneComponentTraits<Component>::Data;
            for (const auto dataEntity : data.registry.view<const Data>())
                addPreparedComponent<Component>(dataToRuntime.at(dataEntity), data.registry.get<Data>(dataEntity)); });

        // Register every relationship before creating ordinary joints, then transmissions.
        auto constructJoint = [&]<typename Joint>()
        {
            for (auto source : data.registry.view<const typename Joint::Data>())
            {
                auto joint = data.registry.get<typename Joint::Data>(source);
                joint.VisitReferences([&](entt::entity &reference)
                                      { if (reference != entt::null) reference = dataToRuntime.at(reference); });
                addPreparedComponent<Joint>(dataToRuntime.at(source), joint);
            }
        };
        ForEachJointType(constructJoint);
        auto refreshJoint = [&]<typename Joint>()
        {
            for (auto source : data.registry.view<const typename Joint::Data>())
                vke_physics::PhysicsManager::RefreshJoint(dataToRuntime.at(source), Joint::Type);
        };
        ForEachJointType([&]<typename Joint>()
                         {
            if constexpr (!Joint::SettingsType::IsTransmission)
                refreshJoint.template operator()<Joint>(); });
        ForEachJointType([&]<typename Joint>()
                         {
            if constexpr (Joint::SettingsType::IsTransmission)
                refreshJoint.template operator()<Joint>(); });
        UpdateSocketAttachments();
        return dataToRuntime;
    }

    void SceneManager::DestroyEntity(entt::entity entity)
    {
        // Only collect and mark the subtree; keep its hierarchy until actual deletion.
        std::vector<entt::entity> entities{entity};
        for (size_t i = 0; i < entities.size(); ++i)
        {
            const auto current = entities[i];
            if (!registry.valid(current) || !pendingDestroy.insert(current).second)
                continue;
            if (const auto *transform = registry.try_get<Transform>(current))
                entities.insert(entities.end(), transform->children.begin(), transform->children.end());
        }
    }

    void SceneManager::ProcessDestroyRequests()
    {
        if (processingDestroy)
            return;
        processingDestroy = true;
        // Keep pending markers until reclamation; callback additions stay outside this snapshot.
        const std::vector<entt::entity> current(pendingDestroy.begin(), pendingDestroy.end());

        // Keep every native entity and hierarchy link alive throughout all Unload callbacks.
        if (!current.empty())
            ScriptManager::UnloadEntities(current);

        for (const entt::entity entity : current)
        {
            if (registry.valid(entity))
            {
                unloadEntityFromEngine(entity);
                // Remove the parent's reference only when reclaiming this entity.
                if (const auto *transform = registry.try_get<Transform>(entity);
                    transform && registry.valid(transform->parent))
                {
                    if (auto *parent = registry.try_get<Transform>(transform->parent))
                        parent->children.erase(entity);
                }
                registry.destroy(entity);
            }
            pendingDestroy.erase(entity);
        }
        processingDestroy = false;
    }

    void SceneManager::loadScripts(const EntityMap &dataToRuntime, const SceneData &data)
    {
        std::vector<CSharpScriptLoadData> loadData;
        for (const auto entity : data.registry.view<const SceneData::ScriptDataList>())
        {
            for (const auto &script : data.registry.get<SceneData::ScriptDataList>(entity))
                loadData.push_back(CSharpScriptLoadData{
                    .entity = static_cast<uint32_t>(dataToRuntime.at(entity)),
                    .className = script.className.c_str(),
                    .data = script.data.data(),
                    .dataSize = static_cast<int32_t>(script.data.size()),
                });
        }

        if (!loadData.empty())
        {
            ScriptManager::Load(loadData.data(), static_cast<uint32_t>(loadData.size()));
        }
    }

    void SceneManager::Reset()
    {
        auto &scene = *instance;
        VKE_FATAL_IF(scene.processingDestroy || scene.processingInstantiations || scene.shuttingDown,
                     "Scene reset requires an idle scene manager")
        EngineStateManager::SetState(EngineState::Paused);
        scene.shuttingDown = true;
        scene.pendingInstantiations.clear();
        scene.pendingDestroy.clear();

        // Drain rendering before dropping registrations or component-owned GPU buffers.
        vke_render::Renderer::Reset();
        vke_ui::UIManager::Reset();
        ScriptManager::Reset();
        // Plain C++ destruction releases owned resources, without lifecycle dispatch.
        // CharacterVirtual must die while its inner body and PhysicsSystem still exist.
        scene.registry.clear();
        vke_navmesh::NavMeshManager::GetInstance()->Clear();
        vke_audio::AudioManager::Reset();
        vke_physics::PhysicsManager::Reset();
        scene.physicsUpdateListenerID = vke_physics::PhysicsManager::RegisterUpdateListener(
            &scene, std::function<void(void *, void *)>(physicsUpdateCallback));
        scene.shuttingDown = false;
    }

    void SceneManager::dispose()
    {
        shuttingDown = true;
        pendingInstantiations.clear();
        for (const auto entity : registry.view<GameObject>())
            DestroyEntity(entity);
        // There is no next frame during shutdown. New creation is disabled above.
        while (!pendingDestroy.empty())
            ProcessDestroyRequests();
        ScriptManager::Unload();
        vke_physics::PhysicsManager::RemoveUpdateListener(physicsUpdateListenerID);
        physicsUpdateListenerID = 0;
        registry.clear();
        pendingDestroy.clear();
    }

    void SceneManager::physicsUpdateCallback(void *self, void *info)
    {
        SceneManager &scene = *static_cast<SceneManager *>(self);
        JPH::BodyInterface &interface = vke_physics::PhysicsManager::GetBodyInterface();
        auto view = scene.registry.view<Transform, vke_component::RigidBody>();
        for (auto &&[entity, transform, rigidbody] : view.each())
        {
            JPH::RVec3 position;
            JPH::Quat rotation;
            interface.GetPositionAndRotation(rigidbody.bodyID, position, rotation);
            rigidbody.RecordPhysicsPose(glm::vec3(position.GetX(), position.GetY(), position.GetZ()),
                                        glm::quat(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()));

            // Visual consumers are synchronized by the frame's rigid-body presentation pass.
            scene.transformSystem.SetGlobalPosition(entity, glm::vec3(position.GetX(), position.GetY(), position.GetZ()), VKE_TRANSFORM_UPDATE_NONE);
            scene.transformSystem.SetGlobalRotation(entity, glm::quat(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()), VKE_TRANSFORM_UPDATE_NONE);
        }

        auto sensorView = scene.registry.view<Transform, vke_component::Sensor>();
        for (auto &&[entity, transform, sensor] : sensorView.each())
        {
            JPH::RVec3 position;
            JPH::Quat rotation;
            interface.GetPositionAndRotation(sensor.bodyID, position, rotation);

            scene.transformSystem.SetGlobalPosition(entity, glm::vec3(position.GetX(), position.GetY(), position.GetZ()));
            scene.transformSystem.SetGlobalRotation(entity, glm::quat(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()));
        }

        auto characterView = scene.registry.view<Transform, vke_component::CharacterController>();
        for (auto &&[entity, transform, controller] : characterView.each())
        {
            if (controller.character == nullptr)
                continue;

            JPH::RVec3 position = controller.character->GetPosition();
            scene.transformSystem.SetGlobalPosition(entity, glm::vec3(position.GetX(), position.GetY(), position.GetZ()));
        }
    }
}
