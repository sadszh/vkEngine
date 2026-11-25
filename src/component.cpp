#include <component/camera.hpp>
#include <component/renderable_object.hpp>
#include <component/skeleton_animator.hpp>
#include <component/rigidbody.hpp>
#include <component/sensor.hpp>
#include <component/character_controller.hpp>
#include <component/light.hpp>
#include <component/canvas.hpp>
#include <component/script.hpp>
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
        const std::string type = component["type"];
        auto load = [&]<typename T>() -> Result<void>
        {
            if (auto valid = T::ValidateJSON(component); !valid)
                return valid;
            registry.emplace<T>(entity, component);
            return {};
        };
        if (type == "camera")
            return load.operator()<vke_component::CameraData>();
        if (type == "renderableObject")
            return load.operator()<vke_component::RenderableObjectData>();
        if (type == "canvas")
            return load.operator()<vke_component::CanvasData>();
        if (type == "animator")
            return load.operator()<vke_component::SkeletonAnimatorData>();
        if (type == "fixedJoint")
            return load.operator()<vke_component::FixedJointData>();
        if (type == "pointJoint")
            return load.operator()<vke_component::PointJointData>();
        if (type == "hingeJoint")
            return load.operator()<vke_component::HingeJointData>();
        if (type == "sliderJoint")
            return load.operator()<vke_component::SliderJointData>();
        if (type == "distanceJoint")
            return load.operator()<vke_component::DistanceJointData>();
        if (type == "coneJoint")
            return load.operator()<vke_component::ConeJointData>();
        if (type == "swingTwistJoint")
            return load.operator()<vke_component::SwingTwistJointData>();
        if (type == "sixDOFJoint")
            return load.operator()<vke_component::SixDOFJointData>();
        if (type == "gearJoint")
            return load.operator()<vke_component::GearJointData>();
        if (type == "rackAndPinionJoint")
            return load.operator()<vke_component::RackAndPinionJointData>();
        if (type == "pulleyJoint")
            return load.operator()<vke_component::PulleyJointData>();
        if (type == "rigidbody")
            return load.operator()<vke_component::RigidBodyData>();
        if (type == "sensor")
            return load.operator()<vke_component::SensorData>();
        if (type == "characterController")
            return load.operator()<vke_component::CharacterControllerData>();
        if (type == "audioSource")
            return load.operator()<vke_component::AudioSourceData>();
        if (type == "audioListener")
            return load.operator()<vke_component::AudioListenerData>();
        if (type == "navMeshTile")
            return load.operator()<vke_component::NavMeshTileData>();
        if (type == "navMeshAgent")
            return load.operator()<vke_component::NavMeshAgentData>();
        if (type == "navMeshRegion")
            return load.operator()<vke_component::NavMeshRegionData>();
        if (type == "directionalLight")
            return load.operator()<vke_component::DirectionalLightData>();
        if (type == "pointLight")
            return load.operator()<vke_component::PointLightData>();
        if (type == "spotLight")
            return load.operator()<vke_component::SpotLightData>();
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
        return std::unexpected("unknown component type: " + type);
    }

    Result<void> SceneData::componentToJSON(entt::entity entity, nlohmann::json &components, const std::unordered_map<entt::entity, vke_ds::id32_t> &ids) const
    {
        if (registry.all_of<vke_component::CameraData>(entity))
            components.push_back(registry.get<vke_component::CameraData>(entity).ToJSON());

        if (registry.all_of<vke_component::RenderableObjectData>(entity))
            components.push_back(registry.get<vke_component::RenderableObjectData>(entity).ToJSON());

        if (registry.all_of<vke_component::CanvasData>(entity))
            components.push_back(registry.get<vke_component::CanvasData>(entity).ToJSON());

        if (registry.all_of<vke_component::SkeletonAnimatorData>(entity))
            components.push_back(registry.get<vke_component::SkeletonAnimatorData>(entity).ToJSON());

        if (registry.all_of<vke_component::RigidBodyData>(entity))
            components.push_back(registry.get<vke_component::RigidBodyData>(entity).ToJSON());

        if (registry.all_of<vke_component::SensorData>(entity))
            components.push_back(registry.get<vke_component::SensorData>(entity).ToJSON());

        if (registry.all_of<vke_component::CharacterControllerData>(entity))
            components.push_back(registry.get<vke_component::CharacterControllerData>(entity).ToJSON());

        if (registry.all_of<vke_component::AudioSourceData>(entity))
            components.push_back(registry.get<vke_component::AudioSourceData>(entity).ToJSON());

        if (registry.all_of<vke_component::AudioListenerData>(entity))
            components.push_back(registry.get<vke_component::AudioListenerData>(entity).ToJSON());

        if (registry.all_of<vke_component::NavMeshTileData>(entity))
            components.push_back(registry.get<vke_component::NavMeshTileData>(entity).ToJSON());

        if (registry.all_of<vke_component::NavMeshAgentData>(entity))
            components.push_back(registry.get<vke_component::NavMeshAgentData>(entity).ToJSON());

        if (registry.all_of<vke_component::NavMeshRegionData>(entity))
            components.push_back(registry.get<vke_component::NavMeshRegionData>(entity).ToJSON());

        if (registry.all_of<vke_component::DirectionalLightData>(entity))
            components.push_back(registry.get<vke_component::DirectionalLightData>(entity).ToJSON());

        if (registry.all_of<vke_component::PointLightData>(entity))
            components.push_back(registry.get<vke_component::PointLightData>(entity).ToJSON());

        if (registry.all_of<vke_component::SpotLightData>(entity))
            components.push_back(registry.get<vke_component::SpotLightData>(entity).ToJSON());

        if (registry.all_of<ScriptDataList>(entity))
            for (const vke_component::ScriptStateData &script :
                 registry.get<ScriptDataList>(entity))
            {
                auto json = script.ToJSON();
                if (!json)
                    return std::unexpected(json.error());
                components.push_back(std::move(*json));
            }

        // Preserve the native null value until remapping: zero is a valid registry handle.
        const auto firstJoint = components.size();
        auto appendJoint = [&]<typename Data>()
        {
            if (const auto *joint = registry.try_get<Data>(entity))
                components.push_back(joint->ToJSON(entt::to_integral(entt::entity{entt::null})));
        };
        appendJoint.operator()<vke_component::FixedJointData>();
        appendJoint.operator()<vke_component::PointJointData>();
        appendJoint.operator()<vke_component::HingeJointData>();
        appendJoint.operator()<vke_component::SliderJointData>();
        appendJoint.operator()<vke_component::DistanceJointData>();
        appendJoint.operator()<vke_component::ConeJointData>();
        appendJoint.operator()<vke_component::SwingTwistJointData>();
        appendJoint.operator()<vke_component::SixDOFJointData>();
        appendJoint.operator()<vke_component::GearJointData>();
        appendJoint.operator()<vke_component::RackAndPinionJointData>();
        appendJoint.operator()<vke_component::PulleyJointData>();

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

    template <typename Component, typename Data>
    Result<void> SceneManager::addComponent(entt::entity entity, Data data)
    {
        if (auto valid = validateComponentMutation(entity); !valid)
            return valid;
        if (registry.all_of<Component>(entity))
            return std::unexpected("component already exists");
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
        addPreparedComponent<Component>(entity, data);
        if constexpr (requires(Component &c) { c.Start(); })
            if (IsRunning())
                registry.get<Component>(entity).Start();
        return {};
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::CameraData &data)
    {
        return addComponent<vke_component::Camera>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::RenderableObjectData &data)
    {
        return addComponent<vke_component::RenderableObject>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::SkeletonAnimatorData &data)
    {
        return addComponent<vke_component::SkeletonAnimator>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::RigidBodyData &data)
    {
        auto result = addComponent<vke_component::RigidBody>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshBodyJoints(entity);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::FixedJointData &data)
    {
        auto result = addComponent<vke_component::FixedJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::FixedJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::PointJointData &data)
    {
        auto result = addComponent<vke_component::PointJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::PointJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::HingeJointData &data)
    {
        auto result = addComponent<vke_component::HingeJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::HingeJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::SliderJointData &data)
    {
        auto result = addComponent<vke_component::SliderJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::SliderJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::DistanceJointData &data)
    {
        auto result = addComponent<vke_component::DistanceJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::DistanceJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::ConeJointData &data)
    {
        auto result = addComponent<vke_component::ConeJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::ConeJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::SwingTwistJointData &data)
    {
        auto result = addComponent<vke_component::SwingTwistJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::SwingTwistJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::SixDOFJointData &data)
    {
        auto result = addComponent<vke_component::SixDOFJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::SixDOFJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::GearJointData &data)
    {
        auto result = addComponent<vke_component::GearJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::GearJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::RackAndPinionJointData &data)
    {
        auto result = addComponent<vke_component::RackAndPinionJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::RackAndPinionJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::PulleyJointData &data)
    {
        auto result = addComponent<vke_component::PulleyJoint>(entity, data);
        if (result)
            vke_physics::PhysicsManager::RefreshJoint(entity, ComponentType::PulleyJoint);
        return result;
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::SensorData &data)
    {
        return addComponent<vke_component::Sensor>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::CharacterControllerData &data)
    {
        return addComponent<vke_component::CharacterController>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::DirectionalLightData &data)
    {
        return addComponent<vke_component::DirectionalLight>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::PointLightData &data)
    {
        return addComponent<vke_component::PointLight>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::SpotLightData &data)
    {
        return addComponent<vke_component::SpotLight>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::CanvasData &data)
    {
        return addComponent<vke_component::Canvas>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::AudioSourceData &data)
    {
        return addComponent<vke_component::AudioSource>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::AudioListenerData &data)
    {
        return addComponent<vke_component::AudioListener>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::NavMeshRegionData &data)
    {
        return addComponent<vke_component::NavMeshRegion>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::NavMeshTileData &data)
    {
        return addComponent<vke_component::NavMeshTile>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, const vke_component::NavMeshAgentData &data)
    {
        return addComponent<vke_component::NavMeshAgent>(entity, data);
    }

    Result<void> SceneManager::AddComponent(entt::entity entity, ComponentType componentType)
    {
        if (auto valid = validateComponentMutation(entity); !valid)
            return valid;
        if (HasComponent(entity, componentType))
            return std::unexpected("component already exists");
        using namespace vke_component;
        switch (componentType)
        {
        case ComponentType::Camera:
            return AddComponent(entity, CameraData{});
        case ComponentType::RenderableObject:
            return AddComponent(entity, RenderableObjectData::Default());
        case ComponentType::FixedJoint:
            return AddComponent(entity, FixedJointData{});
        case ComponentType::PointJoint:
            return AddComponent(entity, PointJointData{});
        case ComponentType::HingeJoint:
            return AddComponent(entity, HingeJointData{});
        case ComponentType::SliderJoint:
            return AddComponent(entity, SliderJointData{});
        case ComponentType::DistanceJoint:
            return AddComponent(entity, DistanceJointData{});
        case ComponentType::ConeJoint:
            return AddComponent(entity, ConeJointData{});
        case ComponentType::SwingTwistJoint:
            return AddComponent(entity, SwingTwistJointData{});
        case ComponentType::SixDOFJoint:
            return AddComponent(entity, SixDOFJointData{});
        case ComponentType::GearJoint:
            return AddComponent(entity, GearJointData{});
        case ComponentType::RackAndPinionJoint:
            return AddComponent(entity, RackAndPinionJointData{});
        case ComponentType::PulleyJoint:
            return AddComponent(entity, PulleyJointData{});
        case ComponentType::RigidBody:
            return AddComponent(entity, RigidBodyData{});
        case ComponentType::Sensor:
            return AddComponent(entity, SensorData{});
        case ComponentType::CharacterController:
            return AddComponent(entity, CharacterControllerData{});
        case ComponentType::DirectionalLight:
            return AddComponent(entity, DirectionalLightData{});
        case ComponentType::PointLight:
            return AddComponent(entity, PointLightData{});
        case ComponentType::SpotLight:
            return AddComponent(entity, SpotLightData{});
        case ComponentType::Canvas:
            return AddComponent(entity, CanvasData{});
        case ComponentType::AudioSource:
            return AddComponent(entity, AudioSourceData{});
        case ComponentType::AudioListener:
            return AddComponent(entity, AudioListenerData{});
        case ComponentType::NavMeshTile:
            return std::unexpected("NavMeshTile requires explicit resource data");
        case ComponentType::NavMeshAgent:
            return std::unexpected("NavMeshAgent requires explicit resource data");
        case ComponentType::NavMeshRegion:
            return AddComponent(entity, NavMeshRegionData{});
        case ComponentType::SkeletonAnimator:
            return std::unexpected("SkeletonAnimator requires explicit material, mesh and skeleton data");
        case ComponentType::Transform:
            return std::unexpected("Transform is created with the entity");
        case ComponentType::Script:
            return std::unexpected("dynamic script addition is not supported");
        default:
            return std::unexpected("unknown component type");
        }
    }

    Result<void> SceneManager::RemoveComponent(entt::entity entity, ComponentType componentType)
    {
        if (auto valid = validateComponentMutation(entity); !valid)
            return valid;
        if (componentType == ComponentType::Transform)
            return std::unexpected("Transform cannot be removed");
        if (componentType == ComponentType::Script)
            return std::unexpected("dynamic script removal is not supported");
        if (!HasComponent(entity, componentType))
            return std::unexpected("component does not exist");
        // Unlike registration, removal can release buffers still referenced by submitted work:
        // animators own skinning buffers, and a renderable may own the last reference to its mesh.
        // Camera/light/Canvas removal only changes CPU state or returns slots to per-frame pools.
        if (componentType == ComponentType::RenderableObject || componentType == ComponentType::SkeletonAnimator)
            vke_render::Renderer::WaitIdle();
        removeNativeComponent(entity, componentType);
        return {};
    }

    void SceneManager::removeNativeComponent(entt::entity entity, ComponentType componentType)
    {
        // Callback cleanup must run while the native body is still available for its ID lookup.
        if ((componentType == ComponentType::RigidBody || componentType == ComponentType::Sensor) &&
            ScriptManager::GetInstance())
            ScriptManager::UnregisterComponentCallbacks(entity, componentType);

        auto remove = [&]<typename Component>()
        {
            if (auto *component = registry.try_get<Component>(entity))
            {
                component->Unload();
                registry.remove<Component>(entity);
            }
        };
        auto removeLight = [&]<typename Component>()
        {
            if (!registry.all_of<Component>(entity))
                return;
            Component::Unload(entity);
            registry.remove<Component>(entity);
        };
        switch (componentType)
        {
        case ComponentType::Camera:
            remove.operator()<vke_component::Camera>();
            break;
        case ComponentType::RenderableObject:
            remove.operator()<vke_component::RenderableObject>();
            break;
        case ComponentType::SkeletonAnimator:
            remove.operator()<vke_component::SkeletonAnimator>();
            break;
        case ComponentType::FixedJoint:
            remove.operator()<vke_component::FixedJoint>();
            break;
        case ComponentType::PointJoint:
            remove.operator()<vke_component::PointJoint>();
            break;
        case ComponentType::HingeJoint:
            remove.operator()<vke_component::HingeJoint>();
            break;
        case ComponentType::SliderJoint:
            remove.operator()<vke_component::SliderJoint>();
            break;
        case ComponentType::DistanceJoint:
            remove.operator()<vke_component::DistanceJoint>();
            break;
        case ComponentType::ConeJoint:
            remove.operator()<vke_component::ConeJoint>();
            break;
        case ComponentType::SwingTwistJoint:
            remove.operator()<vke_component::SwingTwistJoint>();
            break;
        case ComponentType::SixDOFJoint:
            remove.operator()<vke_component::SixDOFJoint>();
            break;
        case ComponentType::GearJoint:
            remove.operator()<vke_component::GearJoint>();
            break;
        case ComponentType::RackAndPinionJoint:
            remove.operator()<vke_component::RackAndPinionJoint>();
            break;
        case ComponentType::PulleyJoint:
            remove.operator()<vke_component::PulleyJoint>();
            break;
        case ComponentType::RigidBody:
            remove.operator()<vke_component::RigidBody>();
            break;
        case ComponentType::Sensor:
            remove.operator()<vke_component::Sensor>();
            break;
        case ComponentType::CharacterController:
            remove.operator()<vke_component::CharacterController>();
            break;
        case ComponentType::DirectionalLight:
            removeLight.operator()<vke_component::DirectionalLight>();
            break;
        case ComponentType::PointLight:
            removeLight.operator()<vke_component::PointLight>();
            break;
        case ComponentType::SpotLight:
            removeLight.operator()<vke_component::SpotLight>();
            break;
        case ComponentType::Canvas:
            remove.operator()<vke_component::Canvas>();
            break;
        case ComponentType::AudioSource:
            remove.operator()<vke_component::AudioSource>();
            break;
        case ComponentType::AudioListener:
            remove.operator()<vke_component::AudioListener>();
            break;
        case ComponentType::NavMeshTile:
            remove.operator()<vke_component::NavMeshTile>();
            break;
        case ComponentType::NavMeshAgent:
            remove.operator()<vke_component::NavMeshAgent>();
            break;
        case ComponentType::NavMeshRegion:
            remove.operator()<vke_component::NavMeshRegion>();
            break;
        default:
            break;
        }
    }

    bool SceneManager::HasComponent(entt::entity entity, ComponentType componentType) const
    {
        if (!registry.valid(entity))
            return false;

        switch (componentType)
        {
        case ComponentType::Transform:
            return registry.all_of<vke_common::Transform>(entity);
        case ComponentType::Camera:
            return registry.all_of<vke_component::Camera>(entity);
        case ComponentType::RenderableObject:
            return registry.all_of<vke_component::RenderableObject>(entity);
        case ComponentType::SkeletonAnimator:
            return registry.all_of<vke_component::SkeletonAnimator>(entity);
        case ComponentType::FixedJoint:
            return registry.all_of<vke_component::FixedJoint>(entity);
        case ComponentType::PointJoint:
            return registry.all_of<vke_component::PointJoint>(entity);
        case ComponentType::HingeJoint:
            return registry.all_of<vke_component::HingeJoint>(entity);
        case ComponentType::SliderJoint:
            return registry.all_of<vke_component::SliderJoint>(entity);
        case ComponentType::DistanceJoint:
            return registry.all_of<vke_component::DistanceJoint>(entity);
        case ComponentType::ConeJoint:
            return registry.all_of<vke_component::ConeJoint>(entity);
        case ComponentType::SwingTwistJoint:
            return registry.all_of<vke_component::SwingTwistJoint>(entity);
        case ComponentType::SixDOFJoint:
            return registry.all_of<vke_component::SixDOFJoint>(entity);
        case ComponentType::GearJoint:
            return registry.all_of<vke_component::GearJoint>(entity);
        case ComponentType::RackAndPinionJoint:
            return registry.all_of<vke_component::RackAndPinionJoint>(entity);
        case ComponentType::PulleyJoint:
            return registry.all_of<vke_component::PulleyJoint>(entity);
        case ComponentType::RigidBody:
            return registry.all_of<vke_component::RigidBody>(entity);
        case ComponentType::Sensor:
            return registry.all_of<vke_component::Sensor>(entity);
        case ComponentType::CharacterController:
            return registry.all_of<vke_component::CharacterController>(entity);
        case ComponentType::DirectionalLight:
            return registry.all_of<vke_component::DirectionalLight>(entity);
        case ComponentType::PointLight:
            return registry.all_of<vke_component::PointLight>(entity);
        case ComponentType::SpotLight:
            return registry.all_of<vke_component::SpotLight>(entity);
        case ComponentType::Script:
            return ScriptManager::HasScripts(entity);
        case ComponentType::Canvas:
            return registry.all_of<vke_component::Canvas>(entity);
        case ComponentType::AudioSource:
            return registry.all_of<vke_component::AudioSource>(entity);
        case ComponentType::AudioListener:
            return registry.all_of<vke_component::AudioListener>(entity);
        case ComponentType::NavMeshTile:
            return registry.all_of<vke_component::NavMeshTile>(entity);
        case ComponentType::NavMeshAgent:
            return registry.all_of<vke_component::NavMeshAgent>(entity);
        case ComponentType::NavMeshRegion:
            return registry.all_of<vke_component::NavMeshRegion>(entity);
        default:
            return false;
        }
    }
}
