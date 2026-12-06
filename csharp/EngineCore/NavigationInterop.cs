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

        internal static int GetPathStatus(NativeReferenceHandle reference)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.GetNavPathStatus;
            return call(reference);
        }

        internal static int GetPathPointCount(NativeReferenceHandle reference)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.GetNavPathPointCount;
            return call(reference);
        }

        internal static void GetPathPoint(NativeReferenceHandle reference, uint index, NVec3* point)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, uint, NVec3*, void>)NativeFunctionRegistry.Functions.GetNavPathPoint;
            call(reference, index, point);
        }

        internal static int GetPathTraversalCount(NativeReferenceHandle reference)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.GetNavPathTraversalCount;
            return call(reference);
        }

        internal static void GetPathTraversal(NativeReferenceHandle reference, uint index, NavLinkTraversal* traversal)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, uint, NavLinkTraversal*, void>)NativeFunctionRegistry.Functions.GetNavPathTraversal;
            call(reference, index, traversal);
        }

        internal static nint FindPath(uint id, NVec3* start, NVec3* end, NVec3* extent, NativeReferenceHandle? reference)
        {
            if (reference is null)
                return NativeFunctionRegistry.Functions.NavFindPath(id, start, end, extent, 0);
            var call = (delegate* unmanaged[Cdecl]<uint, NVec3*, NVec3*, NVec3*, NativeReferenceHandle, nint>)NativeFunctionRegistry.Functions.NavFindPath;
            return call(id, start, end, extent, reference);
        }

        internal static int AgentSetDestination(uint entity, NVec3* end, NVec3* extent, NativeReferenceHandle? reference)
        {
            if (reference is null)
                return NativeFunctionRegistry.Functions.NavAgentSetDestination(entity, end, extent, 0);
            var call = (delegate* unmanaged[Cdecl]<uint, NVec3*, NVec3*, NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.NavAgentSetDestination;
            return call(entity, end, extent, reference);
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
