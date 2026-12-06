namespace vkEngine.EngineCore
{
    public enum NavPathStatus { Failed, Complete, Partial }
    [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
    public readonly struct NavLinkTraversal
    {
        public readonly uint LinkId;
        public readonly uint EntryPointIndex;
        public readonly uint ExitPointIndex;
    }
    public sealed unsafe class NavPath
    {
        internal NativeReferenceHandle Reference { get; }
        public NavPathStatus Status { get; }
        public int PointCount { get; }
        public int TraversalCount { get; }

        internal NavPath(nint reference)
        {
            Reference = new NativeReferenceHandle(reference);
            Status = (NavPathStatus)NavigationInterop.GetPathStatus(Reference);
            PointCount = NavigationInterop.GetPathPointCount(Reference);
            TraversalCount = NavigationInterop.GetPathTraversalCount(Reference);
        }

        public NVec3 GetPoint(int index) => GetPoint((uint)index);
        public NVec3 GetPoint(uint index)
        {
            if (index >= (uint)PointCount)
                throw new ArgumentOutOfRangeException(nameof(index));
            NVec3 point;
            NavigationInterop.GetPathPoint(Reference, index, &point);
            return point;
        }

        public NavLinkTraversal GetTraversal(int index) => GetTraversal((uint)index);
        public NavLinkTraversal GetTraversal(uint index)
        {
            if (index >= (uint)TraversalCount)
                throw new ArgumentOutOfRangeException(nameof(index));
            NavLinkTraversal traversal;
            NavigationInterop.GetPathTraversal(Reference, index, &traversal);
            return traversal;
        }
    }
    public readonly record struct NavRaycastHit(bool Blocked, NVec3 Position, NVec3 Normal);

    public sealed unsafe class NavQueryFilter
    {
        public const int AreaCount = 64;
        internal NativeReferenceHandle Reference { get; }

        public NavQueryFilter()
        {
            Reference = new NativeReferenceHandle(NativeFunctionRegistry.Functions.CreateNavQueryFilter());
        }

        public ushort IncludeFlags
        {
            get => NavigationInterop.GetIncludeFlags(Reference);
            set => NavigationInterop.SetIncludeFlags(Reference, value);
        }

        public ushort ExcludeFlags
        {
            get => NavigationInterop.GetExcludeFlags(Reference);
            set => NavigationInterop.SetExcludeFlags(Reference, value);
        }

        public void SetAreaCost(int area, float cost)
        {
            if ((uint)area >= AreaCount)
                throw new ArgumentOutOfRangeException(nameof(area));
            if (!float.IsFinite(cost) || cost < 1.0f)
                throw new ArgumentOutOfRangeException(nameof(cost), "Area cost must be finite and at least one.");
            NavigationInterop.SetAreaCost(Reference, area, cost);
        }

        public float GetAreaCost(int area)
        {
            if ((uint)area >= AreaCount)
                throw new ArgumentOutOfRangeException(nameof(area));
            return NavigationInterop.GetAreaCost(Reference, area);
        }
    }

    public static unsafe class Navigation
    {
        public static ulong AddBoxObstacle(uint navMeshId, NVec3 center, NVec3 halfExtents)
            => NativeFunctionRegistry.Functions.NavAddObstacle(navMeshId, 0, &center, &halfExtents, 0);

        public static ulong AddOrientedBoxObstacle(uint navMeshId, NVec3 center, NVec3 halfExtents, float yRadians)
            => NativeFunctionRegistry.Functions.NavAddObstacle(navMeshId, 2, &center, &halfExtents, yRadians);

        public static ulong AddCylinderObstacle(uint navMeshId, NVec3 center, float radius, float height)
        {
            NVec3 halfExtents = new(radius, height * 0.5f, radius);
            return NativeFunctionRegistry.Functions.NavAddObstacle(navMeshId, 1, &center, &halfExtents, 0);
        }

        public static bool RemoveObstacle(uint navMeshId, ulong handle)
            => NativeFunctionRegistry.Functions.NavRemoveObstacle(navMeshId, handle) != 0;

        public static bool SetLinkEnabled(uint navMeshId, uint linkId, bool enabled)
            => NativeFunctionRegistry.Functions.NavSetLinkEnabled(navMeshId, linkId, enabled ? 1 : 0) != 0;

        public static NavPath FindPath(uint navMeshId, NVec3 start, NVec3 end, NVec3 extent, NavQueryFilter? filter = null)
            => new(NavigationInterop.FindPath(navMeshId, &start, &end, &extent, filter?.Reference));

        public static bool SamplePosition(uint navMeshId, NVec3 position, NVec3 extent, out NVec3 point, NavQueryFilter? filter = null)
        {
            NVec3 result = default;
            bool success = NavigationInterop.SamplePosition(navMeshId, &position, &extent, &result, filter?.Reference) != 0;
            point = result;
            return success;
        }

        public static bool Raycast(uint navMeshId, NVec3 start, NVec3 end, NVec3 extent, out NavRaycastHit hit, NavQueryFilter? filter = null)
        {
            NVec3 point = default, normal = default;
            int blocked = 0;
            bool success = NavigationInterop.Raycast(navMeshId, &start, &end, &extent, &point, &normal, &blocked, filter?.Reference) != 0;
            hit = new(blocked != 0, point, normal);
            return success;
        }
    }
    public unsafe sealed class NavMeshObstacle
    {
        public uint Entity { get; }
        public NavMeshObstacle(uint entity) { Entity = entity; }
        public bool Enabled
        {
            get
            {
                int result = NativeFunctionRegistry.Functions.NavGetObstacleEnabled(Entity);
                if (result < 0) throw new InvalidOperationException("NavMeshObstacle is unavailable.");
                return result != 0;
            }
            set
            {
                if (NativeFunctionRegistry.Functions.NavSetObstacleEnabled(Entity, value ? 1 : 0) == 0)
                    throw new InvalidOperationException("NavMeshObstacle is unavailable.");
            }
        }
    }

    public enum NavAgentMoveState { Idle, Planning, Following, Arrived, Unreachable }

    public unsafe sealed class NavMeshAgent
    {
        public uint Entity { get; }
        public NavMeshAgent(uint entity) { Entity = entity; }

        public bool SetDestination(NVec3 destination, NVec3 extent, NavQueryFilter? filter = null)
            => NavigationInterop.AgentSetDestination(Entity, &destination, &extent, filter?.Reference) != 0;

        public void Stop() => requireSuccess(NativeFunctionRegistry.Functions.NavAgentStop(Entity));

        public NavAgentMoveState MoveState
        {
            get
            {
                int state = NativeFunctionRegistry.Functions.NavAgentGetMoveState(Entity);
                if (state < 0) throw new InvalidOperationException("NavMeshAgent is unavailable.");
                return (NavAgentMoveState)state;
            }
        }

        public bool TryGetNextPathPosition(out NVec3 position) => tryGetPosition(1, out position);
        public bool TryGetSuggestedPosition(out NVec3 position) => tryGetPosition(0, out position);

        private bool tryGetPosition(int pathCorner, out NVec3 position)
        {
            NVec3 result = default;
            bool success = NativeFunctionRegistry.Functions.NavAgentGetPosition(Entity, pathCorner, &result) != 0;
            position = result;
            return success;
        }

        private static void requireSuccess(int result)
        {
            if (result == 0) throw new InvalidOperationException("NavMeshAgent is unavailable.");
        }

        public float MaxSpeed
        {
            get
            {
                float result;
                requireSuccess(NativeFunctionRegistry.Functions.NavAgentGetMaxSpeed(Entity, &result));
                return result;
            }
            set => requireSuccess(NativeFunctionRegistry.Functions.NavAgentSetMaxSpeed(Entity, ArgumentValidation.FiniteNonNegative(value)));
        }

        public float MaxAcceleration
        {
            get
            {
                float result;
                requireSuccess(NativeFunctionRegistry.Functions.NavAgentGetMaxAcceleration(Entity, &result));
                return result;
            }
            set => requireSuccess(NativeFunctionRegistry.Functions.NavAgentSetMaxAcceleration(Entity, ArgumentValidation.FiniteNonNegative(value)));
        }

        public float StoppingDistance
        {
            get
            {
                float result;
                requireSuccess(NativeFunctionRegistry.Functions.NavAgentGetStoppingDistance(Entity, &result));
                return result;
            }
            set => requireSuccess(NativeFunctionRegistry.Functions.NavAgentSetStoppingDistance(Entity, ArgumentValidation.FiniteNonNegative(value)));
        }

        public bool AvoidanceEnabled
        {
            get
            {
                int result;
                requireSuccess(NativeFunctionRegistry.Functions.NavAgentGetAvoidanceEnabled(Entity, &result));
                return result != 0;
            }
            set => requireSuccess(NativeFunctionRegistry.Functions.NavAgentSetAvoidanceEnabled(Entity, value ? 1 : 0));
        }
    }
}
