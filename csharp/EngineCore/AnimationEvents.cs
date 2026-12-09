using System.Runtime.InteropServices;

namespace vkEngine.EngineCore
{
    [StructLayout(LayoutKind.Sequential)]
    public struct NativeAnimationEvent
    {
        public ulong Animation, EventID;
        public uint Entity, AnimationIndex;
        public float TimeRatio, Weight;
        public int Direction, Completed;
    }

    public readonly record struct AnimationEventMarker(ulong ID, float TimeRatio, string Name);

    public readonly record struct AnimationEvent(uint AnimationIndex, ulong AnimationAsset,
        ulong EventID, float TimeRatio, string Name, float Weight, int Direction);
}
