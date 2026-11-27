using System.Runtime.InteropServices;

namespace vkEngine.EngineCore
{
    [StructLayout(LayoutKind.Sequential)]
    public unsafe struct PhysicsFunctions
    {
        public delegate* unmanaged<UInt32, UInt32, void> RebindRigidBody;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct RaycastHit
    {
        public UInt32 Entity;
        public UInt32 BodyID;
        public UInt32 SubShapeID;
        public NVec3 Point;
        public NVec3 Normal;
        public float Distance;
        public float Fraction;
        public Int32 IsSensor;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct CollidePointHit
    {
        public UInt32 Entity;
        public UInt32 BodyID;
        public UInt32 SubShapeID;
        public Int32 IsSensor;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct CollideShapeHit
    {
        public UInt32 Entity;
        public UInt32 BodyID;
        public UInt32 SubShapeID1;
        public UInt32 SubShapeID2;
        public NVec3 ContactPointOnShape;
        public NVec3 ContactPointOnBody;
        public NVec3 PenetrationAxis;
        public float PenetrationDepth;
        public Int32 IsSensor;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct ShapeCastHit
    {
        public UInt32 Entity;
        public UInt32 BodyID;
        public UInt32 SubShapeID1;
        public UInt32 SubShapeID2;
        public NVec3 ContactPointOnShape;
        public NVec3 ContactPointOnBody;
        public NVec3 PenetrationAxis;
        public float PenetrationDepth;
        public float Distance;
        public float Fraction;
        public Int32 IsBackFaceHit;
        public Int32 IsSensor;
    }

    public enum ContactEventType
    {
        Added = 0,
        Persisted = 1,
        Removed = 2
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct NativeContactEvent
    {
        public Int32 Type;
        public UInt32 Entity1;
        public UInt32 Entity2;
        public UInt32 BodyID1;
        public UInt32 BodyID2;
        public UInt32 SubShapeID1;
        public UInt32 SubShapeID2;
        public NVec3 Point1;
        public NVec3 Point2;
        public NVec3 Normal;
        public float PenetrationDepth;
        public Int32 IsSensor;
    }

    public struct ContactEvent
    {
        public ContactEventType Type;
        public UInt32 SelfEntity;
        public UInt32 OtherEntity;
        public UInt32 SelfBodyID;
        public UInt32 OtherBodyID;
        public UInt32 SelfSubShapeID;
        public UInt32 OtherSubShapeID;
        public NVec3 SelfPoint;
        public NVec3 OtherPoint;
        public NVec3 Normal;
        public float PenetrationDepth;
        public bool IsSensor;
    }

    public static unsafe class Physics
    {
        internal static PhysicsFunctions GetFunctions() => new()
        {
            RebindRigidBody = &RigidBody.RebindBody
        };

        public const UInt32 AllLayers = UInt32.MaxValue;
        public const UInt32 MaxObjectLayers = 32;
        public const UInt32 MaxBroadPhaseLayers = 32;
        public const UInt32 NonMovingObjectLayer = 0;
        public const UInt32 MovingObjectLayer = 1;
        public const UInt32 NonMovingBroadPhaseLayer = 0;
        public const UInt32 MovingBroadPhaseLayer = 1;

        private static delegate* unmanaged[Cdecl]<UInt32> getObjectLayerCount;
        private static delegate* unmanaged[Cdecl]<UInt32> getBroadPhaseLayerCount;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32> getObjectLayerBroadPhaseLayer;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32, void> setObjectLayerCollision;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32> getObjectLayerCollision;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32, void> setObjectVsBroadPhaseLayerCollision;
        private static delegate* unmanaged[Cdecl]<UInt32, UInt32, Int32> getObjectVsBroadPhaseLayerCollision;
        private static delegate* unmanaged[Cdecl]<UInt32> getContactEventCount;
        private static delegate* unmanaged[Cdecl]<NativeContactEvent*, UInt32, UInt32> getContactEvents;
        private static delegate* unmanaged[Cdecl]<NVec3*, NVec3*, float, UInt32, UInt32, UInt32, Int32, RaycastHit*, Int32> raycast;
        private static delegate* unmanaged[Cdecl]<NVec3*, NVec3*, float, UInt32, UInt32, UInt32, Int32, RaycastHit*, UInt32, UInt32> raycastAll;
        private static delegate* unmanaged[Cdecl]<NVec3*, UInt32, UInt32, UInt32, Int32, CollidePointHit*, UInt32, UInt32> collidePoint;

        internal static void RegisterNativeFunctions(NativeFunctions* functions)
        {
            getObjectLayerCount = functions->GetPhysicsObjectLayerCount;
            getBroadPhaseLayerCount = functions->GetPhysicsBroadPhaseLayerCount;
            getObjectLayerBroadPhaseLayer = functions->GetPhysicsObjectLayerBroadPhaseLayer;
            setObjectLayerCollision = functions->SetPhysicsObjectLayerCollision;
            getObjectLayerCollision = functions->GetPhysicsObjectLayerCollision;
            setObjectVsBroadPhaseLayerCollision = functions->SetPhysicsObjectVsBroadPhaseLayerCollision;
            getObjectVsBroadPhaseLayerCollision = functions->GetPhysicsObjectVsBroadPhaseLayerCollision;
            getContactEventCount = functions->GetPhysicsContactEventCount;
            getContactEvents = functions->GetPhysicsContactEvents;
            raycast = functions->PhysicsRaycast;
            raycastAll = functions->PhysicsRaycastAll;
            collidePoint = functions->PhysicsCollidePoint;
        }

        public static UInt32 ObjectLayerCount => getObjectLayerCount();
        public static UInt32 BroadPhaseLayerCount => getBroadPhaseLayerCount();

        public static UInt32 LayerMask(UInt32 layer)
        {
            if (layer >= 32)
                throw new ArgumentOutOfRangeException(nameof(layer), "Layer masks support layer indices 0 through 31.");

            return 1u << (int)layer;
        }

        public static UInt32 GetObjectLayerBroadPhaseLayer(UInt32 objectLayer)
        {
            return getObjectLayerBroadPhaseLayer(objectLayer);
        }

        public static void SetObjectLayerCollision(UInt32 layer1, UInt32 layer2, bool shouldCollide)
        {
            setObjectLayerCollision(layer1, layer2, shouldCollide ? 1 : 0);
        }

        public static bool GetObjectLayerCollision(UInt32 layer1, UInt32 layer2)
        {
            return getObjectLayerCollision(layer1, layer2) != 0;
        }

        public static void SetObjectVsBroadPhaseLayerCollision(UInt32 objectLayer, UInt32 broadPhaseLayer, bool shouldCollide)
        {
            setObjectVsBroadPhaseLayerCollision(objectLayer, broadPhaseLayer, shouldCollide ? 1 : 0);
        }

        public static bool GetObjectVsBroadPhaseLayerCollision(UInt32 objectLayer, UInt32 broadPhaseLayer)
        {
            return getObjectVsBroadPhaseLayerCollision(objectLayer, broadPhaseLayer) != 0;
        }

        public static NativeContactEvent[] PollContactEvents()
        {
            UInt32 eventCount = getContactEventCount();
            if (eventCount == 0)
                return Array.Empty<NativeContactEvent>();

            NativeContactEvent[] events = new NativeContactEvent[eventCount];
            UInt32 written;
            fixed (NativeContactEvent* nativeEvents = events)
            {
                written = getContactEvents(nativeEvents, eventCount);
            }

            if (written == events.Length)
                return events;

            Array.Resize(ref events, (int)written);
            return events;
        }

        public static void DispatchContactEvents()
        {
            foreach (NativeContactEvent nativeEvent in PollContactEvents())
            {
                DispatchContactEvent(nativeEvent, true);
                DispatchContactEvent(nativeEvent, false);
            }
        }

        private static void DispatchContactEvent(NativeContactEvent nativeEvent, bool firstBody)
        {
            UInt32 bodyID = firstBody ? nativeEvent.BodyID1 : nativeEvent.BodyID2;
            ContactEvent contactEvent = ToContactEvent(nativeEvent, firstBody);
            RigidBody.TryDispatchContactEvent(bodyID, contactEvent);
            Sensor.TryDispatchContactEvent(bodyID, contactEvent);
        }

        internal static void InvokeContactCallbacks(Action<ContactEvent>? callbacks, ContactEvent contactEvent)
        {
            foreach (var callback in Delegate.EnumerateInvocationList(callbacks))
            {
                try { callback(contactEvent); }
                catch (Exception error)
                {
                    Console.Error.WriteLine($"Entity {contactEvent.SelfEntity} body {contactEvent.SelfBodyID} {contactEvent.Type} callback failed: {error}");
                }
            }
        }

        private static ContactEvent ToContactEvent(NativeContactEvent nativeEvent, bool firstBody)
        {
            NVec3 normal = nativeEvent.Normal;
            if (!firstBody)
                normal = new NVec3(-normal.x, -normal.y, -normal.z);

            return new ContactEvent
            {
                Type = (ContactEventType)nativeEvent.Type,
                SelfEntity = firstBody ? nativeEvent.Entity1 : nativeEvent.Entity2,
                OtherEntity = firstBody ? nativeEvent.Entity2 : nativeEvent.Entity1,
                SelfBodyID = firstBody ? nativeEvent.BodyID1 : nativeEvent.BodyID2,
                OtherBodyID = firstBody ? nativeEvent.BodyID2 : nativeEvent.BodyID1,
                SelfSubShapeID = firstBody ? nativeEvent.SubShapeID1 : nativeEvent.SubShapeID2,
                OtherSubShapeID = firstBody ? nativeEvent.SubShapeID2 : nativeEvent.SubShapeID1,
                SelfPoint = firstBody ? nativeEvent.Point1 : nativeEvent.Point2,
                OtherPoint = firstBody ? nativeEvent.Point2 : nativeEvent.Point1,
                Normal = normal,
                PenetrationDepth = nativeEvent.PenetrationDepth,
                IsSensor = nativeEvent.IsSensor != 0
            };
        }

        public static bool Raycast(NVec3 origin, NVec3 direction, float maxDistance, out RaycastHit hit, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            NVec3 nativeOrigin = origin;
            NVec3 nativeDirection = direction;
            RaycastHit nativeHit = default;
            bool hadHit = raycast(&nativeOrigin, &nativeDirection, maxDistance, broadPhaseLayerMask, objectLayerMask, ignoreEntity ?? UInt32.MaxValue, includeSensors ? 1 : 0, &nativeHit) != 0;
            hit = nativeHit;
            return hadHit;
        }

        public static RaycastHit[] RaycastAll(NVec3 origin, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<RaycastHit>();

            RaycastHit[] results = new RaycastHit[maxHits];
            NVec3 nativeOrigin = origin;
            NVec3 nativeDirection = direction;
            int count;
            fixed (RaycastHit* nativeResults = results)
            {
                count = (int)raycastAll(&nativeOrigin, &nativeDirection, maxDistance, broadPhaseLayerMask, objectLayerMask, ignoreEntity ?? UInt32.MaxValue, includeSensors ? 1 : 0, nativeResults, (UInt32)results.Length);
            }

            if (count == results.Length)
                return results;

            Array.Resize(ref results, count);
            return results;
        }

        public static CollidePointHit[] CollidePoint(NVec3 point, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<CollidePointHit>();

            CollidePointHit[] results = new CollidePointHit[maxHits];
            NVec3 nativePoint = point;
            int count;
            fixed (CollidePointHit* nativeResults = results)
            {
                count = (int)collidePoint(&nativePoint, broadPhaseLayerMask, objectLayerMask, ignoreEntity ?? UInt32.MaxValue, includeSensors ? 1 : 0, nativeResults, (UInt32)results.Length);
            }

            if (count == results.Length)
                return results;

            Array.Resize(ref results, count);
            return results;
        }

        public static CollideShapeHit[] CollideShape(PhysicsShape shape, NVec3 position, NQuat rotation, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideShape(shape, position, rotation, NVec3.One, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static CollideShapeHit[] CollideShape(PhysicsShape shape, NVec3 position, NQuat rotation, NVec3 scale, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<CollideShapeHit>();

            if (shape == null)
                throw new ArgumentNullException(nameof(shape));

            CollideShapeHit[] results = new CollideShapeHit[maxHits];
            NVec3 nativePosition = position;
            NQuat nativeRotation = rotation;
            NVec3 nativeScale = scale;
            int count;
            fixed (CollideShapeHit* nativeResults = results)
                count = (int)PhysicsShapeInterop.CollideShape(shape.Reference, &nativePosition, &nativeRotation, &nativeScale, broadPhaseLayerMask, objectLayerMask, ignoreEntity ?? UInt32.MaxValue, includeSensors ? 1 : 0, nativeResults, (UInt32)results.Length);

            if (count == results.Length)
                return results;

            Array.Resize(ref results, count);
            return results;
        }

        public static CollideShapeHit[] CollideSphere(NVec3 position, float radius, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<CollideShapeHit>();

            var shape = new SphereShape(radius);
            return CollideShape(shape, position, NQuat.Identity, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideSphereAny(NVec3 position, float radius, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideSphere(position, radius, 1, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors).Length > 0;
        }

        public static bool CollideSphereAny(NVec3 position, float radius, out CollideShapeHit hit, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            CollideShapeHit[] results = CollideSphere(position, radius, 1, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
            hit = results.Length > 0 ? results[0] : default;
            return results.Length > 0;
        }

        public static CollideShapeHit[] CollideBox(NVec3 position, NVec3 halfExtent, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideBox(position, halfExtent, NQuat.Identity, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static CollideShapeHit[] CollideBox(NVec3 position, NVec3 halfExtent, NQuat rotation, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<CollideShapeHit>();

            var shape = new BoxShape(halfExtent);
            return CollideShape(shape, position, rotation, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideBoxAny(NVec3 position, NVec3 halfExtent, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideBoxAny(position, halfExtent, NQuat.Identity, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideBoxAny(NVec3 position, NVec3 halfExtent, NQuat rotation, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideBox(position, halfExtent, rotation, 1, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors).Length > 0;
        }

        public static bool CollideBoxAny(NVec3 position, NVec3 halfExtent, out CollideShapeHit hit, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideBoxAny(position, halfExtent, NQuat.Identity, out hit, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideBoxAny(NVec3 position, NVec3 halfExtent, NQuat rotation, out CollideShapeHit hit, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            CollideShapeHit[] results = CollideBox(position, halfExtent, rotation, 1, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
            hit = results.Length > 0 ? results[0] : default;
            return results.Length > 0;
        }

        public static CollideShapeHit[] CollideCapsule(NVec3 position, float halfHeight, float radius, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideCapsule(position, halfHeight, radius, NQuat.Identity, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static CollideShapeHit[] CollideCapsule(NVec3 position, float halfHeight, float radius, NQuat rotation, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<CollideShapeHit>();

            var shape = new CapsuleShape(halfHeight, radius);
            return CollideShape(shape, position, rotation, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideCapsuleAny(NVec3 position, float halfHeight, float radius, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideCapsuleAny(position, halfHeight, radius, NQuat.Identity, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideCapsuleAny(NVec3 position, float halfHeight, float radius, NQuat rotation, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideCapsule(position, halfHeight, radius, rotation, 1, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors).Length > 0;
        }

        public static bool CollideCapsuleAny(NVec3 position, float halfHeight, float radius, out CollideShapeHit hit, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CollideCapsuleAny(position, halfHeight, radius, NQuat.Identity, out hit, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static bool CollideCapsuleAny(NVec3 position, float halfHeight, float radius, NQuat rotation, out CollideShapeHit hit, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            CollideShapeHit[] results = CollideCapsule(position, halfHeight, radius, rotation, 1, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
            hit = results.Length > 0 ? results[0] : default;
            return results.Length > 0;
        }

        public static ShapeCastHit[] CastShape(PhysicsShape shape, NVec3 position, NQuat rotation, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CastShape(shape, position, rotation, NVec3.One, direction, maxDistance, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static ShapeCastHit[] CastShape(PhysicsShape shape, NVec3 position, NQuat rotation, NVec3 scale, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<ShapeCastHit>();

            if (shape == null)
                throw new ArgumentNullException(nameof(shape));

            ShapeCastHit[] results = new ShapeCastHit[maxHits];
            NVec3 nativePosition = position;
            NQuat nativeRotation = rotation;
            NVec3 nativeScale = scale;
            NVec3 nativeDirection = direction;
            int count;
            fixed (ShapeCastHit* nativeResults = results)
                count = (int)PhysicsShapeInterop.CastShape(shape.Reference, &nativePosition, &nativeRotation, &nativeScale, &nativeDirection, maxDistance, broadPhaseLayerMask, objectLayerMask, ignoreEntity ?? UInt32.MaxValue, includeSensors ? 1 : 0, nativeResults, (UInt32)results.Length);

            if (count == results.Length)
                return results;

            Array.Resize(ref results, count);
            return results;
        }

        public static ShapeCastHit[] CastSphere(NVec3 position, float radius, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<ShapeCastHit>();

            var shape = new SphereShape(radius);
            return CastShape(shape, position, NQuat.Identity, direction, maxDistance, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static ShapeCastHit[] CastBox(NVec3 position, NVec3 halfExtent, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CastBox(position, halfExtent, NQuat.Identity, direction, maxDistance, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static ShapeCastHit[] CastBox(NVec3 position, NVec3 halfExtent, NQuat rotation, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<ShapeCastHit>();

            var shape = new BoxShape(halfExtent);
            return CastShape(shape, position, rotation, direction, maxDistance, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static ShapeCastHit[] CastCapsule(NVec3 position, float halfHeight, float radius, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            return CastCapsule(position, halfHeight, radius, NQuat.Identity, direction, maxDistance, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }

        public static ShapeCastHit[] CastCapsule(NVec3 position, float halfHeight, float radius, NQuat rotation, NVec3 direction, float maxDistance, int maxHits = 32, UInt32 broadPhaseLayerMask = AllLayers, UInt32 objectLayerMask = AllLayers, UInt32? ignoreEntity = null, bool includeSensors = true)
        {
            if (maxHits <= 0)
                return Array.Empty<ShapeCastHit>();

            var shape = new CapsuleShape(halfHeight, radius);
            return CastShape(shape, position, rotation, direction, maxDistance, maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors);
        }
    }
}
