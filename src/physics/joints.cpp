#include <scene.hpp>
#include <component/joint.hpp>

namespace vke_physics
{
    using namespace vke_component;
    using vke_common::ComponentType;
    namespace
    {
        uint64_t JointKey(entt::entity entity, ComponentType type)
        {
            return uint64_t(static_cast<uint32_t>(type)) << 32 | static_cast<uint32_t>(entity);
        }
        entt::entity JointEntity(uint64_t key) { return static_cast<entt::entity>(uint32_t(key)); }
        ComponentType JointType(uint64_t key) { return static_cast<ComponentType>(key >> 32); }
        ComponentType SecondType(ComponentType type)
        {
            return type == ComponentType::GearJoint ? ComponentType::HingeJoint : ComponentType::SliderJoint;
        }
    }

    void PhysicsManager::RegisterJoint(entt::entity entity, ComponentType type, const JointReferences &data)
    {
        const auto key = JointKey(entity, type);
        auto add = [key](auto &map, auto target)
        {
            auto &references = map[target];
            if (std::find(references.begin(), references.end(), key) == references.end())
                references.push_back(key);
        };
        for (auto body : {data.body1, data.body2})
            if (body != entt::null)
                add(instance->bodyJoints, body);
        if (data.joint1 != entt::null)
        {
            add(instance->jointDependents, JointKey(data.joint1, ComponentType::HingeJoint));
            add(instance->jointDependents, JointKey(data.joint2, SecondType(type)));
        }
    }

    void PhysicsManager::UnregisterJoint(entt::entity entity, ComponentType type, const JointReferences &data)
    {
        const auto key = JointKey(entity, type);
        auto remove = [key](auto &map, auto target)
        {
            auto it = map.find(target);
            if (it == map.end())
                return;
            std::erase(it->second, key);
            if (it->second.empty())
                map.erase(it);
        };
        for (auto body : {data.body1, data.body2})
            if (body != entt::null)
                remove(instance->bodyJoints, body);
        if (data.joint1 != entt::null)
        {
            remove(instance->jointDependents, JointKey(data.joint1, ComponentType::HingeJoint));
            remove(instance->jointDependents, JointKey(data.joint2, SecondType(type)));
        }
    }

    void PhysicsManager::SuspendJoint(entt::entity entity, ComponentType type)
    {
        if (auto it = instance->jointDependents.find(JointKey(entity, type)); it != instance->jointDependents.end())
            for (auto dependent : it->second)
                SuspendJoint(JointEntity(dependent), JointType(dependent));
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        if (auto *joint = FindJoint(registry, entity, type))
            joint->unloadConstraint();
    }

    void PhysicsManager::RefreshJoint(entt::entity entity, ComponentType type)
    {
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        if (auto *joint = FindJoint(registry, entity, type))
            joint->loadConstraint();
        if (auto it = instance->jointDependents.find(JointKey(entity, type)); it != instance->jointDependents.end())
            for (auto dependent : it->second)
                RefreshJoint(JointEntity(dependent), JointType(dependent));
    }

    void PhysicsManager::SuspendBodyJoints(entt::entity entity)
    {
        if (auto it = instance->bodyJoints.find(entity); it != instance->bodyJoints.end())
            for (auto key : it->second)
                SuspendJoint(JointEntity(key), JointType(key));
    }

    void PhysicsManager::RefreshBodyJoints(entt::entity entity)
    {
        if (auto it = instance->bodyJoints.find(entity); it != instance->bodyJoints.end())
            for (auto key : it->second)
                RefreshJoint(JointEntity(key), JointType(key));
    }

    vke_common::Result<void> PhysicsManager::ValidateJointReferences(const entt::registry &registry,
                                                                     entt::entity entity, ComponentType type, const JointReferences &data)
    {
        for (auto body : {data.body1, data.body2})
            if (body != entt::null && (!registry.valid(body) || vke_common::SceneManager::GetInstance()->IsPendingDestroy(body)))
                return std::unexpected("invalid or pending-destroy body entity");
        if (data.joint1 != entt::null)
        {
            const auto *a = registry.try_get<HingeJoint>(data.joint1);
            const Joint *b = type == ComponentType::GearJoint ? static_cast<const Joint *>(registry.try_get<HingeJoint>(data.joint2)) : registry.try_get<SliderJoint>(data.joint2);
            if (!a || !b || vke_common::SceneManager::GetInstance()->IsPendingDestroy(data.joint1) ||
                vke_common::SceneManager::GetInstance()->IsPendingDestroy(data.joint2))
                return std::unexpected("missing transmission joint");
            if (data.body1 == entt::null || a->GetReferences().body2 != data.body1 || b->GetReferences().body2 != data.body2)
                return std::unexpected("transmission joints must have the corresponding gear/rack as body2");
        }
        if (auto it = instance->jointDependents.find(JointKey(entity, type)); it != instance->jointDependents.end())
            for (auto dependent : it->second)
            {
                const Joint *joint = JointType(dependent) == ComponentType::GearJoint ? static_cast<const Joint *>(registry.try_get<GearJoint>(JointEntity(dependent))) : registry.try_get<RackAndPinionJoint>(JointEntity(dependent));
                const auto &other = joint->GetReferences();
                const bool first = other.joint1 == entity && type == ComponentType::HingeJoint;
                if (data.body2 != (first ? other.body1 : other.body2))
                    return std::unexpected("detach dependent transmissions before changing joint body2");
            }
        return {};
    }
}
