using System.Runtime.InteropServices;

namespace vkEngine.EngineCore
{
    public enum PhysicsShapeType
    {
        Sphere,
        Box,
        Capsule,
        Cylinder,
        Triangle,
        Plane,
        Compound,
        Mesh,
        Convex
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeSphereShape
    {
        public float Radius;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeBoxShape
    {
        public NVec3 HalfExtent;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeCapsuleShape
    {
        public float HalfHeight;
        public float Radius;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeCylinderShape
    {
        public float HalfHeight;
        public float Radius;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeTriangleShape
    {
        public NVec3 V1;
        public NVec3 V2;
        public NVec3 V3;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativePlaneShape
    {
        public NVec3 Normal;
        public float Constant;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeCompoundChild
    {
        public nint Shape;
        public NVec3 Position;
        public NQuat Rotation;
    }

    public readonly record struct CompoundShapeChild(PhysicsShape Shape, NVec3 Position, NQuat Rotation);

    public class PhysicsShape
    {
        internal NativeReferenceHandle Reference { get; }

        private protected PhysicsShape(NativeReferenceHandle reference)
        {
            Reference = reference;
        }

        internal static unsafe PhysicsShape GetBodyShape(uint bodyID)
        {
            PhysicsShapeType type;
            var reference = new NativeReferenceHandle(NativeFunctionRegistry.Functions.GetBodyShape(bodyID, &type));
            return Wrap(reference, type);
        }

        internal static PhysicsShape Wrap(NativeReferenceHandle reference, PhysicsShapeType type)
        {
            return type switch
            {
                PhysicsShapeType.Sphere => new SphereShape(reference),
                PhysicsShapeType.Box => new BoxShape(reference),
                PhysicsShapeType.Capsule => new CapsuleShape(reference),
                PhysicsShapeType.Cylinder => new CylinderShape(reference),
                PhysicsShapeType.Triangle => new TriangleShape(reference),
                PhysicsShapeType.Plane => new PlaneShape(reference),
                PhysicsShapeType.Compound => new CompoundShape(reference),
                PhysicsShapeType.Mesh => new MeshShape(reference),
                PhysicsShapeType.Convex => new ConvexShape(reference),
                _ => new PhysicsShape(reference)
            };
        }

        private protected static unsafe NativeReferenceHandle Create<T>(PhysicsShapeType type, T parameters)
            where T : unmanaged
        {
            var reference = NativeFunctionRegistry.Functions.CreatePhysicsShape((int)type, &parameters);
            return new NativeReferenceHandle(reference);
        }
    }

    public sealed class MeshShape : PhysicsShape
    {
        internal MeshShape(NativeReferenceHandle reference) : base(reference) { }
    }

    public sealed class ConvexShape : PhysicsShape
    {
        internal ConvexShape(NativeReferenceHandle reference) : base(reference) { }
    }

    public sealed class SphereShape : PhysicsShape
    {
        public float Radius => PhysicsShapeInterop.GetSphereRadius(Reference);

        internal SphereShape(NativeReferenceHandle reference) : base(reference) { }

        public SphereShape(float radius)
            : base(Create(PhysicsShapeType.Sphere, new NativeSphereShape { Radius = radius })) { }
    }

    public sealed class BoxShape : PhysicsShape
    {
        public NVec3 HalfExtent => PhysicsShapeInterop.GetBoxHalfExtent(Reference);

        internal BoxShape(NativeReferenceHandle reference) : base(reference) { }

        public BoxShape(NVec3 halfExtent)
            : base(Create(PhysicsShapeType.Box, new NativeBoxShape { HalfExtent = halfExtent })) { }
    }

    public sealed class CapsuleShape : PhysicsShape
    {
        public float HalfHeight => PhysicsShapeInterop.GetCapsuleHalfHeight(Reference);

        public float Radius => PhysicsShapeInterop.GetCapsuleRadius(Reference);

        internal CapsuleShape(NativeReferenceHandle reference) : base(reference) { }

        public CapsuleShape(float halfHeight, float radius)
            : base(Create(PhysicsShapeType.Capsule, new NativeCapsuleShape { HalfHeight = halfHeight, Radius = radius })) { }
    }

    public sealed class CylinderShape : PhysicsShape
    {
        public float HalfHeight => PhysicsShapeInterop.GetCylinderHalfHeight(Reference);

        public float Radius => PhysicsShapeInterop.GetCylinderRadius(Reference);

        internal CylinderShape(NativeReferenceHandle reference) : base(reference) { }

        public CylinderShape(float halfHeight, float radius)
            : base(Create(PhysicsShapeType.Cylinder, new NativeCylinderShape { HalfHeight = halfHeight, Radius = radius })) { }
    }

    public sealed class TriangleShape : PhysicsShape
    {
        public NVec3 V1 => PhysicsShapeInterop.GetTriangleVertex1(Reference);

        public NVec3 V2 => PhysicsShapeInterop.GetTriangleVertex2(Reference);

        public NVec3 V3 => PhysicsShapeInterop.GetTriangleVertex3(Reference);

        internal TriangleShape(NativeReferenceHandle reference) : base(reference) { }

        public TriangleShape(NVec3 v1, NVec3 v2, NVec3 v3)
            : base(Create(PhysicsShapeType.Triangle, new NativeTriangleShape { V1 = v1, V2 = v2, V3 = v3 })) { }
    }

    public sealed class PlaneShape : PhysicsShape
    {
        public NVec3 Normal => PhysicsShapeInterop.GetPlaneNormal(Reference);

        public float Constant => PhysicsShapeInterop.GetPlaneConstant(Reference);

        internal PlaneShape(NativeReferenceHandle reference) : base(reference) { }

        public PlaneShape(NVec3 normal, float constant)
            : base(Create(PhysicsShapeType.Plane, new NativePlaneShape { Normal = normal, Constant = constant })) { }
    }
    public sealed class CompoundShape : PhysicsShape
    {
        internal CompoundShape(NativeReferenceHandle reference) : base(reference) { }

        public CompoundShape(params CompoundShapeChild[] children) : base(CreateCompound(children)) { }

        private static unsafe NativeReferenceHandle CreateCompound(CompoundShapeChild[] children)
        {
            ArgumentNullException.ThrowIfNull(children);
            if (children.Length < 2) throw new ArgumentException("A compound requires at least two children.", nameof(children));
            var native = new NativeCompoundChild[children.Length];
            var held = new bool[children.Length];
            try
            {
                for (int i = 0; i < children.Length; ++i)
                {
                    ArgumentNullException.ThrowIfNull(children[i].Shape);
                    children[i].Shape.Reference.DangerousAddRef(ref held[i]);
                    native[i] = new NativeCompoundChild { Shape = children[i].Shape.Reference.DangerousGetHandle(), Position = children[i].Position, Rotation = children[i].Rotation };
                }
                fixed (NativeCompoundChild* ptr = native)
                    return new NativeReferenceHandle(NativeFunctionRegistry.Functions.CreateCompoundShape(ptr, (uint)native.Length));
            }
            finally
            {
                for (int i = 0; i < children.Length; ++i)
                    if (held[i]) children[i].Shape.Reference.DangerousRelease();
            }
        }

        public int Count => checked((int)PhysicsShapeInterop.GetCompoundChildCount(Reference));

        public CompoundShapeChild GetChild(int index)
        {
            if (index < 0 || index >= Count) throw new ArgumentOutOfRangeException(nameof(index));
            return PhysicsShapeInterop.GetCompoundChild(Reference, (uint)index);
        }
    }

}
