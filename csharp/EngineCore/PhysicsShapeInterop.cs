namespace vkEngine.EngineCore
{
    internal static unsafe class PhysicsShapeInterop
    {
        // Typing the handle parameter as SafeHandle enables CLR marshalling at the call site.
        internal static float GetSphereRadius(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, float>)NativeFunctionRegistry.Functions.GetSphereRadius;
            return call(shape);
        }

        internal static NVec3 GetBoxHalfExtent(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, void>)NativeFunctionRegistry.Functions.GetBoxHalfExtent;
            NVec3 value;
            call(shape, &value);
            return value;
        }

        internal static float GetCapsuleHalfHeight(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, float>)NativeFunctionRegistry.Functions.GetCapsuleHalfHeight;
            return call(shape);
        }

        internal static float GetCapsuleRadius(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, float>)NativeFunctionRegistry.Functions.GetCapsuleRadius;
            return call(shape);
        }

        internal static float GetCylinderHalfHeight(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, float>)NativeFunctionRegistry.Functions.GetCylinderHalfHeight;
            return call(shape);
        }

        internal static float GetCylinderRadius(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, float>)NativeFunctionRegistry.Functions.GetCylinderRadius;
            return call(shape);
        }

        internal static NVec3 GetTriangleVertex1(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, void>)NativeFunctionRegistry.Functions.GetTriangleVertex1;
            NVec3 value;
            call(shape, &value);
            return value;
        }

        internal static NVec3 GetTriangleVertex2(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, void>)NativeFunctionRegistry.Functions.GetTriangleVertex2;
            NVec3 value;
            call(shape, &value);
            return value;
        }

        internal static NVec3 GetTriangleVertex3(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, void>)NativeFunctionRegistry.Functions.GetTriangleVertex3;
            NVec3 value;
            call(shape, &value);
            return value;
        }

        internal static NVec3 GetPlaneNormal(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, void>)NativeFunctionRegistry.Functions.GetPlaneNormal;
            NVec3 value;
            call(shape, &value);
            return value;
        }

        internal static float GetPlaneConstant(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, float>)NativeFunctionRegistry.Functions.GetPlaneConstant;
            return call(shape);
        }

        internal static uint GetCompoundChildCount(NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, uint>)NativeFunctionRegistry.Functions.GetCompoundChildCount;
            return call(shape);
        }

        internal static CompoundShapeChild GetCompoundChild(NativeReferenceHandle shape, uint index)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, uint, NVec3*, NQuat*, PhysicsShapeType*, nint>)NativeFunctionRegistry.Functions.GetCompoundChild;
            NVec3 position;
            NQuat rotation;
            PhysicsShapeType type;
            var reference = new NativeReferenceHandle(call(shape, index, &position, &rotation, &type));
            return new CompoundShapeChild(PhysicsShape.Wrap(reference, type), position, rotation);
        }

        internal static int SetRigidBodyShape(uint entity, uint bodyID, NativeReferenceHandle shape)
        {
            var call = (delegate* unmanaged[Cdecl]<uint, uint, NativeReferenceHandle, int>)NativeFunctionRegistry.Functions.SetRigidBodyShape;
            return call(entity, bodyID, shape);
        }

        internal static uint CollideShape(NativeReferenceHandle shape, NVec3* position, NQuat* rotation, NVec3* scale,
            uint broadPhaseLayerMask, uint objectLayerMask, uint ignoreEntity, int includeSensors, CollideShapeHit* hits, uint maxHits)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, NQuat*, NVec3*, uint, uint, uint, int, CollideShapeHit*, uint, uint>)NativeFunctionRegistry.Functions.PhysicsCollideShape;
            return call(shape, position, rotation, scale, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors, hits, maxHits);
        }

        internal static uint CastShape(NativeReferenceHandle shape, NVec3* position, NQuat* rotation, NVec3* scale, NVec3* direction, float maxDistance,
            uint broadPhaseLayerMask, uint objectLayerMask, uint ignoreEntity, int includeSensors, ShapeCastHit* hits, uint maxHits)
        {
            var call = (delegate* unmanaged[Cdecl]<NativeReferenceHandle, NVec3*, NQuat*, NVec3*, NVec3*, float, uint, uint, uint, int, ShapeCastHit*, uint, uint>)NativeFunctionRegistry.Functions.PhysicsCastShape;
            return call(shape, position, rotation, scale, direction, maxDistance, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors, hits, maxHits);
        }
    }
}
