using System;
using System.Text;

namespace vkEngine.EngineCore
{
    public unsafe sealed class SkeletonAnimator
    {
        private readonly UInt32 entity;

        private static delegate* unmanaged[Cdecl]<UInt32, UInt32> getAnimationCount;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, float, void> setAnimationSpeed;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, float> getAnimationSpeed;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, float, void> setAnimationTimeRatio;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, float> getAnimationTimeRatio;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32, void> setAnimationLoop;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32> getAnimationLoop;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32, void> setAnimationPlaying;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32> getAnimationPlaying;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, float, void> setAnimationWeight;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, float> getAnimationWeight;
        private static delegate* unmanaged[Cdecl]<UInt32, float*, UInt32, void> setBlendWeights;
        private static delegate* unmanaged[Cdecl]<UInt32, NVec3*, void> getRootMotionDeltaPosition;
        private static delegate* unmanaged[Cdecl]<UInt32, NQuat*, void> getRootMotionDeltaRotation;

        public SkeletonAnimator(UInt32 entity)
        {
            this.entity = entity;
        }

        public UInt32 Entity => entity;

        public UInt32 AnimationCount => getAnimationCount(entity);

        public UInt32 JointCount => NativeFunctionRegistry.Functions.GetSkeletonAnimatorJointCount(entity);

        public int FindJoint(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            byte[] bytes = Encoding.UTF8.GetBytes(name);
            int result;
            fixed (byte* buffer = bytes)
                result = NativeFunctionRegistry.Functions.FindSkeletonAnimatorJoint(entity, buffer, (uint)bytes.Length);
            if (result == -2) throw new ArgumentException("Joint name is ambiguous.", nameof(name));
            if (result == -3) throw new InvalidOperationException("SkeletonAnimator is unavailable.");
            return result;
        }

        public void SetJointWeight(UInt32 animationIndex, UInt32 jointIndex, float weight)
        {
            if (NativeFunctionRegistry.Functions.SetSkeletonAnimatorJointWeight(entity, animationIndex, jointIndex, weight) == 0)
                throw new ArgumentException("Invalid animator, animation index, joint index or weight.");
        }

        public void SetSubtreeWeight(UInt32 animationIndex, UInt32 rootJointIndex, float weight)
        {
            if (NativeFunctionRegistry.Functions.SetSkeletonAnimatorSubtreeWeight(entity, animationIndex, rootJointIndex, weight) == 0)
                throw new ArgumentException("Invalid animator, animation index, root joint index or weight.");
        }

        public void SetJointWeights(UInt32 animationIndex, ReadOnlySpan<float> weights)
        {
            fixed (float* buffer = weights)
                if (NativeFunctionRegistry.Functions.SetSkeletonAnimatorJointWeights(entity, animationIndex, buffer, (uint)weights.Length) == 0)
                    throw new ArgumentException("Invalid animator, animation index or joint weights.");
        }

        public void ResetJointWeights(UInt32 animationIndex)
        {
            if (NativeFunctionRegistry.Functions.ResetSkeletonAnimatorJointWeights(entity, animationIndex) == 0)
                throw new ArgumentException("Invalid animator or animation index.");
        }

        public float GetJointWeight(UInt32 animationIndex, UInt32 jointIndex)
        {
            float weight;
            if (NativeFunctionRegistry.Functions.GetSkeletonAnimatorJointWeight(entity, animationIndex, jointIndex, &weight) == 0)
                throw new ArgumentException("Invalid animator, animation index or joint index.");
            return weight;
        }

        /// <summary>
        /// Entity-local displacement from the latest animation fixed step, available in FixedUpdate.
        /// Reading does not consume or apply it; the next animation fixed step replaces it.
        /// </summary>
        public NVec3 RootMotionDeltaPosition
        {
            get
            {
                NVec3 value = default;
                getRootMotionDeltaPosition(entity, &value);
                return value;
            }
        }

