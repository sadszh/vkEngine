#include <scene.hpp>
#include <reflect/value_view.hpp>

namespace vke_component
{
    vke_common::Result<ScriptStateData> ScriptStateData::FromJSON(const nlohmann::json &json)
    {
        using namespace vke_common;
        if (auto valid = ValidateJSON(json); !valid)
            return std::unexpected(valid.error());
        const auto className = json["className"].get<std::string>();
        auto *manager = ScriptManager::GetInstance();
        if (!manager)
            return std::unexpected("ScriptManager is not initialized");
        auto type = manager->FindTypeInfo(className);
        if (!type)
            return std::unexpected("missing script TypeInfo: " + className);
        auto encoded = type->EncodeBinaryFromJson(json["data"]);
        if (!encoded)
            return std::unexpected(className + " at " + encoded.error().path + ": " + std::string(ToString(encoded.error().code)));
        if ((*encoded)->size() > INT32_MAX)
            return std::unexpected("script data exceeds interop size limit");
        return ScriptStateData{className, std::move(**encoded)};
    }

    vke_common::Result<nlohmann::json> ScriptStateData::ToJSON() const
    {
        using namespace vke_common;
        auto *manager = ScriptManager::GetInstance();
        if (!manager)
            return std::unexpected("ScriptManager is not initialized");
        auto type = manager->FindTypeInfo(className);
        if (!type)
            return std::unexpected("missing script TypeInfo: " + className);
        auto value = ValueView::Parse(type, data);
        if (!value)
            return std::unexpected(className + ": " + std::string(ToString(value.error().code)));
        return nlohmann::json{{"type", "script"}, {"className", className}, {"data", value->ToJSON()}};
    }
}

namespace vke_common
{
    Result<void> SceneData::loadComponent(const entt::entity entity,
                                          const nlohmann::json &component)
    {
        const auto &type = component["type"].get_ref<const std::string &>();
        if (type == "script")
        {
            auto script = vke_component::ScriptStateData::FromJSON(component);
            if (!script)
                return std::unexpected(script.error());
            if (!registry.all_of<ScriptDataList>(entity))
                registry.emplace<ScriptDataList>(entity);
            registry.get<ScriptDataList>(entity).push_back(std::move(*script));
            return {};
        }

        using Load = Result<void> (*)(entt::registry &, entt::entity, const nlohmann::json &);
        static const auto loaders = []
        {
            std::unordered_map<std::string_view, Load> table;
            ForEachSceneComponent([&]<typename Component>()
                                  {
                using Traits = SceneComponentTraits<Component>;
                using Data = typename Traits::Data;
                table.emplace(Traits::info.jsonName, +[](entt::registry &registry, entt::entity entity, const nlohmann::json &json) -> Result<void>
                {
                    if (auto valid = Data::ValidateJSON(json); !valid)
                        return valid;
                    registry.emplace<Data>(entity, json);
                    return {};
                }); });
            return table;
        }();
        if (auto it = loaders.find(type); it != loaders.end())
            return it->second(registry, entity, component);
        return std::unexpected("unknown component type: " + type);
    }

    Result<void> SceneData::componentToJSON(entt::entity entity, nlohmann::json &components, const std::unordered_map<entt::entity, vke_ds::id32_t> &ids) const
    {
        ForEachNonJointComponent([&]<typename Component>()
                                 {
            using Data = typename SceneComponentTraits<Component>::Data;
            if (const auto *data = registry.try_get<Data>(entity))
                components.push_back(data->ToJSON()); });

        if (const auto *scripts = registry.try_get<ScriptDataList>(entity))
            for (const auto &script : *scripts)
            {
                auto json = script.ToJSON();
                if (!json)
                    return std::unexpected(json.error());
                components.push_back(std::move(*json));
            }

        // Preserve the native null value until remapping: zero is a valid registry handle.
        const auto firstJoint = components.size();
        ForEachJointType([&]<typename Joint>()
                         {
            if (const auto *joint = registry.try_get<typename Joint::Data>(entity))
                components.push_back(joint->ToJSON(entt::to_integral(entt::entity{entt::null}))); });

        for (auto i = firstJoint; i < components.size(); ++i)
        {
            auto &joint = components[i];
            for (const auto *key : {"body1", "body2", "joint1", "joint2"})
            {
                auto field = joint.find(key);
                if (field == joint.end())
                    continue;
                const auto reference = static_cast<entt::entity>(field->get<uint32_t>());
                const auto it = ids.find(reference);
                if (it == ids.end())
                    return std::unexpected("joint references an entity outside the saved scene");
                *field = it->second;
            }
        }
        return {};
    }

