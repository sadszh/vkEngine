using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace vkEngine.EngineCore
{
    public enum SkeletonIKType
    {
        TwoBone,
        Aim
    }

    /// <summary>A snapshot of a runtime IK constraint and its latest solver result.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public readonly struct SkeletonIKState
    {
        public readonly NVec3 Target;
        public readonly NVec3 PoleDirection;
        public readonly float Weight;
        public readonly float Soften;
        public readonly float Twist;
        public readonly SkeletonIKType Type;
        private readonly int reached;
        public bool Reached => reached != 0;
    }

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

        public uint IKCount => NativeFunctionRegistry.Functions.GetSkeletonAnimatorIKCount(entity);

        public uint AddIK(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            byte[] bytes = Encoding.UTF8.GetBytes(name);
            uint id;
            fixed (byte* buffer = bytes)
                id = NativeFunctionRegistry.Functions.AddSkeletonAnimatorIK(entity, buffer, (uint)bytes.Length);
            if (id == 0)
                throw new ArgumentException("Invalid animator, unknown IK definition or duplicate constraint.", nameof(name));
            return id;
        }

        public void RemoveIK(uint id)
        {
            if (NativeFunctionRegistry.Functions.RemoveSkeletonAnimatorIK(entity, id) == 0)
                throw new ArgumentException("Invalid animator or IK ID.", nameof(id));
        }

        public void ClearIK()
        {
            if (NativeFunctionRegistry.Functions.ClearSkeletonAnimatorIK(entity) == 0)
                throw new InvalidOperationException("SkeletonAnimator is unavailable.");
        }

        public SkeletonIKState GetIK(uint id)
        {
            SkeletonIKState state;
            if (NativeFunctionRegistry.Functions.GetSkeletonAnimatorIK(entity, id, &state) == 0)
                throw new ArgumentException("Invalid animator or IK ID.", nameof(id));
            return state;
        }

        public void SetTwoBoneIK(uint id, NVec3 targetModel, NVec3 poleDirectionModel,
                                 float weight, float soften = 1f, float twist = 0f)
        {
            if (NativeFunctionRegistry.Functions.SetSkeletonAnimatorTwoBoneIK(entity, id, &targetModel,
                &poleDirectionModel, weight, soften, twist) == 0)
                throw new ArgumentException("Invalid animator, Two Bone IK ID, constraint type or parameters.");
        }

        public void SetAimIK(uint id, NVec3 targetModel, NVec3 poleDirectionModel,
                             float weight, float twist = 0f)
        {
            if (NativeFunctionRegistry.Functions.SetSkeletonAnimatorAimIK(entity, id, &targetModel,
                &poleDirectionModel, weight, twist) == 0)
                throw new ArgumentException("Invalid animator, Aim IK ID, constraint type or parameters.");
        }

        public NVec3 GetJointModelPosition(uint joint)
        {
            NVec3 position;
            if (NativeFunctionRegistry.Functions.GetSkeletonAnimatorJointModelPosition(entity, joint, &position) == 0)
                throw new ArgumentException("Invalid animator or joint index.");
            return position;
        }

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

        private sealed class EventCallbacks
        {
            public Action<AnimationEvent>? Event, Completed;
        }
        private static readonly Dictionary<uint, EventCallbacks> registeredCallbacks = new();

        public event Action<AnimationEvent> AnimationEvent
        {
            add => GetEventCallbacks().Event += value;
            remove { if (registeredCallbacks.TryGetValue(entity, out var callbacks)) callbacks.Event -= value; }
        }
        public event Action<AnimationEvent> AnimationCompleted
        {
            add => GetEventCallbacks().Completed += value;
            remove { if (registeredCallbacks.TryGetValue(entity, out var callbacks)) callbacks.Completed -= value; }
        }

        private EventCallbacks GetEventCallbacks()
        {
            if (!registeredCallbacks.TryGetValue(entity, out var callbacks))
                registeredCallbacks[entity] = callbacks = new EventCallbacks();
            return callbacks;
        }

        public ulong AddAnimationEvent(uint animationIndex, float timeRatio, string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            byte[] bytes = Encoding.UTF8.GetBytes(name);
            fixed (byte* buffer = bytes)
            {
                ulong id = NativeFunctionRegistry.Functions.AddAnimationEvent(entity, animationIndex, timeRatio, buffer, (uint)bytes.Length);
                if (id == 0) throw new ArgumentException("Invalid animator, animation index, event time or name.");
                return id;
            }
        }

        public void UpdateAnimationEvent(uint animationIndex, ulong eventID, float timeRatio, string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            byte[] bytes = Encoding.UTF8.GetBytes(name);
            fixed (byte* buffer = bytes)
                if (NativeFunctionRegistry.Functions.UpdateAnimationEvent(entity, animationIndex, eventID, timeRatio, buffer, (uint)bytes.Length) == 0)
                    throw new ArgumentException("Invalid animator, animation index, event ID, time or name.");
        }

        public bool RemoveAnimationEvent(uint animationIndex, ulong eventID) =>
            NativeFunctionRegistry.Functions.RemoveAnimationEvent(entity, animationIndex, eventID) != 0;

        public void ClearAnimationEvents(uint animationIndex)
        {
            if (NativeFunctionRegistry.Functions.ClearAnimationEvents(entity, animationIndex) == 0)
                throw new ArgumentException("Invalid animator or animation index.");
        }

        public void SetAnimationEventsEnabled(uint animationIndex, bool enabled)
        {
            if (NativeFunctionRegistry.Functions.SetAnimationEventsEnabled(entity, animationIndex, enabled ? 1 : 0) == 0)
                throw new ArgumentException("Invalid animator or animation index.");
        }

        public bool GetAnimationEventsEnabled(uint animationIndex)
        {
            int result = NativeFunctionRegistry.Functions.GetAnimationEventsEnabled(entity, animationIndex);
            if (result < 0) throw new ArgumentException("Invalid animator or animation index.");
            return result != 0;
        }

        private sealed class Snapshot
        {
            public readonly List<(NativeAnimationEvent Native, string Name)> Events = new();
            public Exception? Error;
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void ReceiveEvent(nint context, NativeAnimationEvent* value, byte* name, uint length)
        {
            var snapshot = (Snapshot)GCHandle.FromIntPtr(context).Target!;
            if (snapshot.Error != null) return;
            try { snapshot.Events.Add((*value, Encoding.UTF8.GetString(new ReadOnlySpan<byte>(name, checked((int)length))))); }
            catch (Exception error) { snapshot.Error = error; }
        }

        public AnimationEventMarker[] GetAnimationEvents(uint animationIndex)
        {
            var snapshot = new Snapshot();
            var handle = GCHandle.Alloc(snapshot);
            try
            {
                if (NativeFunctionRegistry.Functions.ReadAnimationEvents(entity, animationIndex, GCHandle.ToIntPtr(handle), &ReceiveEvent) == 0)
                    throw new ArgumentException("Invalid animator or animation index.");
                if (snapshot.Error != null) throw snapshot.Error;
                return snapshot.Events.ConvertAll(e => new AnimationEventMarker(e.Native.EventID, e.Native.TimeRatio, e.Name)).ToArray();
            }
            finally { handle.Free(); }
        }

        internal static void DispatchNotifications()
        {
            var snapshot = new Snapshot();
            var handle = GCHandle.Alloc(snapshot);
            try { NativeFunctionRegistry.Functions.DrainAnimationNotifications(GCHandle.ToIntPtr(handle), &ReceiveEvent); }
            finally { handle.Free(); }
            if (snapshot.Error != null)
            {
                Console.Error.WriteLine($"Animation notification snapshot failed: {snapshot.Error}");
                return;
            }
            foreach (var (native, name) in snapshot.Events)
            {
                if (!registeredCallbacks.TryGetValue(native.Entity, out var callbacks))
                    continue;
                var value = new AnimationEvent(native.AnimationIndex, native.Animation, native.EventID,
                    native.TimeRatio, name, native.Weight, native.Direction);
                foreach (var callback in Delegate.EnumerateInvocationList(native.Completed != 0 ? callbacks.Completed : callbacks.Event))
                {
                    try { callback(value); }
                    catch (Exception error) { Console.Error.WriteLine($"Entity {native.Entity} animation callback failed: {error}"); }
                }
            }
        }

        internal static void UnregisterEntity(uint entity) => registeredCallbacks.Remove(entity);
        internal static void ClearRegistered() => registeredCallbacks.Clear();

        private void ValidateIndex(UInt32 index)
        {
            if (index >= AnimationCount)
                throw new ArgumentOutOfRangeException(nameof(index));
        }
    }
}
