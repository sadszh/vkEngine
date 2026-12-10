#ifndef INTEROP_ANIMATION_H
#define INTEROP_ANIMATION_H

#include <cstdint>
#include <interop/interop.hpp>
#include <interop/math.hpp>

namespace vke_interop
{
    struct NativeSkeletonIKState
    {
        Vector3<float> target, poleDirection;
        float weight, soften, twist;
        int32_t type, reached;
    };

    struct NativeAnimationEvent
    {
        uint64_t animation, eventID;
        uint32_t entity, animationIndex;
        float timeRatio, weight;
        int32_t direction, completed;
    };
    using ReceiveAnimationEventFn = void(VKE_INTEROP_CDECL *)(void *, const NativeAnimationEvent *, const char *, uint32_t);

    using AddSkeletonAnimatorIKFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t, const char *, uint32_t);
    using RemoveSkeletonAnimatorIKFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using ClearSkeletonAnimatorIKFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using GetSkeletonAnimatorIKCountFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using GetSkeletonAnimatorIKFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, NativeSkeletonIKState *);
    using SetSkeletonAnimatorTwoBoneIKFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, const Vector3<float> *, const Vector3<float> *, float, float, float);
    using SetSkeletonAnimatorAimIKFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, const Vector3<float> *, const Vector3<float> *, float, float);
    using GetSkeletonAnimatorJointModelPositionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, Vector3<float> *);
    using GetSkeletonAnimatorAnimationCountFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using GetSkeletonAnimatorJointCountFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using FindSkeletonAnimatorJointFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, const char *, uint32_t);
    using SetSkeletonAnimatorJointWeightFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, uint32_t, float);
    using SetSkeletonAnimatorSubtreeWeightFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, uint32_t, float);
    using SetSkeletonAnimatorJointWeightsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, const float *, uint32_t);
    using ResetSkeletonAnimatorJointWeightsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using GetSkeletonAnimatorJointWeightFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, uint32_t, float *);
    using SetSkeletonAnimatorAnimationSpeedFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, float);
    using GetSkeletonAnimatorAnimationSpeedFn = float(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using SetSkeletonAnimatorAnimationTimeRatioFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, float);
    using GetSkeletonAnimatorAnimationTimeRatioFn = float(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using SetSkeletonAnimatorAnimationLoopFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, int32_t);
    using GetSkeletonAnimatorAnimationLoopFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using SetSkeletonAnimatorAnimationPlayingFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, int32_t);
    using GetSkeletonAnimatorAnimationPlayingFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using SetSkeletonAnimatorAnimationWeightFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, float);
    using GetSkeletonAnimatorAnimationWeightFn = float(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using SetSkeletonAnimatorBlendWeightsFn = void(VKE_INTEROP_CDECL *)(uint32_t, const float *, uint32_t);
    using GetSkeletonAnimatorRootMotionDeltaPositionFn = void(VKE_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using GetSkeletonAnimatorRootMotionDeltaRotationFn = void(VKE_INTEROP_CDECL *)(uint32_t, Quaternion<float> *);
    using AddAnimationEventFn = uint64_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, float, const char *, uint32_t);
    using UpdateAnimationEventFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, uint64_t, float, const char *, uint32_t);
    using RemoveAnimationEventFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, uint64_t);
    using ClearAnimationEventsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using ReadAnimationEventsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, void *, ReceiveAnimationEventFn);
    using SetAnimationEventsEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, int32_t);
    using GetAnimationEventsEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using DrainAnimationNotificationsFn = void(VKE_INTEROP_CDECL *)(void *, ReceiveAnimationEventFn);

    uint32_t VKE_INTEROP_CDECL AddSkeletonAnimatorIK(uint32_t entity, const char *name, uint32_t length);
    int32_t VKE_INTEROP_CDECL RemoveSkeletonAnimatorIK(uint32_t entity, uint32_t id);
    int32_t VKE_INTEROP_CDECL ClearSkeletonAnimatorIK(uint32_t entity);
    uint32_t VKE_INTEROP_CDECL GetSkeletonAnimatorIKCount(uint32_t entity);
    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorIK(uint32_t entity, uint32_t id, NativeSkeletonIKState *state);
    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorTwoBoneIK(uint32_t entity, uint32_t id, const Vector3<float> *target, const Vector3<float> *pole, float weight, float soften, float twist);
    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorAimIK(uint32_t entity, uint32_t id, const Vector3<float> *target, const Vector3<float> *pole, float weight, float twist);
    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorJointModelPosition(uint32_t entity, uint32_t joint, Vector3<float> *position);
    uint32_t VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationCount(uint32_t entity);
    uint32_t VKE_INTEROP_CDECL GetSkeletonAnimatorJointCount(uint32_t entity);
    int32_t VKE_INTEROP_CDECL FindSkeletonAnimatorJoint(uint32_t entity, const char *name, uint32_t length);
    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorJointWeight(uint32_t entity, uint32_t index, uint32_t joint, float weight);
    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorSubtreeWeight(uint32_t entity, uint32_t index, uint32_t joint, float weight);
    int32_t VKE_INTEROP_CDECL SetSkeletonAnimatorJointWeights(uint32_t entity, uint32_t index, const float *weights, uint32_t count);
    int32_t VKE_INTEROP_CDECL ResetSkeletonAnimatorJointWeights(uint32_t entity, uint32_t index);
    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorJointWeight(uint32_t entity, uint32_t index, uint32_t joint, float *weight);
    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationSpeed(uint32_t entity, uint32_t index, float speed);
    float VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationSpeed(uint32_t entity, uint32_t index);
    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationTimeRatio(uint32_t entity, uint32_t index, float ratio);
    float VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationTimeRatio(uint32_t entity, uint32_t index);
    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationLoop(uint32_t entity, uint32_t index, int32_t loop);
    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationLoop(uint32_t entity, uint32_t index);
    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationPlaying(uint32_t entity, uint32_t index, int32_t playing);
    int32_t VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationPlaying(uint32_t entity, uint32_t index);
    void VKE_INTEROP_CDECL SetSkeletonAnimatorAnimationWeight(uint32_t entity, uint32_t index, float weight);
    float VKE_INTEROP_CDECL GetSkeletonAnimatorAnimationWeight(uint32_t entity, uint32_t index);
    void VKE_INTEROP_CDECL SetSkeletonAnimatorBlendWeights(uint32_t entity, const float *weights, uint32_t count);
    void VKE_INTEROP_CDECL GetSkeletonAnimatorRootMotionDeltaPosition(uint32_t entity, Vector3<float> *position);
    void VKE_INTEROP_CDECL GetSkeletonAnimatorRootMotionDeltaRotation(uint32_t entity, Quaternion<float> *rotation);
    uint64_t VKE_INTEROP_CDECL AddAnimationEvent(uint32_t entity, uint32_t index, float ratio, const char *name, uint32_t length);
    int32_t VKE_INTEROP_CDECL UpdateAnimationEvent(uint32_t entity, uint32_t index, uint64_t id, float ratio, const char *name, uint32_t length);
    int32_t VKE_INTEROP_CDECL RemoveAnimationEvent(uint32_t entity, uint32_t index, uint64_t id);
    int32_t VKE_INTEROP_CDECL ClearAnimationEvents(uint32_t entity, uint32_t index);
    int32_t VKE_INTEROP_CDECL ReadAnimationEvents(uint32_t entity, uint32_t index, void *context, ReceiveAnimationEventFn receive);
    int32_t VKE_INTEROP_CDECL SetAnimationEventsEnabled(uint32_t entity, uint32_t index, int32_t enabled);
    int32_t VKE_INTEROP_CDECL GetAnimationEventsEnabled(uint32_t entity, uint32_t index);
    void VKE_INTEROP_CDECL DrainAnimationNotifications(void *context, ReceiveAnimationEventFn receive);
}

#endif