    Result<void> SceneManager::validateComponentMutation(entt::entity entity) const
    {
        if (shuttingDown)
            return std::unexpected("SceneManager is shutting down");
        if (!registry.valid(entity))
            return std::unexpected("invalid entity");
        if (IsPendingDestroy(entity))
            return std::unexpected("entity is pending destruction");
        if (!registry.all_of<GameObject, Transform>(entity))
            return std::unexpected("entity requires GameObject and Transform");
        return {};
    }

    template <typename Component>
    Result<void> SceneManager::validateComponentAddition(entt::entity entity) const
    {
        if (auto valid = validateComponentMutation(entity); !valid)
            return valid;
        if (registry.all_of<Component>(entity))
            return std::unexpected("component already exists");
        return {};
    }

    template <typename Component, typename Data>
    Result<void> SceneManager::addComponent(entt::entity entity, Data data)
    {
        if (auto valid = validateComponentAddition<Component>(entity); !valid)
            return valid;
        if constexpr (requires { data.Validate(); })
            if (auto valid = data.Validate(); !valid)
                return valid;
        if constexpr (std::is_base_of_v<vke_component::Joint, Component>)
            if (auto valid = vke_physics::PhysicsManager::ValidateJointReferences(registry, entity, Component::Type, data); !valid)
                return valid;
        if constexpr (requires { data.ValidateAssets(); })
        {
            if (auto valid = data.ValidateAssets(); !valid)
                return valid;
            if (auto loaded = data.LoadAssets(); !loaded)
                return loaded;
        }
        if constexpr (std::is_same_v<Component, vke_component::DirectionalLight>)
            if (!vke_render::Renderer::GetInstance()->lightManager->CanAdd(vke_render::LightType::DIRECTIONAL_LIGHT))
                return std::unexpected("Directional light capacity exceeded");
        if constexpr (std::is_same_v<Component, vke_component::PointLight>)
            if (!vke_render::Renderer::GetInstance()->lightManager->CanAdd(vke_render::LightType::POINT_LIGHT))
                return std::unexpected("Point light capacity exceeded");
        if constexpr (std::is_same_v<Component, vke_component::SpotLight>)
            if (!vke_render::Renderer::GetInstance()->lightManager->CanAdd(vke_render::LightType::SPOT_LIGHT))
                return std::unexpected("Spot light capacity exceeded");
        addPreparedComponent<Component>(entity, data);
        if constexpr (std::is_same_v<Component, vke_component::SocketAttachment>)
            if (auto valid = registry.get<Component>(entity).BindSocket(registry, entity, data); !valid)
            {
                registry.remove<Component>(entity);
                return valid;
            }

        if constexpr (requires(Component &c) { c.Start(); })
            if (IsRunning())
                registry.get<Component>(entity).Start();
        if constexpr (std::is_base_of_v<vke_component::Joint, Component>)
            vke_physics::PhysicsManager::RefreshJoint(entity, Component::Type);
        else if constexpr (std::is_same_v<Component, vke_component::RigidBody>)
            vke_physics::PhysicsManager::RefreshBodyJoints(entity);
        return {};
    }

#define VKE_DEFINE_ADD(name, id, json, label, canAdd)                                                   \
    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::name##Data &data) \
    {                                                                                                   \
        return addComponent<vke_component::name>(entity, data);                                         \
    }
    VKE_SCENE_COMPONENT_TYPES(VKE_DEFINE_ADD)
    VKE_JOINT_TYPES(VKE_DEFINE_ADD)
#undef VKE_DEFINE_ADD

