#include <interop/animation.hpp>
#include <component/skeleton_animator.hpp>
#include <scene.hpp>

namespace vke_interop
{
    static Vector3<float> toInterop(const glm::vec3 &value)
    {
        return {value.x, value.y, value.z};
    }

    static Quaternion<float> toInterop(const glm::quat &value)
    {
        return {value.x, value.y, value.z, value.w};
    }

    static vke_component::SkeletonAnimator *getSkeletonAnimator(uint32_t entity)
    {
        auto *scene = vke_common::SceneManager::GetInstance();
        entt::entity ent = static_cast<entt::entity>(entity);
        if (!scene || !scene->registry.valid(ent) || scene->IsPendingDestroy(ent) ||
            !scene->registry.all_of<vke_component::SkeletonAnimator>(ent))
            return nullptr;

        return &scene->registry.get<vke_component::SkeletonAnimator>(ent);
    }

    uint32_t VKE_INTEROP_CDECL AddSkeletonAnimatorIK(uint32_t entity, const char *name, uint32_t length)
    {
        auto *animator = getSkeletonAnimator(entity);
        if (!animator || !name)
            return 0;
        return animator->AddIK(std::string_view(name, length)).value_or(0);
    }

    int32_t VKE_INTEROP_CDECL RemoveSkeletonAnimatorIK(uint32_t entity, uint32_t id)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && animator->RemoveIK(id).has_value();
    }

    int32_t VKE_INTEROP_CDECL ClearSkeletonAnimatorIK(uint32_t entity)
    {
        auto *animator = getSkeletonAnimator(entity);
        if (!animator)
            return 0;
        animator->ClearIK();
        return 1;
    }

    uint32_t VKE_INTEROP_CDECL GetSkeletonAnimatorIKCount(uint32_t entity)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator ? static_cast<uint32_t>(animator->GetIKStates().size()) : 0;
    }

    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorIK(uint32_t entity, uint32_t id, NativeSkeletonIKState *state)
    {
        auto *animator = getSkeletonAnimator(entity);
        if (!animator || !state)
            return 0;
        const auto *ik = animator->GetIK(id);
        if (!ik)
            return 0;
        const auto &settings = ik->settings;
        *state = {toInterop(settings.target), toInterop(settings.poleDirection),
                  settings.weight, settings.soften, settings.twist,
                  static_cast<int32_t>(animator->skeleton->ik[ik->binding].definition.type), ik->reached};
        return 1;
    }

    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorTwoBoneIK(uint32_t entity, uint32_t id,
                                                           const Vector3<float> *target, const Vector3<float> *pole, float weight, float soften, float twist)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && target && pole && animator->SetTwoBoneIK(id, {target->x, target->y, target->z}, {pole->x, pole->y, pole->z}, weight, soften, twist).has_value();
    }

    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorAimIK(uint32_t entity, uint32_t id,
                                                       const Vector3<float> *target, const Vector3<float> *pole, float weight, float twist)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && target && pole && animator->SetAimIK(id, {target->x, target->y, target->z}, {pole->x, pole->y, pole->z}, weight, twist).has_value();
    }

    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorJointModelPosition(uint32_t entity, uint32_t joint, Vector3<float> *position)
    {
        auto *animator = getSkeletonAnimator(entity);
        if (!animator || !position)
            return 0;
        auto matrix = animator->GetJointModelTransform(joint);
        if (!matrix)
            return 0;
        *position = toInterop(glm::vec3((*matrix)[3]));
        return 1;
    }

    static vke_component::SkeletonAnimator::AnimationState *getAnimationState(uint32_t entity, uint32_t index)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && index < animator->animations.size() ? &animator->animations[index] : nullptr;
    }

    uint64_t VKE_INTEROP_CDECL AddAnimationEvent(uint32_t entity, uint32_t index, float ratio, const char *name, uint32_t length)
    {
        auto *state = getAnimationState(entity, index);
        if (!state || !name)
            return 0;
        return state->events.Add(ratio, std::string(name, length)).value_or(0);
    }

    int32_t VKE_INTEROP_CDECL UpdateAnimationEvent(uint32_t entity, uint32_t index, uint64_t id, float ratio, const char *name, uint32_t length)
    {
        auto *state = getAnimationState(entity, index);
        return state && name && state->events.Update(id, ratio, std::string(name, length)).has_value();
    }

    int32_t VKE_INTEROP_CDECL RemoveAnimationEvent(uint32_t entity, uint32_t index, uint64_t id)
    {
        auto *state = getAnimationState(entity, index);
        return state && state->events.Remove(id);
    }

    int32_t VKE_INTEROP_CDECL ClearAnimationEvents(uint32_t entity, uint32_t index)
    {
        auto *state = getAnimationState(entity, index);
        if (!state)
            return 0;
        state->events.Clear();
        return 1;
    }

    int32_t VKE_INTEROP_CDECL ReadAnimationEvents(uint32_t entity, uint32_t index, void *context, ReceiveAnimationEventFn receive)
    {
        auto *state = getAnimationState(entity, index);
        if (!state || !receive)
            return 0;
        for (const auto &marker : state->events.GetMarkers())
        {
            NativeAnimationEvent event{state->animation->handle,
                                       marker.id, entity, index, marker.timeRatio, state->weight, 0, 0};
            receive(context, &event, marker.name.data(), static_cast<uint32_t>(marker.name.size()));
        }
        return 1;
    }

    int32_t VKE_INTEROP_CDECL SetAnimationEventsEnabled(uint32_t entity, uint32_t index, int32_t enabled)
    {
        auto *state = getAnimationState(entity, index);
        if (!state)
            return 0;
        state->eventsEnabled = enabled != 0;
        return 1;
    }

    int32_t VKE_INTEROP_CDECL GetAnimationEventsEnabled(uint32_t entity, uint32_t index)
    {
        auto *state = getAnimationState(entity, index);
        return state ? static_cast<int32_t>(state->eventsEnabled) : -1;
    }

    void VKE_INTEROP_CDECL DrainAnimationNotifications(void *context, ReceiveAnimationEventFn receive)
    {
        auto *scene = vke_common::SceneManager::GetInstance();
        for (auto entity : scene->registry.view<vke_component::SkeletonAnimator>())
        {
            auto &animator = scene->registry.get<vke_component::SkeletonAnimator>(entity);
            if (scene->IsPendingDestroy(entity))
            {
                animator.ClearNotifications();
                continue;
            }
            for (const auto &notification : animator.GetNotifications())
            {
                NativeAnimationEvent event{notification.animation, notification.eventID,
                                           static_cast<uint32_t>(entity), notification.animationIndex, notification.timeRatio,
                                           notification.weight, notification.direction, notification.completed ? 1 : 0};
                receive(context, &event, notification.name.data(), static_cast<uint32_t>(notification.name.size()));
            }
            animator.ClearNotifications();
        }
    }

    uint32_t VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationCount(uint32_t entity)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        return animator == nullptr ? 0 : animator->GetAnimationCount();
    }

    uint32_t VKE_INTEROP_CDECL GetSkeletonAnimatorJointCount(uint32_t entity)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator ? animator->GetJointCount() : 0;
    }

    int32_t VKE_INTEROP_CDECL FindSkeletonAnimatorJoint(uint32_t entity, const char *name, uint32_t length)
    {
        auto *animator = getSkeletonAnimator(entity);
        if (!animator || (!name && length != 0))
            return -3;
        return animator->FindJoint(std::string_view(name ? name : "", length));
    }

    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorJointWeight(uint32_t entity, uint32_t index, uint32_t joint, float weight)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && animator->SetJointWeight(index, joint, weight).has_value();
    }

    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorSubtreeWeight(uint32_t entity, uint32_t index, uint32_t joint, float weight)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && animator->SetSubtreeWeight(index, joint, weight).has_value();
    }

    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorJointWeights(uint32_t entity, uint32_t index, const float *weights, uint32_t count)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && weights && animator->SetJointWeights(index, {weights, count}).has_value();
    }

    int32_t VKE_INTEROP_CDECL ResetSkeletonAnimatorJointWeights(uint32_t entity, uint32_t index)
    {
        auto *animator = getSkeletonAnimator(entity);
        return animator && animator->ResetJointWeights(index).has_value();
    }

    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorJointWeight(uint32_t entity, uint32_t index, uint32_t joint, float *weight)
    {
        auto *animator = getSkeletonAnimator(entity);
        if (!animator || !weight)
            return 0;
        const auto result = animator->GetJointWeight(index, joint);
        if (!result)
            return 0;
        *weight = *result;
        return 1;
    }

    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationSpeed(uint32_t entity, uint32_t index, float speed)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        if (animator != nullptr)
            if (auto result = animator->SetAnimationSpeed(index, speed); !result)
                VKE_LOG_ERROR("Cannot set animation speed: {}", result.error())
    }

    float VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationSpeed(uint32_t entity, uint32_t index)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        return animator == nullptr ? 0.0f : animator->GetAnimationSpeed(index).value_or(0.0f);
    }

    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationTimeRatio(uint32_t entity, uint32_t index, float ratio)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        if (animator != nullptr)
            if (auto result = animator->SetAnimationTimeRatio(index, ratio); !result)
                VKE_LOG_ERROR("Cannot set animation time ratio: {}", result.error())
    }

    float VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationTimeRatio(uint32_t entity, uint32_t index)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        return animator == nullptr ? 0.0f : animator->GetAnimationTimeRatio(index).value_or(0.0f);
    }

    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationLoop(uint32_t entity, uint32_t index, int32_t loop)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        if (animator != nullptr)
            if (auto result = animator->SetAnimationLoop(index, loop != 0); !result)
                VKE_LOG_ERROR("Cannot set animation loop: {}", result.error())
    }

    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationLoop(uint32_t entity, uint32_t index)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        return animator != nullptr && animator->GetAnimationLoop(index).value_or(false) ? 1 : 0;
    }

    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationPlaying(uint32_t entity, uint32_t index, int32_t playing)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        if (animator != nullptr)
            if (auto result = animator->SetAnimationPlaying(index, playing != 0); !result)
                VKE_LOG_ERROR("Cannot set animation playing: {}", result.error())
    }

    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationPlaying(uint32_t entity, uint32_t index)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        return animator != nullptr && animator->GetAnimationPlaying(index).value_or(false) ? 1 : 0;
    }

    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationWeight(uint32_t entity, uint32_t index, float weight)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        if (animator != nullptr)
            if (auto result = animator->SetAnimationWeight(index, weight); !result)
                VKE_LOG_ERROR("Cannot set animation weight: {}", result.error())
    }

    float VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationWeight(uint32_t entity, uint32_t index)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        return animator == nullptr ? 0.0f : animator->GetAnimationWeight(index).value_or(0.0f);
    }

    void VKE_INTEROP_CDECL SetSkeletonAnimatorBlendWeights(uint32_t entity, const float *weights, uint32_t count)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        if (animator != nullptr)
            if (auto result = animator->SetBlendWeights(weights, count); !result)
                VKE_LOG_ERROR("Cannot set animation blend weights: {}", result.error())
    }

    void VKE_INTEROP_CDECL GetSkeletonAnimatorRootMotionDeltaPosition(uint32_t entity, Vector3<float> *position)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        *position = animator == nullptr ? Vector3<float>{} : toInterop(animator->rootMotionDeltaPosition);
    }

    void VKE_INTEROP_CDECL GetSkeletonAnimatorRootMotionDeltaRotation(uint32_t entity, Quaternion<float> *rotation)
    {
        vke_component::SkeletonAnimator *animator = getSkeletonAnimator(entity);
        *rotation = animator == nullptr ? Quaternion<float>{0.0f, 0.0f, 0.0f, 1.0f} : toInterop(animator->rootMotionDeltaRotation);
    }
}
