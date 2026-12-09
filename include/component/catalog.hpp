#pragma once

#include <component.hpp>
#include <component/camera.hpp>
#include <component/renderable_object.hpp>
#include <component/skeleton_animator.hpp>
#include <component/socket_attachment.hpp>
#include <component/rigidbody.hpp>
#include <component/joint.hpp>
#include <component/sensor.hpp>
#include <component/character_controller.hpp>
#include <component/canvas.hpp>
#include <component/audio_source.hpp>
#include <component/audio_listener.hpp>
#include <component/navmesh_region.hpp>
#include <component/navmesh_surface.hpp>
#include <component/navmesh_link.hpp>
#include <component/navmesh_tile.hpp>
#include <component/navmesh_agent.hpp>
#include <component/navmesh_obstacle.hpp>
#include <component/light.hpp>
#include <component/decal.hpp>

namespace vke_common
{
    template <typename Component>
    struct SceneComponentTraits;

#define VKE_COMPONENT_TRAITS(name, id, json, label, canAdd) \
    template <>                                             \
    struct SceneComponentTraits<vke_component::name>        \
    {                                                       \
        using Data = vke_component::name##Data;             \
        static constexpr auto &info = component_info::name; \
    };
    VKE_SCENE_COMPONENT_TYPES(VKE_COMPONENT_TRAITS)
    VKE_JOINT_TYPES(VKE_COMPONENT_TRAITS)
#undef VKE_COMPONENT_TRAITS

#define VKE_VISIT_TYPE(name, id, json, label, canAdd) visit.template operator()<vke_component::name>();

    template <typename Visitor>
    void ForEachNonJointComponent(Visitor &&visit)
    {
        VKE_SCENE_COMPONENT_TYPES(VKE_VISIT_TYPE)
    }

    template <typename Visitor>
    void ForEachJointType(Visitor &&visit)
    {
        VKE_JOINT_TYPES(VKE_VISIT_TYPE)
    }

#undef VKE_VISIT_TYPE

    template <typename Visitor>
    void ForEachSceneComponent(Visitor &&visit)
    {
        ForEachNonJointComponent(visit);
        ForEachJointType(visit);
    }

    template <typename Visitor, typename OnUnknown>
    auto VisitSceneComponent(ComponentType type, Visitor &&visit, OnUnknown &&onUnknown)
    {
        switch (type)
        {
#define VKE_VISIT_CASE(name, id, json, label, canAdd) \
    case ComponentType::name:                         \
        return visit.template operator()<vke_component::name>();
            VKE_SCENE_COMPONENT_TYPES(VKE_VISIT_CASE)
            VKE_JOINT_TYPES(VKE_VISIT_CASE)
#undef VKE_VISIT_CASE
        default:
            return onUnknown();
        }
    }
}
