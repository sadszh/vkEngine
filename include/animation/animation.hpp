#ifndef ANIMATION_H
#define ANIMATION_H

#include <common.hpp>
#include <animation/animation_events.hpp>
#include <animation/skeleton_socket.hpp>
#include <animation/skeleton_ik.hpp>
#include <cmath>
#include <string_view>
#include <glm/gtc/quaternion.hpp>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/track.h>
#include <ozz/animation/runtime/skeleton.h>

namespace vke_anim
{

    class Skeleton
    {
    public:
        vke_common::AssetHandle handle;
        ozz::animation::Skeleton skeleton;
        std::vector<SkeletonSocket> sockets;
        std::vector<SkeletonIKBinding> ik;

        int FindSocket(std::string_view name) const
        {
            for (size_t i = 0; i < sockets.size(); ++i)
                if (sockets[i].name == name)
                    return static_cast<int>(i);
            return -1;
        }

        Skeleton() = default;
        Skeleton(vke_common::AssetHandle hdl) : handle(hdl) {}

        // -1: missing; -2: ambiguous. Indices belong to this skeleton.
        int FindJoint(std::string_view name) const
        {
            int result = -1;
            const auto names = skeleton.joint_names();
            for (int i = 0; i < names.size(); ++i)
                if (name == names[i])
                {
                    if (result != -1)
                        return -2;
                    result = i;
                }
            return result;
        }
    };

    class Animation
    {
    public:
        vke_common::AssetHandle handle;
        ozz::animation::Animation animation;
        bool hasRootMotion;
        bool isAdditive = false;
        AnimationEventTrack events;
        ozz::animation::Float3Track rootMotionPosition;
        ozz::animation::QuaternionTrack rootMotionRotation;
        // Track-space cycle transform M(1) * inverse(M(0)), computed on load.
        glm::vec3 rootMotionCyclePosition{0.0f};
        glm::quat rootMotionCycleRotation{1.0f, 0.0f, 0.0f, 0.0f};

        Animation() : handle(0), hasRootMotion(false) {}
        Animation(vke_common::AssetHandle hdl) : handle(hdl), hasRootMotion(false) {}

        float Duration() const
        {
            return animation.duration();
        }

        vke_common::Result<void> ValidateSkeleton(const ozz::animation::Skeleton &skeleton) const
        {
            if (animation.num_tracks() != skeleton.num_joints())
                return std::unexpected("animation: track count must match skeleton joint count");
            if (!std::isfinite(Duration()) || Duration() <= 0.0f)
                return std::unexpected("animation: duration must be finite and positive");
            return {};
        }
    };
}

#endif
