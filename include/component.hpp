#ifndef COMPONENT_H
#define COMPONENT_H

#include <cstdint>

// Entries carry the stable interop ID, scene JSON name, editor label and default-add capability.
#define VKE_SCENE_COMPONENT_TYPES(X)                                              \
    X(Camera, 1, "camera", "Camera", true)                                        \
    X(RenderableObject, 2, "renderableObject", "RenderableObject", true)          \
    X(Canvas, 14, "canvas", "Canvas", true)                                       \
    X(SkeletonAnimator, 3, "animator", "SkeletonAnimator", false)                 \
    X(SocketAttachment, 33, "socketAttachment", "SocketAttachment", true)         \
    X(RigidBody, 4, "rigidbody", "RigidBody", true)                               \
    X(Sensor, 5, "sensor", "Sensor", true)                                        \
    X(CharacterController, 6, "characterController", "CharacterController", true) \
    X(AudioSource, 12, "audioSource", "AudioSource", true)                        \
    X(AudioListener, 13, "audioListener", "AudioListener", true)                  \
    X(NavMeshTile, 16, "navMeshTile", "NavMeshTile", false)                       \
    X(NavMeshObstacle, 29, "navMeshObstacle", "NavMeshObstacle", true)            \
    X(NavMeshAgent, 17, "navMeshAgent", "NavMeshAgent", false)                    \
    X(NavMeshLink, 31, "navMeshLink", "NavMeshLink", true)                        \
    X(NavMeshSurface, 30, "navMeshSurface", "NavMeshSurface", true)               \
    X(NavMeshRegion, 15, "navMeshRegion", "NavMeshRegion", true)                  \
    X(DirectionalLight, 7, "directionalLight", "DirectionalLight", true)          \
    X(PointLight, 8, "pointLight", "PointLight", true)                            \
    X(Decal, 32, "decal", "Decal", true)                                          \
    X(SpotLight, 9, "spotLight", "SpotLight", true)

#define VKE_JOINT_TYPES(X)                                                       \
    X(FixedJoint, 18, "fixedJoint", "Fixed Joint", true)                         \
    X(PointJoint, 19, "pointJoint", "Point Joint", true)                         \
    X(HingeJoint, 20, "hingeJoint", "Hinge Joint", true)                         \
    X(SliderJoint, 21, "sliderJoint", "Slider Joint", true)                      \
    X(DistanceJoint, 22, "distanceJoint", "Distance Joint", true)                \
    X(ConeJoint, 23, "coneJoint", "Cone Joint", true)                            \
    X(SwingTwistJoint, 24, "swingTwistJoint", "SwingTwist Joint", true)          \
    X(SixDOFJoint, 25, "sixDOFJoint", "SixDOF Joint", true)                      \
    X(GearJoint, 26, "gearJoint", "Gear Joint", true)                            \
    X(RackAndPinionJoint, 27, "rackAndPinionJoint", "RackAndPinion Joint", true) \
    X(PulleyJoint, 28, "pulleyJoint", "Pulley Joint", true)

namespace vke_common
{
    enum class ComponentType : int32_t
    {
        Transform = 0,
        Script = 10,
#define VKE_COMPONENT_ID(name, id, json, label, canAdd) name = id,
        VKE_SCENE_COMPONENT_TYPES(VKE_COMPONENT_ID)
        VKE_JOINT_TYPES(VKE_COMPONENT_ID)
#undef VKE_COMPONENT_ID
    };

    struct ComponentInfo
    {
        ComponentType type;
        const char *jsonName;
        const char *displayName;
        bool canAddDefault;
    };

    namespace component_info
    {
#define VKE_COMPONENT_INFO(name, id, json, label, canAdd) \
    inline constexpr ComponentInfo name{ComponentType::name, json, label, canAdd};
        VKE_SCENE_COMPONENT_TYPES(VKE_COMPONENT_INFO)
        VKE_JOINT_TYPES(VKE_COMPONENT_INFO)
#undef VKE_COMPONENT_INFO
    }
}

#endif