        /// <summary>
        /// Entity-local rotation increment from the latest animation fixed step, available in FixedUpdate.
        /// Reading does not consume or apply it; the next animation fixed step replaces it.
        /// </summary>
        public NQuat RootMotionDeltaRotation
        {
            get
            {
                NQuat value = default;
                getRootMotionDeltaRotation(entity, &value);
                return value;
            }
        }

        internal static void RegisterNativeFunctions(NativeFunctions* functions)
        {
            getAnimationCount = functions->GetSkeletonAnimatorAnimationCount;
            setAnimationSpeed = functions->SetSkeletonAnimatorAnimationSpeed;
            getAnimationSpeed = functions->GetSkeletonAnimatorAnimationSpeed;
            setAnimationTimeRatio = functions->SetSkeletonAnimatorAnimationTimeRatio;
            getAnimationTimeRatio = functions->GetSkeletonAnimatorAnimationTimeRatio;
            setAnimationLoop = functions->SetSkeletonAnimatorAnimationLoop;
            getAnimationLoop = functions->GetSkeletonAnimatorAnimationLoop;
            setAnimationPlaying = functions->SetSkeletonAnimatorAnimationPlaying;
            getAnimationPlaying = functions->GetSkeletonAnimatorAnimationPlaying;
            setAnimationWeight = functions->SetSkeletonAnimatorAnimationWeight;
            getAnimationWeight = functions->GetSkeletonAnimatorAnimationWeight;
            setBlendWeights = functions->SetSkeletonAnimatorBlendWeights;
            getRootMotionDeltaPosition = functions->GetSkeletonAnimatorRootMotionDeltaPosition;
            getRootMotionDeltaRotation = functions->GetSkeletonAnimatorRootMotionDeltaRotation;
        }

        public void SetAnimationSpeed(UInt32 index, float speed)
        {
            ValidateIndex(index);
            setAnimationSpeed(entity, index, speed);
        }

        public float GetAnimationSpeed(UInt32 index)
        {
            ValidateIndex(index);
            return getAnimationSpeed(entity, index);
        }

        public void SetAnimationTimeRatio(UInt32 index, float ratio)
        {
            ValidateIndex(index);
            setAnimationTimeRatio(entity, index, ratio);
        }

        public float GetAnimationTimeRatio(UInt32 index)
        {
            ValidateIndex(index);
            return getAnimationTimeRatio(entity, index);
        }

        public void SetAnimationLoop(UInt32 index, bool loop)
        {
            ValidateIndex(index);
            setAnimationLoop(entity, index, loop ? 1 : 0);
        }

        public bool GetAnimationLoop(UInt32 index)
        {
            ValidateIndex(index);
            return getAnimationLoop(entity, index) != 0;
        }

        public void SetAnimationPlaying(UInt32 index, bool playing)
        {
            ValidateIndex(index);
            setAnimationPlaying(entity, index, playing ? 1 : 0);
        }

        public bool GetAnimationPlaying(UInt32 index)
        {
            ValidateIndex(index);
            return getAnimationPlaying(entity, index) != 0;
        }

        public void SetAnimationWeight(UInt32 index, float weight)
        {
            ValidateIndex(index);
            setAnimationWeight(entity, index, weight);
        }

        public float GetAnimationWeight(UInt32 index)
        {
            ValidateIndex(index);
            return getAnimationWeight(entity, index);
        }

        public void SetBlendWeights(ReadOnlySpan<float> weights)
        {
            if (weights.Length > AnimationCount)
                throw new ArgumentOutOfRangeException(nameof(weights), "Blend weight count cannot exceed AnimationCount.");

            fixed (float* weightPtr = weights)
            {
                setBlendWeights(entity, weightPtr, (UInt32)weights.Length);
            }
        }

        private void ValidateIndex(UInt32 index)
        {
            if (index >= AnimationCount)
                throw new ArgumentOutOfRangeException(nameof(index));
        }
    }
}
