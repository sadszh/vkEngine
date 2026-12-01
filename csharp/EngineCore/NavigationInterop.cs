namespace vkEngine.EngineCore
{
    internal static unsafe class NavigationInterop
    {
        internal static float GetAreaCost(NativeReferenceHandle reference, int area)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, int, float>)NativeFunctionRegistry.Functions.GetNavAreaCost;
            return call(reference, area);
        }

        internal static void SetAreaCost(NativeReferenceHandle reference, int area, float cost)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, int, float, void>)NativeFunctionRegistry.Functions.SetNavAreaCost;
            call(reference, area, cost);
        }

        internal static ushort GetIncludeFlags(NativeReferenceHandle reference)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, ushort>)NativeFunctionRegistry.Functions.GetNavIncludeFlags;
            return call(reference);
        }

        internal static void SetIncludeFlags(NativeReferenceHandle reference, ushort flags)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, ushort, void>)NativeFunctionRegistry.Functions.SetNavIncludeFlags;
            call(reference, flags);
        }

        internal static ushort GetExcludeFlags(NativeReferenceHandle reference)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, ushort>)NativeFunctionRegistry.Functions.GetNavExcludeFlags;
            return call(reference);
        }

        internal static void SetExcludeFlags(NativeReferenceHandle reference, ushort flags)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, ushort, void>)NativeFunctionRegistry.Functions.SetNavExcludeFlags;
            call(reference, flags);
        }

        internal static int FindPath(uint id, NVec3* start, NVec3* end, NVec3* extent, NVec3* points, int capacity, int* count, NativeReferenceHandle? reference)
        {
            if (reference is null)
                return NativeFunctionRegistry.Functions.NavFindPath(id, start, end, extent, points, capacity, count, 0);
            var call = (delegate* unmanaged[Cdecl]<uint, NVec3*, NVec3*, NVec3*, NVec3*, int, int*, NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.NavFindPath;
            return call(id, start, end, extent, points, capacity, count, reference);
        }

        internal static int AgentFindPath(uint entity, NVec3* end, NVec3* extent, NVec3* points, int capacity, int* count, NativeReferenceHandle? reference)
        {
            if (reference is null)
                return NativeFunctionRegistry.Functions.NavAgentFindPath(entity, end, extent, points, capacity, count, 0);
            var call = (delegate* unmanaged[Cdecl]<uint, NVec3*, NVec3*, NVec3*, int, int*, NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.NavAgentFindPath;
            return call(entity, end, extent, points, capacity, count, reference);
        }

        internal static int SamplePosition(uint id, NVec3* position, NVec3* extent, NVec3* point, NativeReferenceHandle? reference)
        {
            if (reference is null)
                return NativeFunctionRegistry.Functions.NavSamplePosition(id, position, extent, point, 0);
            var call = (delegate* unmanaged[Cdecl]<uint, NVec3*, NVec3*, NVec3*, NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.NavSamplePosition;
            return call(id, position, extent, point, reference);
        }

        internal static int Raycast(uint id, NVec3* start, NVec3* end, NVec3* extent, NVec3* point, NVec3* normal, int* blocked, NativeReferenceHandle? reference)
        {
            if (reference is null)
                return NativeFunctionRegistry.Functions.NavRaycast(id, start, end, extent, point, normal, blocked, 0);
            var call = (delegate* unmanaged[Cdecl]<uint, NVec3*, NVec3*, NVec3*, NVec3*, NVec3*, int*, NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.NavRaycast;
            return call(id, start, end, extent, point, normal, blocked, reference);
        }
    }
}