    Result<void> SceneManager::AddComponent(entt::entity entity, ComponentType type)
    {
        auto add = [&]<typename Component>() -> Result<void>
        {
            using Traits = SceneComponentTraits<Component>;
            using Data = typename Traits::Data;
            if constexpr (!Traits::info.canAddDefault)
            {
                if (auto valid = validateComponentAddition<Component>(entity); !valid)
                    return valid;
                if constexpr (std::is_same_v<Component, vke_component::SkeletonAnimator>)
                    return std::unexpected("SkeletonAnimator requires explicit material, mesh and skeleton data");
                return std::unexpected(std::string(Traits::info.displayName) + " requires explicit resource data");
            }
            else if constexpr (requires { Data::Default(); })
                return addComponent<Component>(entity, Data::Default());
            else
                return addComponent<Component>(entity, Data{});
        };
        return VisitSceneComponent(type, add, [&]() -> Result<void>
                                   {
            if (auto valid = validateComponentMutation(entity); !valid)
                return valid;
            if (type == ComponentType::Transform || (type == ComponentType::Script && ScriptManager::HasScripts(entity)))
                return std::unexpected("component already exists");
            if (type == ComponentType::Script)
                return std::unexpected("dynamic script addition is not supported");
            return std::unexpected("unknown component type"); });
    }

    template <typename Component>
    bool SceneManager::removeNativeComponent(entt::entity entity, bool waitForRendering)
    {
        if constexpr (std::is_empty_v<Component>)
        {
            if (!registry.all_of<Component>(entity))
                return false;
            Component::Unload(entity);
        }
        else
        {
            auto *component = registry.try_get<Component>(entity);
            if (!component)
                return false;
            if constexpr (std::is_same_v<Component, vke_component::RigidBody> || std::is_same_v<Component, vke_component::Sensor> ||
                          std::is_same_v<Component, vke_component::SkeletonAnimator>)
                if (ScriptManager::GetInstance())
                    ScriptManager::UnregisterComponentCallbacks(entity, SceneComponentTraits<Component>::info.type);
            // These components can own buffers still referenced by submitted work.
            if constexpr (std::is_same_v<Component, vke_component::RenderableObject> || std::is_same_v<Component, vke_component::SkeletonAnimator>)
                if (waitForRendering)
                    vke_render::Renderer::WaitIdle();
            if constexpr (requires { component->Unload(entity); })
                component->Unload(entity);
            else
                component->Unload();
        }
        registry.remove<Component>(entity);
        return true;
    }

    Result<void> SceneManager::RemoveComponent(entt::entity entity, ComponentType type)
    {
        if (auto valid = validateComponentMutation(entity); !valid)
            return valid;
        if (type == ComponentType::Transform)
            return std::unexpected("Transform cannot be removed");
        if (type == ComponentType::Script)
            return std::unexpected("dynamic script removal is not supported");
        auto remove = [&]<typename Component>()
        { return removeNativeComponent<Component>(entity, true); };
        if (!VisitSceneComponent(type, remove, []
                                 { return false; }))
            return std::unexpected("component does not exist");
        if (type == ComponentType::RigidBody)
        {
            // Restore surviving visual components from the authoritative transform.
            const auto position = registry.get<Transform>(entity).localPosition;
            transformSystem.SetLocalPosition(entity, position);
        }
        return {};
    }

    void SceneManager::unloadEntityFromEngine(entt::entity entity)
    {
        auto remove = [&]<typename Component>()
        { removeNativeComponent<Component>(entity, false); };
        ForEachJointType(remove);
        ForEachNonJointComponent(remove);
    }

    bool SceneManager::HasComponent(entt::entity entity, ComponentType type) const
    {
        if (!registry.valid(entity))
            return false;
        if (type == ComponentType::Transform)
            return registry.all_of<Transform>(entity);
        if (type == ComponentType::Script)
            return ScriptManager::HasScripts(entity);
        auto has = [&]<typename Component>()
        { return registry.all_of<Component>(entity); };
        return VisitSceneComponent(type, has, []
                                   { return false; });
    }
}
