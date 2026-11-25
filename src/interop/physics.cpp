#include <component/joint.hpp>
#include <component/rigidbody.hpp>
#include <component/sensor.hpp>
#include <interop/physics.hpp>
#include <input.hpp>
#include <physics/physics.hpp>
#include <physics/shape.hpp>
#include <scene.hpp>
#include <vector>

namespace vke_interop
{
    static JPH::Vec3 ToJoltVec3(const Vector3<float> &value)
    {
        return JPH::Vec3(value.x, value.y, value.z);
    }

    static JPH::RVec3 ToJoltRVec3(const Vector3<float> &value)
    {
        return JPH::RVec3(value.x, value.y, value.z);
    }

    static JPH::Quat ToJoltQuat(const Quaternion<float> &value)
    {
        return JPH::Quat(value.x, value.y, value.z, value.w).Normalized();
    }

    static Vector3<float> ToInterop(const JPH::Vec3 &value)
    {
        return Vector3<float>{value.GetX(), value.GetY(), value.GetZ()};
    }

    static JPH::BodyID ToBodyID(uint32_t bodyID)
    {
        return JPH::BodyID(bodyID);
    }

    static JPH::EActivation ToActivation(int32_t activation)
    {
        return activation == 0 ? JPH::EActivation::Activate : JPH::EActivation::DontActivate;
    }

    static JPH::ShapeRefC CreateJoltShape(int32_t shapeType, const void *shapeParams)
    {
        if (shapeParams == nullptr)
            return nullptr;

        switch (static_cast<vke_physics::PhyscisShapeType>(shapeType))
        {
        case vke_physics::PHYSICS_SHAPE_SPHERE:
        {
            const auto *shape = static_cast<const NativeSphereShape *>(shapeParams);
            return new JPH::SphereShape(shape->Radius);
        }
        case vke_physics::PHYSICS_SHAPE_BOX:
        {
            const auto *shape = static_cast<const NativeBoxShape *>(shapeParams);
            return new JPH::BoxShape(ToJoltVec3(shape->HalfExtent));
        }
        case vke_physics::PHYSICS_SHAPE_CAPSULE:
        {
            const auto *shape = static_cast<const NativeCapsuleShape *>(shapeParams);
            return new JPH::CapsuleShape(shape->HalfHeight, shape->Radius);
        }
        case vke_physics::PHYSICS_SHAPE_CYLINDER:
        {
            const auto *shape = static_cast<const NativeCylinderShape *>(shapeParams);
            return new JPH::CylinderShape(shape->HalfHeight, shape->Radius);
        }
        case vke_physics::PHYSICS_SHAPE_TRIANGLE:
        {
            const auto *shape = static_cast<const NativeTriangleShape *>(shapeParams);
            return new JPH::TriangleShape(ToJoltVec3(shape->V1), ToJoltVec3(shape->V2), ToJoltVec3(shape->V3));
        }
        case vke_physics::PHYSICS_SHAPE_PLANE:
        {
            const auto *shape = static_cast<const NativePlaneShape *>(shapeParams);
            return new JPH::PlaneShape(JPH::Plane(ToJoltVec3(shape->Normal), shape->Constant));
        }
        default:
            return nullptr;
        }
    }

    uint32_t VKE_INTEROP_CDECL GetRigidBodyBodyID(uint32_t entity)
    {
        auto *scene = vke_common::SceneManager::GetInstance();
        entt::entity ent = static_cast<entt::entity>(entity);
        if (!scene->registry.valid(ent) || !scene->registry.all_of<vke_component::RigidBody>(ent))
            return JPH::BodyID::cInvalidBodyID;

        return scene->registry.get<vke_component::RigidBody>(ent).bodyID.GetIndexAndSequenceNumber();
    }

    uint32_t VKE_INTEROP_CDECL GetSensorBodyID(uint32_t entity)
    {
        auto *scene = vke_common::SceneManager::GetInstance();
        entt::entity ent = static_cast<entt::entity>(entity);
        if (!scene->registry.valid(ent) || !scene->registry.all_of<vke_component::Sensor>(ent))
            return JPH::BodyID::cInvalidBodyID;

        return scene->registry.get<vke_component::Sensor>(ent).bodyID.GetIndexAndSequenceNumber();
    }

    void VKE_INTEROP_CDECL ActivateBody(uint32_t bodyID)
    {
        vke_physics::PhysicsManager::GetBodyInterface().ActivateBody(ToBodyID(bodyID));
    }

    void VKE_INTEROP_CDECL DeactivateBody(uint32_t bodyID)
    {
        vke_physics::PhysicsManager::GetBodyInterface().DeactivateBody(ToBodyID(bodyID));
    }

    int32_t VKE_INTEROP_CDECL IsBodyActive(uint32_t bodyID)
    {
        return vke_physics::PhysicsManager::GetBodyInterface().IsActive(ToBodyID(bodyID)) ? 1 : 0;
    }

    void VKE_INTEROP_CDECL SetBodyObjectLayer(uint32_t bodyID, uint32_t objectLayer)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetObjectLayer(ToBodyID(bodyID), static_cast<JPH::ObjectLayer>(objectLayer));
    }

    uint32_t VKE_INTEROP_CDECL GetBodyObjectLayer(uint32_t bodyID)
    {
        return vke_physics::PhysicsManager::GetBodyInterface().GetObjectLayer(ToBodyID(bodyID));
    }

    void VKE_INTEROP_CDECL SetBodyRestitution(uint32_t bodyID, float restitution)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetRestitution(ToBodyID(bodyID), restitution);
    }

    float VKE_INTEROP_CDECL GetBodyRestitution(uint32_t bodyID)
    {
        return vke_physics::PhysicsManager::GetBodyInterface().GetRestitution(ToBodyID(bodyID));
    }

    void VKE_INTEROP_CDECL SetBodyFriction(uint32_t bodyID, float friction)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetFriction(ToBodyID(bodyID), friction);
    }

    float VKE_INTEROP_CDECL GetBodyFriction(uint32_t bodyID)
    {
        return vke_physics::PhysicsManager::GetBodyInterface().GetFriction(ToBodyID(bodyID));
    }

    void VKE_INTEROP_CDECL SetBodyGravityFactor(uint32_t bodyID, float gravityFactor)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetGravityFactor(ToBodyID(bodyID), gravityFactor);
    }

    float VKE_INTEROP_CDECL GetBodyGravityFactor(uint32_t bodyID)
    {
        return vke_physics::PhysicsManager::GetBodyInterface().GetGravityFactor(ToBodyID(bodyID));
    }

    void VKE_INTEROP_CDECL GetBodyCenterOfMassPosition(uint32_t bodyID, Vector3<float> *position)
    {
        const JPH::RVec3 value = vke_physics::PhysicsManager::GetBodyInterface().GetCenterOfMassPosition(ToBodyID(bodyID));
        *position = Vector3<float>{static_cast<float>(value.GetX()), static_cast<float>(value.GetY()), static_cast<float>(value.GetZ())};
    }

    void VKE_INTEROP_CDECL MoveKinematicBody(uint32_t bodyID, const Vector3<float> *targetPosition, const Quaternion<float> *targetRotation, float deltaTime)
    {
        vke_physics::PhysicsManager::GetBodyInterface().MoveKinematic(ToBodyID(bodyID), ToJoltRVec3(*targetPosition), ToJoltQuat(*targetRotation), deltaTime);
    }

    void VKE_INTEROP_CDECL SetBodyLinearAndAngularVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity, const Vector3<float> *angularVelocity)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetLinearAndAngularVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity), ToJoltVec3(*angularVelocity));
    }

    void VKE_INTEROP_CDECL GetBodyLinearAndAngularVelocity(uint32_t bodyID, Vector3<float> *linearVelocity, Vector3<float> *angularVelocity)
    {
        JPH::Vec3 linear;
        JPH::Vec3 angular;
        vke_physics::PhysicsManager::GetBodyInterface().GetLinearAndAngularVelocity(ToBodyID(bodyID), linear, angular);
        *linearVelocity = ToInterop(linear);
        *angularVelocity = ToInterop(angular);
    }

    void VKE_INTEROP_CDECL SetBodyLinearVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetLinearVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity));
    }

    void VKE_INTEROP_CDECL GetBodyLinearVelocity(uint32_t bodyID, Vector3<float> *linearVelocity)
    {
        *linearVelocity = ToInterop(vke_physics::PhysicsManager::GetBodyInterface().GetLinearVelocity(ToBodyID(bodyID)));
    }

    void VKE_INTEROP_CDECL AddBodyLinearVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddLinearVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity));
    }

    void VKE_INTEROP_CDECL AddBodyLinearAndAngularVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity, const Vector3<float> *angularVelocity)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddLinearAndAngularVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity), ToJoltVec3(*angularVelocity));
    }

    void VKE_INTEROP_CDECL SetBodyAngularVelocity(uint32_t bodyID, const Vector3<float> *angularVelocity)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetAngularVelocity(ToBodyID(bodyID), ToJoltVec3(*angularVelocity));
    }

    void VKE_INTEROP_CDECL GetBodyAngularVelocity(uint32_t bodyID, Vector3<float> *angularVelocity)
    {
        *angularVelocity = ToInterop(vke_physics::PhysicsManager::GetBodyInterface().GetAngularVelocity(ToBodyID(bodyID)));
    }

    void VKE_INTEROP_CDECL GetBodyPointVelocity(uint32_t bodyID, const Vector3<float> *point, Vector3<float> *velocity)
    {
        *velocity = ToInterop(vke_physics::PhysicsManager::GetBodyInterface().GetPointVelocity(ToBodyID(bodyID), ToJoltRVec3(*point)));
    }

    void VKE_INTEROP_CDECL AddBodyForce(uint32_t bodyID, const Vector3<float> *force, int32_t activation)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddForce(ToBodyID(bodyID), ToJoltVec3(*force), ToActivation(activation));
    }

    void VKE_INTEROP_CDECL AddBodyForceAtPoint(uint32_t bodyID, const Vector3<float> *force, const Vector3<float> *point, int32_t activation)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddForce(ToBodyID(bodyID), ToJoltVec3(*force), ToJoltRVec3(*point), ToActivation(activation));
    }

    void VKE_INTEROP_CDECL AddBodyTorque(uint32_t bodyID, const Vector3<float> *torque, int32_t activation)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddTorque(ToBodyID(bodyID), ToJoltVec3(*torque), ToActivation(activation));
    }

    void VKE_INTEROP_CDECL AddBodyForceAndTorque(uint32_t bodyID, const Vector3<float> *force, const Vector3<float> *torque, int32_t activation)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddForceAndTorque(ToBodyID(bodyID), ToJoltVec3(*force), ToJoltVec3(*torque), ToActivation(activation));
    }

    void VKE_INTEROP_CDECL AddBodyImpulse(uint32_t bodyID, const Vector3<float> *impulse)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddImpulse(ToBodyID(bodyID), ToJoltVec3(*impulse));
    }

    void VKE_INTEROP_CDECL AddBodyImpulseAtPoint(uint32_t bodyID, const Vector3<float> *impulse, const Vector3<float> *point)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddImpulse(ToBodyID(bodyID), ToJoltVec3(*impulse), ToJoltRVec3(*point));
    }

    void VKE_INTEROP_CDECL AddBodyAngularImpulse(uint32_t bodyID, const Vector3<float> *angularImpulse)
    {
        vke_physics::PhysicsManager::GetBodyInterface().AddAngularImpulse(ToBodyID(bodyID), ToJoltVec3(*angularImpulse));
    }

    int32_t VKE_INTEROP_CDECL ApplyBodyBuoyancyImpulse(uint32_t bodyID, const Vector3<float> *surfacePosition, const Vector3<float> *surfaceNormal, float buoyancy, float linearDrag, float angularDrag, const Vector3<float> *fluidVelocity, const Vector3<float> *gravity, float deltaTime)
    {
        return vke_physics::PhysicsManager::GetBodyInterface().ApplyBuoyancyImpulse(ToBodyID(bodyID), ToJoltRVec3(*surfacePosition), ToJoltVec3(*surfaceNormal), buoyancy, linearDrag, angularDrag, ToJoltVec3(*fluidVelocity), ToJoltVec3(*gravity), deltaTime) ? 1 : 0;
    }

    int32_t VKE_INTEROP_CDECL SetBodyMotionType(uint32_t bodyID, int32_t motionType, int32_t activation)
    {
        return vke_physics::PhysicsManager::SetMotionType(ToBodyID(bodyID), static_cast<JPH::EMotionType>(motionType), ToActivation(activation)) ? 1 : 0;
    }

    int32_t VKE_INTEROP_CDECL GetBodyMotionType(uint32_t bodyID)
    {
        return static_cast<int32_t>(vke_physics::PhysicsManager::GetBodyInterface().GetMotionType(ToBodyID(bodyID)));
    }

    void VKE_INTEROP_CDECL SetBodyMotionQuality(uint32_t bodyID, int32_t motionQuality)
    {
        vke_physics::PhysicsManager::GetBodyInterface().SetMotionQuality(ToBodyID(bodyID), static_cast<JPH::EMotionQuality>(motionQuality));
    }

    int32_t VKE_INTEROP_CDECL GetBodyMotionQuality(uint32_t bodyID)
    {
        return static_cast<int32_t>(vke_physics::PhysicsManager::GetBodyInterface().GetMotionQuality(ToBodyID(bodyID)));
    }

    uint32_t VKE_INTEROP_CDECL GetPhysicsObjectLayerCount()
    {
        return vke_physics::PhysicsManager::GetConfig().objectLayerCount;
    }

    uint32_t VKE_INTEROP_CDECL GetPhysicsBroadPhaseLayerCount()
    {
        return vke_physics::PhysicsManager::GetConfig().broadPhaseLayerCount;
    }

    uint32_t VKE_INTEROP_CDECL GetPhysicsObjectLayerBroadPhaseLayer(uint32_t objectLayer)
    {
        const vke_physics::PhysicsConfig &config = vke_physics::PhysicsManager::GetConfig();
        if (objectLayer >= config.objectLayerCount)
            return 0;

        return config.objectToBroadPhase[objectLayer].GetValue();
    }

    void VKE_INTEROP_CDECL SetPhysicsObjectLayerCollision(uint32_t layer1, uint32_t layer2, int32_t shouldCollide)
    {
        vke_physics::PhysicsManager::SetObjectLayerCollision(static_cast<JPH::ObjectLayer>(layer1), static_cast<JPH::ObjectLayer>(layer2), shouldCollide != 0);
    }

    int32_t VKE_INTEROP_CDECL GetPhysicsObjectLayerCollision(uint32_t layer1, uint32_t layer2)
    {
        const vke_physics::PhysicsConfig &config = vke_physics::PhysicsManager::GetConfig();
        if (layer1 >= config.objectLayerCount || layer2 >= config.objectLayerCount)
            return 0;

        return config.objectLayerPairs[layer1][layer2] ? 1 : 0;
    }

    void VKE_INTEROP_CDECL SetPhysicsObjectVsBroadPhaseLayerCollision(uint32_t objectLayer, uint32_t broadPhaseLayer, int32_t shouldCollide)
    {
        vke_physics::PhysicsManager::SetObjectVsBroadPhaseLayerCollision(static_cast<JPH::ObjectLayer>(objectLayer), JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(broadPhaseLayer)), shouldCollide != 0);
    }

    int32_t VKE_INTEROP_CDECL GetPhysicsObjectVsBroadPhaseLayerCollision(uint32_t objectLayer, uint32_t broadPhaseLayer)
    {
        const vke_physics::PhysicsConfig &config = vke_physics::PhysicsManager::GetConfig();
        if (objectLayer >= config.objectLayerCount || broadPhaseLayer >= config.broadPhaseLayerCount)
            return 0;

        return config.objectVsBroadPhaseLayerPairs[objectLayer][broadPhaseLayer] ? 1 : 0;
    }

    static ContactEvent ToInterop(const vke_physics::ContactEvent &event)
    {
        return ContactEvent{
            static_cast<int32_t>(event.type),
            event.entity1,
            event.entity2,
            event.bodyID1.GetIndexAndSequenceNumber(),
            event.bodyID2.GetIndexAndSequenceNumber(),
            event.subShapeID1.GetValue(),
            event.subShapeID2.GetValue(),
            Vector3<float>{static_cast<float>(event.point1.GetX()), static_cast<float>(event.point1.GetY()), static_cast<float>(event.point1.GetZ())},
            Vector3<float>{static_cast<float>(event.point2.GetX()), static_cast<float>(event.point2.GetY()), static_cast<float>(event.point2.GetZ())},
            ToInterop(event.normal),
            event.penetrationDepth,
            event.isSensor ? 1 : 0};
    }

    uint32_t VKE_INTEROP_CDECL GetPhysicsContactEventCount()
    {
        return vke_physics::PhysicsManager::GetContactEventCount();
    }

    uint32_t VKE_INTEROP_CDECL GetPhysicsContactEvents(ContactEvent *events, uint32_t maxEvents)
    {
        if (events == nullptr || maxEvents == 0)
            return 0;

        std::vector<vke_physics::ContactEvent> physicsEvents(maxEvents);
        const uint32_t eventCount = vke_physics::PhysicsManager::GetContactEvents(physicsEvents.data(), maxEvents);
        for (uint32_t i = 0; i < eventCount; ++i)
            events[i] = ToInterop(physicsEvents[i]);

        return eventCount;
    }

    static RaycastHit ToInterop(const vke_physics::RaycastHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return RaycastHit{
            hit.entity,
            bodyID,
            hit.subShapeID.GetValue(),
            Vector3<float>{static_cast<float>(hit.point.GetX()), static_cast<float>(hit.point.GetY()), static_cast<float>(hit.point.GetZ())},
            ToInterop(hit.normal),
            hit.distance,
            hit.fraction,
            hit.isSensor ? 1 : 0};
    }

    static CollidePointHit ToInterop(const vke_physics::CollidePointHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return CollidePointHit{
            hit.entity,
            bodyID,
            hit.subShapeID.GetValue(),
            hit.isSensor ? 1 : 0};
    }

    static CollideShapeHit ToInterop(const vke_physics::CollideShapeHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return CollideShapeHit{
            hit.entity,
            bodyID,
            hit.subShapeID1.GetValue(),
            hit.subShapeID2.GetValue(),
            ToInterop(hit.contactPointOn1),
            ToInterop(hit.contactPointOn2),
            ToInterop(hit.penetrationAxis),
            hit.penetrationDepth,
            hit.isSensor ? 1 : 0};
    }

    static ShapeCastHit ToInterop(const vke_physics::ShapeCastHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return ShapeCastHit{
            hit.entity,
            bodyID,
            hit.subShapeID1.GetValue(),
            hit.subShapeID2.GetValue(),
            ToInterop(hit.contactPointOn1),
            ToInterop(hit.contactPointOn2),
            ToInterop(hit.penetrationAxis),
            hit.penetrationDepth,
            hit.distance,
            hit.fraction,
            hit.isBackFaceHit ? 1 : 0,
            hit.isSensor ? 1 : 0};
    }

    int32_t VKE_INTEROP_CDECL GetMouseRay(Vector3<float> *origin, Vector3<float> *direction)
    {
        *origin = {};
        *direction = {};
        const auto mouse = vke_common::InputManager::GetMouseViewportPosition();
        if (!mouse)
            return 0;
        const auto &camera = vke_render::Renderer::GetCameraInfo();
        auto point = camera.invProjection * glm::vec4(2 * mouse->x - 1, 2 * mouse->y - 1, 0, 1);
        point /= point.w;
        const auto ray = glm::normalize(glm::vec3(camera.invView * glm::vec4(glm::vec3(point), 0)));
        *origin = {camera.viewPos.x, camera.viewPos.y, camera.viewPos.z};
        *direction = {ray.x, ray.y, ray.z};
        return 1;
    }

    int32_t VKE_INTEROP_CDECL PhysicsRaycast(const Vector3<float> *origin, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, RaycastHit *hit)
    {
        if (origin == nullptr || direction == nullptr || hit == nullptr)
            return 0;

        vke_physics::RaycastHit physicsHit;
        if (!vke_physics::PhysicsManager::Raycast(ToJoltRVec3(*origin), ToJoltVec3(*direction), maxDistance, physicsHit, broadPhaseLayerMask, objectLayerMask))
            return 0;

        *hit = ToInterop(physicsHit);
        return 1;
    }

    uint32_t VKE_INTEROP_CDECL PhysicsRaycastAll(const Vector3<float> *origin, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, RaycastHit *hits, uint32_t maxHits)
    {
        if (origin == nullptr || direction == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        std::vector<vke_physics::RaycastHit> physicsHits(maxHits);
        const uint32_t hitCount = vke_physics::PhysicsManager::RaycastAll(ToJoltRVec3(*origin), ToJoltVec3(*direction), maxDistance, physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    uint32_t VKE_INTEROP_CDECL PhysicsCollidePoint(const Vector3<float> *point, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, CollidePointHit *hits, uint32_t maxHits)
    {
        if (point == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        std::vector<vke_physics::CollidePointHit> physicsHits(maxHits);
        const uint32_t hitCount = vke_physics::PhysicsManager::CollidePoint(ToJoltRVec3(*point), physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    uint32_t VKE_INTEROP_CDECL PhysicsCollideShape(int32_t shapeType, const void *shapeParams, const Vector3<float> *position, const Quaternion<float> *rotation, const Vector3<float> *scale, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, CollideShapeHit *hits, uint32_t maxHits)
    {
        if (shapeParams == nullptr || position == nullptr || rotation == nullptr || scale == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        JPH::ShapeRefC shapeRef = CreateJoltShape(shapeType, shapeParams);
        if (shapeRef == nullptr)
            return 0;

        std::vector<vke_physics::CollideShapeHit> physicsHits(maxHits);
        const uint32_t hitCount = vke_physics::PhysicsManager::CollideShape(shapeRef.GetPtr(), ToJoltVec3(*scale), ToJoltRVec3(*position), ToJoltQuat(*rotation), physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    uint32_t VKE_INTEROP_CDECL PhysicsCastShape(int32_t shapeType, const void *shapeParams, const Vector3<float> *position, const Quaternion<float> *rotation, const Vector3<float> *scale, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, ShapeCastHit *hits, uint32_t maxHits)
    {
        if (shapeParams == nullptr || position == nullptr || rotation == nullptr || scale == nullptr || direction == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        JPH::ShapeRefC shapeRef = CreateJoltShape(shapeType, shapeParams);
        if (shapeRef == nullptr)
            return 0;

        std::vector<vke_physics::ShapeCastHit> physicsHits(maxHits);
        const uint32_t hitCount = vke_physics::PhysicsManager::CastShape(shapeRef.GetPtr(), ToJoltVec3(*scale), ToJoltRVec3(*position), ToJoltQuat(*rotation), ToJoltVec3(*direction), maxDistance, physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    static vke_component::Joint *FindJoint(uint32_t entity, int32_t type)
    {
        return vke_component::FindJoint(vke_common::SceneManager::GetInstance()->registry,
                                        static_cast<entt::entity>(entity), static_cast<vke_common::ComponentType>(type));
    }

    int32_t VKE_INTEROP_CDECL GetJointInfo(uint32_t entity, int32_t type, JointInfo *info)
    {
        auto *joint = FindJoint(entity, type);
        if (!joint || !info)
            return 0;
        const auto &data = joint->GetReferences();
        *info = {type, joint->GetCommonSettings().mEnabled, joint->GetConstraint() != nullptr,
                 static_cast<uint32_t>(data.body1), static_cast<uint32_t>(data.body2),
                 static_cast<uint32_t>(data.joint1), static_cast<uint32_t>(data.joint2)};
        return 1;
    }

    int32_t VKE_INTEROP_CDECL SetJointEnabled(uint32_t entity, int32_t type, int32_t enabled)
    {
        auto *joint = FindJoint(entity, type);
        if (!joint)
            return 0;
        joint->SetEnabled(enabled != 0);
        return 1;
    }

    template <typename Visitor>
    static int32_t VisitMotorJoint(uint32_t entity, int32_t type, Visitor &&visit)
    {
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        switch (static_cast<vke_common::ComponentType>(type))
        {
        case vke_common::ComponentType::HingeJoint:
            if (auto *joint = registry.try_get<vke_component::HingeJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            break;
        case vke_common::ComponentType::SliderJoint:
            if (auto *joint = registry.try_get<vke_component::SliderJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            break;
        case vke_common::ComponentType::SwingTwistJoint:
            if (auto *joint = registry.try_get<vke_component::SwingTwistJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            break;
        case vke_common::ComponentType::SixDOFJoint:
            if (auto *joint = registry.try_get<vke_component::SixDOFJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            break;
        default:
            break;
        }
        return 0;
    }

    int32_t VKE_INTEROP_CDECL GetJointMotor(uint32_t entity, int32_t type, JointMotor *motor)
    {
        if (!motor)
            return 0;
        return VisitMotorJoint(entity, type, [&](auto &joint)
                               {
            const auto &m = joint.GetData().GetMotor();
            for (int i = 0; i < 6; ++i) motor->states[i] = static_cast<int32_t>(m.states[i]);
            motor->targetPosition = ToInterop(m.targetPosition);
            motor->targetOrientation = {m.targetOrientation.GetX(), m.targetOrientation.GetY(), m.targetOrientation.GetZ(), m.targetOrientation.GetW()};
            motor->targetVelocity = ToInterop(m.targetVelocity);
            motor->targetAngularVelocity = ToInterop(m.targetAngularVelocity);
            return 1; });
    }

    int32_t VKE_INTEROP_CDECL SetJointMotor(uint32_t entity, int32_t type, const JointMotor *motor)
    {
        if (!motor)
            return 0;
        return VisitMotorJoint(entity, type, [&](auto &joint)
                               {
            vke_component::JointMotorData m;
            for (int i = 0; i < 6; ++i) m.states[i] = static_cast<JPH::EMotorState>(motor->states[i]);
            m.targetPosition = ToJoltVec3(motor->targetPosition);
            m.targetOrientation = JPH::Quat(motor->targetOrientation.x, motor->targetOrientation.y, motor->targetOrientation.z, motor->targetOrientation.w);
            m.targetVelocity = ToJoltVec3(motor->targetVelocity);
            m.targetAngularVelocity = ToJoltVec3(motor->targetAngularVelocity);
            return int32_t(joint.SetMotor(m).has_value()); });
    }

    static JointCommonSettings ToInterop(const vke_component::JointCommonSettings &s)
    {
        return {s.mEnabled, s.mConstraintPriority, s.mNumVelocityStepsOverride,
                s.mNumPositionStepsOverride, s.mDrawConstraintSize, s.mUserData};
    }

    static vke_component::JointCommonSettings ToNative(const JointCommonSettings &s)
    {
        vke_component::JointCommonSettings value;
        value.mEnabled = s.enabled != 0;
        value.mConstraintPriority = s.constraintPriority;
        value.mNumVelocityStepsOverride = s.numVelocityStepsOverride;
        value.mNumPositionStepsOverride = s.numPositionStepsOverride;
        value.mDrawConstraintSize = s.drawConstraintSize;
        value.mUserData = s.userData;
        return value;
    }

    static JointSpringSettings ToInterop(const JPH::SpringSettings &s)
    {
        return {static_cast<int32_t>(s.mMode), s.mFrequency, s.mDamping};
    }
    static JPH::SpringSettings ToNative(const JointSpringSettings &s)
    {
        return {static_cast<JPH::ESpringMode>(s.mode), s.frequency, s.damping};
    }
    static JointMotorSettings ToInterop(const JPH::MotorSettings &s)
    {
        return {ToInterop(s.mSpringSettings), s.mMinForceLimit, s.mMaxForceLimit, s.mMinTorqueLimit, s.mMaxTorqueLimit};
    }
    static JPH::MotorSettings ToNative(const JointMotorSettings &s)
    {
        JPH::MotorSettings value;
        value.mSpringSettings = ToNative(s.springSettings);
        value.mMinForceLimit = s.minForceLimit;
        value.mMaxForceLimit = s.maxForceLimit;
        value.mMinTorqueLimit = s.minTorqueLimit;
        value.mMaxTorqueLimit = s.maxTorqueLimit;
        return value;
    }

    static void ReadSettings(FixedJointSettings &out, const vke_component::FixedJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = {s.mPoint1.GetX(), s.mPoint1.GetY(), s.mPoint1.GetZ()};
        out.axisX1 = {s.mAxisX1.GetX(), s.mAxisX1.GetY(), s.mAxisX1.GetZ()};
        out.axisY1 = {s.mAxisY1.GetX(), s.mAxisY1.GetY(), s.mAxisY1.GetZ()};
        out.point2 = {s.mPoint2.GetX(), s.mPoint2.GetY(), s.mPoint2.GetZ()};
        out.axisX2 = {s.mAxisX2.GetX(), s.mAxisX2.GetY(), s.mAxisX2.GetZ()};
        out.axisY2 = {s.mAxisY2.GetX(), s.mAxisY2.GetY(), s.mAxisY2.GetZ()};
    }

    static void WriteSettings(const FixedJointSettings &value, vke_component::FixedJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = JPH::RVec3(value.point1.x, value.point1.y, value.point1.z);
        s.mAxisX1 = JPH::Vec3(value.axisX1.x, value.axisX1.y, value.axisX1.z);
        s.mAxisY1 = JPH::Vec3(value.axisY1.x, value.axisY1.y, value.axisY1.z);
        s.mPoint2 = JPH::RVec3(value.point2.x, value.point2.y, value.point2.z);
        s.mAxisX2 = JPH::Vec3(value.axisX2.x, value.axisX2.y, value.axisX2.z);
        s.mAxisY2 = JPH::Vec3(value.axisY2.x, value.axisY2.y, value.axisY2.z);
    }

    static void ReadSettings(PointJointSettings &out, const vke_component::PointJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = {s.mPoint1.GetX(), s.mPoint1.GetY(), s.mPoint1.GetZ()};
        out.point2 = {s.mPoint2.GetX(), s.mPoint2.GetY(), s.mPoint2.GetZ()};
    }

    static void WriteSettings(const PointJointSettings &value, vke_component::PointJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = JPH::RVec3(value.point1.x, value.point1.y, value.point1.z);
        s.mPoint2 = JPH::RVec3(value.point2.x, value.point2.y, value.point2.z);
    }

    static void ReadSettings(HingeJointSettings &out, const vke_component::HingeJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = {s.mPoint1.GetX(), s.mPoint1.GetY(), s.mPoint1.GetZ()};
        out.hingeAxis1 = {s.mHingeAxis1.GetX(), s.mHingeAxis1.GetY(), s.mHingeAxis1.GetZ()};
        out.normalAxis1 = {s.mNormalAxis1.GetX(), s.mNormalAxis1.GetY(), s.mNormalAxis1.GetZ()};
        out.point2 = {s.mPoint2.GetX(), s.mPoint2.GetY(), s.mPoint2.GetZ()};
        out.hingeAxis2 = {s.mHingeAxis2.GetX(), s.mHingeAxis2.GetY(), s.mHingeAxis2.GetZ()};
        out.normalAxis2 = {s.mNormalAxis2.GetX(), s.mNormalAxis2.GetY(), s.mNormalAxis2.GetZ()};
        out.limitsMin = s.mLimitsMin;
        out.limitsMax = s.mLimitsMax;
        out.limitsSpringSettings = ToInterop(s.mLimitsSpringSettings);
        out.maxFrictionTorque = s.mMaxFrictionTorque;
        out.motorSettings = ToInterop(s.mMotorSettings);
    }

    static void WriteSettings(const HingeJointSettings &value, vke_component::HingeJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = JPH::RVec3(value.point1.x, value.point1.y, value.point1.z);
        s.mHingeAxis1 = JPH::Vec3(value.hingeAxis1.x, value.hingeAxis1.y, value.hingeAxis1.z);
        s.mNormalAxis1 = JPH::Vec3(value.normalAxis1.x, value.normalAxis1.y, value.normalAxis1.z);
        s.mPoint2 = JPH::RVec3(value.point2.x, value.point2.y, value.point2.z);
        s.mHingeAxis2 = JPH::Vec3(value.hingeAxis2.x, value.hingeAxis2.y, value.hingeAxis2.z);
        s.mNormalAxis2 = JPH::Vec3(value.normalAxis2.x, value.normalAxis2.y, value.normalAxis2.z);
        s.mLimitsMin = value.limitsMin;
        s.mLimitsMax = value.limitsMax;
        s.mLimitsSpringSettings = ToNative(value.limitsSpringSettings);
        s.mMaxFrictionTorque = value.maxFrictionTorque;
        s.mMotorSettings = ToNative(value.motorSettings);
    }

    static void ReadSettings(SliderJointSettings &out, const vke_component::SliderJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = {s.mPoint1.GetX(), s.mPoint1.GetY(), s.mPoint1.GetZ()};
        out.sliderAxis1 = {s.mSliderAxis1.GetX(), s.mSliderAxis1.GetY(), s.mSliderAxis1.GetZ()};
        out.normalAxis1 = {s.mNormalAxis1.GetX(), s.mNormalAxis1.GetY(), s.mNormalAxis1.GetZ()};
        out.point2 = {s.mPoint2.GetX(), s.mPoint2.GetY(), s.mPoint2.GetZ()};
        out.sliderAxis2 = {s.mSliderAxis2.GetX(), s.mSliderAxis2.GetY(), s.mSliderAxis2.GetZ()};
        out.normalAxis2 = {s.mNormalAxis2.GetX(), s.mNormalAxis2.GetY(), s.mNormalAxis2.GetZ()};
        out.limitsMin = s.mLimitsMin;
        out.limitsMax = s.mLimitsMax;
        out.limitsSpringSettings = ToInterop(s.mLimitsSpringSettings);
        out.maxFrictionForce = s.mMaxFrictionForce;
        out.motorSettings = ToInterop(s.mMotorSettings);
    }

    static void WriteSettings(const SliderJointSettings &value, vke_component::SliderJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = JPH::RVec3(value.point1.x, value.point1.y, value.point1.z);
        s.mSliderAxis1 = JPH::Vec3(value.sliderAxis1.x, value.sliderAxis1.y, value.sliderAxis1.z);
        s.mNormalAxis1 = JPH::Vec3(value.normalAxis1.x, value.normalAxis1.y, value.normalAxis1.z);
        s.mPoint2 = JPH::RVec3(value.point2.x, value.point2.y, value.point2.z);
        s.mSliderAxis2 = JPH::Vec3(value.sliderAxis2.x, value.sliderAxis2.y, value.sliderAxis2.z);
        s.mNormalAxis2 = JPH::Vec3(value.normalAxis2.x, value.normalAxis2.y, value.normalAxis2.z);
        s.mLimitsMin = value.limitsMin;
        s.mLimitsMax = value.limitsMax;
        s.mLimitsSpringSettings = ToNative(value.limitsSpringSettings);
        s.mMaxFrictionForce = value.maxFrictionForce;
        s.mMotorSettings = ToNative(value.motorSettings);
    }

    static void ReadSettings(DistanceJointSettings &out, const vke_component::DistanceJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = {s.mPoint1.GetX(), s.mPoint1.GetY(), s.mPoint1.GetZ()};
        out.point2 = {s.mPoint2.GetX(), s.mPoint2.GetY(), s.mPoint2.GetZ()};
        out.minDistance = s.mMinDistance;
        out.maxDistance = s.mMaxDistance;
        out.limitsSpringSettings = ToInterop(s.mLimitsSpringSettings);
    }

    static void WriteSettings(const DistanceJointSettings &value, vke_component::DistanceJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = JPH::RVec3(value.point1.x, value.point1.y, value.point1.z);
        s.mPoint2 = JPH::RVec3(value.point2.x, value.point2.y, value.point2.z);
        s.mMinDistance = value.minDistance;
        s.mMaxDistance = value.maxDistance;
        s.mLimitsSpringSettings = ToNative(value.limitsSpringSettings);
    }

    static void ReadSettings(ConeJointSettings &out, const vke_component::ConeJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = {s.mPoint1.GetX(), s.mPoint1.GetY(), s.mPoint1.GetZ()};
        out.twistAxis1 = {s.mTwistAxis1.GetX(), s.mTwistAxis1.GetY(), s.mTwistAxis1.GetZ()};
        out.point2 = {s.mPoint2.GetX(), s.mPoint2.GetY(), s.mPoint2.GetZ()};
        out.twistAxis2 = {s.mTwistAxis2.GetX(), s.mTwistAxis2.GetY(), s.mTwistAxis2.GetZ()};
        out.halfConeAngle = s.mHalfConeAngle;
    }

    static void WriteSettings(const ConeJointSettings &value, vke_component::ConeJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = JPH::RVec3(value.point1.x, value.point1.y, value.point1.z);
        s.mTwistAxis1 = JPH::Vec3(value.twistAxis1.x, value.twistAxis1.y, value.twistAxis1.z);
        s.mPoint2 = JPH::RVec3(value.point2.x, value.point2.y, value.point2.z);
        s.mTwistAxis2 = JPH::Vec3(value.twistAxis2.x, value.twistAxis2.y, value.twistAxis2.z);
        s.mHalfConeAngle = value.halfConeAngle;
    }

    static void ReadSettings(SwingTwistJointSettings &out, const vke_component::SwingTwistJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.position1 = {s.mPosition1.GetX(), s.mPosition1.GetY(), s.mPosition1.GetZ()};
        out.twistAxis1 = {s.mTwistAxis1.GetX(), s.mTwistAxis1.GetY(), s.mTwistAxis1.GetZ()};
        out.planeAxis1 = {s.mPlaneAxis1.GetX(), s.mPlaneAxis1.GetY(), s.mPlaneAxis1.GetZ()};
        out.position2 = {s.mPosition2.GetX(), s.mPosition2.GetY(), s.mPosition2.GetZ()};
        out.twistAxis2 = {s.mTwistAxis2.GetX(), s.mTwistAxis2.GetY(), s.mTwistAxis2.GetZ()};
        out.planeAxis2 = {s.mPlaneAxis2.GetX(), s.mPlaneAxis2.GetY(), s.mPlaneAxis2.GetZ()};
        out.swingType = static_cast<int32_t>(s.mSwingType);
        out.normalHalfConeAngle = s.mNormalHalfConeAngle;
        out.planeHalfConeAngle = s.mPlaneHalfConeAngle;
        out.twistMinAngle = s.mTwistMinAngle;
        out.twistMaxAngle = s.mTwistMaxAngle;
        out.maxFrictionTorque = s.mMaxFrictionTorque;
        out.swingMotorSettings = ToInterop(s.mSwingMotorSettings);
        out.twistMotorSettings = ToInterop(s.mTwistMotorSettings);
    }

    static void WriteSettings(const SwingTwistJointSettings &value, vke_component::SwingTwistJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPosition1 = JPH::RVec3(value.position1.x, value.position1.y, value.position1.z);
        s.mTwistAxis1 = JPH::Vec3(value.twistAxis1.x, value.twistAxis1.y, value.twistAxis1.z);
        s.mPlaneAxis1 = JPH::Vec3(value.planeAxis1.x, value.planeAxis1.y, value.planeAxis1.z);
        s.mPosition2 = JPH::RVec3(value.position2.x, value.position2.y, value.position2.z);
        s.mTwistAxis2 = JPH::Vec3(value.twistAxis2.x, value.twistAxis2.y, value.twistAxis2.z);
        s.mPlaneAxis2 = JPH::Vec3(value.planeAxis2.x, value.planeAxis2.y, value.planeAxis2.z);
        s.mSwingType = static_cast<JPH::ESwingType>(value.swingType);
        s.mNormalHalfConeAngle = value.normalHalfConeAngle;
        s.mPlaneHalfConeAngle = value.planeHalfConeAngle;
        s.mTwistMinAngle = value.twistMinAngle;
        s.mTwistMaxAngle = value.twistMaxAngle;
        s.mMaxFrictionTorque = value.maxFrictionTorque;
        s.mSwingMotorSettings = ToNative(value.swingMotorSettings);
        s.mTwistMotorSettings = ToNative(value.twistMotorSettings);
    }

    static void ReadSettings(SixDOFJointSettings &out, const vke_component::SixDOFJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.position1 = {s.mPosition1.GetX(), s.mPosition1.GetY(), s.mPosition1.GetZ()};
        out.axisX1 = {s.mAxisX1.GetX(), s.mAxisX1.GetY(), s.mAxisX1.GetZ()};
        out.axisY1 = {s.mAxisY1.GetX(), s.mAxisY1.GetY(), s.mAxisY1.GetZ()};
        out.position2 = {s.mPosition2.GetX(), s.mPosition2.GetY(), s.mPosition2.GetZ()};
        out.axisX2 = {s.mAxisX2.GetX(), s.mAxisX2.GetY(), s.mAxisX2.GetZ()};
        out.axisY2 = {s.mAxisY2.GetX(), s.mAxisY2.GetY(), s.mAxisY2.GetZ()};
        for (int i = 0; i < 6; ++i)
            out.maxFriction[i] = s.mMaxFriction[i];
        out.swingType = static_cast<int32_t>(s.mSwingType);
        for (int i = 0; i < 6; ++i)
            out.limitMin[i] = s.mLimitMin[i];
        for (int i = 0; i < 6; ++i)
            out.limitMax[i] = s.mLimitMax[i];
        for (int i = 0; i < 3; ++i)
            out.limitsSpringSettings[i] = ToInterop(s.mLimitsSpringSettings[i]);
        for (int i = 0; i < 6; ++i)
            out.motorSettings[i] = ToInterop(s.mMotorSettings[i]);
    }

    static void WriteSettings(const SixDOFJointSettings &value, vke_component::SixDOFJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPosition1 = JPH::RVec3(value.position1.x, value.position1.y, value.position1.z);
        s.mAxisX1 = JPH::Vec3(value.axisX1.x, value.axisX1.y, value.axisX1.z);
        s.mAxisY1 = JPH::Vec3(value.axisY1.x, value.axisY1.y, value.axisY1.z);
        s.mPosition2 = JPH::RVec3(value.position2.x, value.position2.y, value.position2.z);
        s.mAxisX2 = JPH::Vec3(value.axisX2.x, value.axisX2.y, value.axisX2.z);
        s.mAxisY2 = JPH::Vec3(value.axisY2.x, value.axisY2.y, value.axisY2.z);
        for (int i = 0; i < 6; ++i)
            s.mMaxFriction[i] = value.maxFriction[i];
        s.mSwingType = static_cast<JPH::ESwingType>(value.swingType);
        for (int i = 0; i < 6; ++i)
            s.mLimitMin[i] = value.limitMin[i];
        for (int i = 0; i < 6; ++i)
            s.mLimitMax[i] = value.limitMax[i];
        for (int i = 0; i < 3; ++i)
            s.mLimitsSpringSettings[i] = ToNative(value.limitsSpringSettings[i]);
        for (int i = 0; i < 6; ++i)
            s.mMotorSettings[i] = ToNative(value.motorSettings[i]);
    }

    static void ReadSettings(GearJointSettings &out, const vke_component::GearJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        out.joint1 = static_cast<uint32_t>(data.joint1);
        out.joint2 = static_cast<uint32_t>(data.joint2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.hingeAxis1 = {s.mHingeAxis1.GetX(), s.mHingeAxis1.GetY(), s.mHingeAxis1.GetZ()};
        out.hingeAxis2 = {s.mHingeAxis2.GetX(), s.mHingeAxis2.GetY(), s.mHingeAxis2.GetZ()};
        out.ratio = s.mRatio;
    }

    static void WriteSettings(const GearJointSettings &value, vke_component::GearJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        data.joint1 = static_cast<entt::entity>(value.joint1);
        data.joint2 = static_cast<entt::entity>(value.joint2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mHingeAxis1 = JPH::Vec3(value.hingeAxis1.x, value.hingeAxis1.y, value.hingeAxis1.z);
        s.mHingeAxis2 = JPH::Vec3(value.hingeAxis2.x, value.hingeAxis2.y, value.hingeAxis2.z);
        s.mRatio = value.ratio;
    }

    static void ReadSettings(RackAndPinionJointSettings &out, const vke_component::RackAndPinionJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        out.joint1 = static_cast<uint32_t>(data.joint1);
        out.joint2 = static_cast<uint32_t>(data.joint2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.hingeAxis = {s.mHingeAxis.GetX(), s.mHingeAxis.GetY(), s.mHingeAxis.GetZ()};
        out.sliderAxis = {s.mSliderAxis.GetX(), s.mSliderAxis.GetY(), s.mSliderAxis.GetZ()};
        out.ratio = s.mRatio;
    }

    static void WriteSettings(const RackAndPinionJointSettings &value, vke_component::RackAndPinionJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        data.joint1 = static_cast<entt::entity>(value.joint1);
        data.joint2 = static_cast<entt::entity>(value.joint2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mHingeAxis = JPH::Vec3(value.hingeAxis.x, value.hingeAxis.y, value.hingeAxis.z);
        s.mSliderAxis = JPH::Vec3(value.sliderAxis.x, value.sliderAxis.y, value.sliderAxis.z);
        s.mRatio = value.ratio;
    }

    static void ReadSettings(PulleyJointSettings &out, const vke_component::PulleyJointData &data)
    {
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.bodyPoint1 = {s.mBodyPoint1.GetX(), s.mBodyPoint1.GetY(), s.mBodyPoint1.GetZ()};
        out.fixedPoint1 = {s.mFixedPoint1.GetX(), s.mFixedPoint1.GetY(), s.mFixedPoint1.GetZ()};
        out.bodyPoint2 = {s.mBodyPoint2.GetX(), s.mBodyPoint2.GetY(), s.mBodyPoint2.GetZ()};
        out.fixedPoint2 = {s.mFixedPoint2.GetX(), s.mFixedPoint2.GetY(), s.mFixedPoint2.GetZ()};
        out.ratio = s.mRatio;
        out.minLength = s.mMinLength;
        out.maxLength = s.mMaxLength;
    }

    static void WriteSettings(const PulleyJointSettings &value, vke_component::PulleyJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<vke_component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mBodyPoint1 = JPH::RVec3(value.bodyPoint1.x, value.bodyPoint1.y, value.bodyPoint1.z);
        s.mFixedPoint1 = JPH::RVec3(value.fixedPoint1.x, value.fixedPoint1.y, value.fixedPoint1.z);
        s.mBodyPoint2 = JPH::RVec3(value.bodyPoint2.x, value.bodyPoint2.y, value.bodyPoint2.z);
        s.mFixedPoint2 = JPH::RVec3(value.fixedPoint2.x, value.fixedPoint2.y, value.fixedPoint2.z);
        s.mRatio = value.ratio;
        s.mMinLength = value.minLength;
        s.mMaxLength = value.maxLength;
    }

    int32_t VKE_INTEROP_CDECL GetJointSettings(uint32_t entity, int32_t type, void *settings)
    {
        if (!settings)
            return 0;
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        switch (static_cast<vke_common::ComponentType>(type))
        {
        case vke_common::ComponentType::FixedJoint:
            if (auto *joint = registry.try_get<vke_component::FixedJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<FixedJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::PointJoint:
            if (auto *joint = registry.try_get<vke_component::PointJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<PointJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::HingeJoint:
            if (auto *joint = registry.try_get<vke_component::HingeJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<HingeJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::SliderJoint:
            if (auto *joint = registry.try_get<vke_component::SliderJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<SliderJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::DistanceJoint:
            if (auto *joint = registry.try_get<vke_component::DistanceJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<DistanceJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::ConeJoint:
            if (auto *joint = registry.try_get<vke_component::ConeJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<ConeJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::SwingTwistJoint:
            if (auto *joint = registry.try_get<vke_component::SwingTwistJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<SwingTwistJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::SixDOFJoint:
            if (auto *joint = registry.try_get<vke_component::SixDOFJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<SixDOFJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::GearJoint:
            if (auto *joint = registry.try_get<vke_component::GearJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<GearJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::RackAndPinionJoint:
            if (auto *joint = registry.try_get<vke_component::RackAndPinionJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<RackAndPinionJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        case vke_common::ComponentType::PulleyJoint:
            if (auto *joint = registry.try_get<vke_component::PulleyJoint>(static_cast<entt::entity>(entity)))
            {
                ReadSettings(*static_cast<PulleyJointSettings *>(settings), joint->GetData());
                return 1;
            }
            return 0;
        default:
            return 0;
        }
    }

    int32_t VKE_INTEROP_CDECL ConfigureJoint(uint32_t entity, int32_t type, const void *settings)
    {
        if (!settings)
            return 0;
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        switch (static_cast<vke_common::ComponentType>(type))
        {
        case vke_common::ComponentType::FixedJoint:
            if (auto *joint = registry.try_get<vke_component::FixedJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const FixedJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::PointJoint:
            if (auto *joint = registry.try_get<vke_component::PointJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const PointJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::HingeJoint:
            if (auto *joint = registry.try_get<vke_component::HingeJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const HingeJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::SliderJoint:
            if (auto *joint = registry.try_get<vke_component::SliderJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const SliderJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::DistanceJoint:
            if (auto *joint = registry.try_get<vke_component::DistanceJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const DistanceJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::ConeJoint:
            if (auto *joint = registry.try_get<vke_component::ConeJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const ConeJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::SwingTwistJoint:
            if (auto *joint = registry.try_get<vke_component::SwingTwistJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const SwingTwistJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::SixDOFJoint:
            if (auto *joint = registry.try_get<vke_component::SixDOFJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const SixDOFJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::GearJoint:
            if (auto *joint = registry.try_get<vke_component::GearJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const GearJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::RackAndPinionJoint:
            if (auto *joint = registry.try_get<vke_component::RackAndPinionJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const RackAndPinionJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        case vke_common::ComponentType::PulleyJoint:
            if (auto *joint = registry.try_get<vke_component::PulleyJoint>(static_cast<entt::entity>(entity)))
            {
                auto data = joint->GetData();
                WriteSettings(*static_cast<const PulleyJointSettings *>(settings), data);
                return joint->ApplyData(data).has_value();
            }
            return 0;
        default:
            return 0;
        }
    }
    template <typename Visitor>
    static int32_t VisitJoint(uint32_t entity, int32_t type, Visitor &&visit)
    {
        auto &registry = vke_common::SceneManager::GetInstance()->registry;
        switch (static_cast<vke_common::ComponentType>(type))
        {
        case vke_common::ComponentType::FixedJoint:
            if (auto *joint = registry.try_get<vke_component::FixedJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::PointJoint:
            if (auto *joint = registry.try_get<vke_component::PointJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::HingeJoint:
            if (auto *joint = registry.try_get<vke_component::HingeJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::SliderJoint:
            if (auto *joint = registry.try_get<vke_component::SliderJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::DistanceJoint:
            if (auto *joint = registry.try_get<vke_component::DistanceJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::ConeJoint:
            if (auto *joint = registry.try_get<vke_component::ConeJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::SwingTwistJoint:
            if (auto *joint = registry.try_get<vke_component::SwingTwistJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::SixDOFJoint:
            if (auto *joint = registry.try_get<vke_component::SixDOFJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::GearJoint:
            if (auto *joint = registry.try_get<vke_component::GearJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::RackAndPinionJoint:
            if (auto *joint = registry.try_get<vke_component::RackAndPinionJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        case vke_common::ComponentType::PulleyJoint:
            if (auto *joint = registry.try_get<vke_component::PulleyJoint>(static_cast<entt::entity>(entity)))
                return visit(*joint);
            return 0;
        default:
            return 0;
        }
    }

    int32_t VKE_INTEROP_CDECL GetJointConstraintPriority(uint32_t entity, int32_t type, uint32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetConstraintPriority(); })
            {
                const auto result = joint.GetConstraintPriority();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointConstraintPriority(uint32_t entity, int32_t type, uint32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetConstraintPriority(value); })
                return joint.SetConstraintPriority(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointNumVelocityStepsOverride(uint32_t entity, int32_t type, uint32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetNumVelocityStepsOverride(); })
            {
                const auto result = joint.GetNumVelocityStepsOverride();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointNumVelocityStepsOverride(uint32_t entity, int32_t type, uint32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetNumVelocityStepsOverride(value); })
                return joint.SetNumVelocityStepsOverride(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointNumPositionStepsOverride(uint32_t entity, int32_t type, uint32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetNumPositionStepsOverride(); })
            {
                const auto result = joint.GetNumPositionStepsOverride();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointNumPositionStepsOverride(uint32_t entity, int32_t type, uint32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetNumPositionStepsOverride(value); })
                return joint.SetNumPositionStepsOverride(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointDrawConstraintSize(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetDrawConstraintSize(); })
            {
                const auto result = joint.GetDrawConstraintSize();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointDrawConstraintSize(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetDrawConstraintSize(value); })
                return joint.SetDrawConstraintSize(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointUserData(uint32_t entity, int32_t type, uint64_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetUserData(); })
            {
                const auto result = joint.GetUserData();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointUserData(uint32_t entity, int32_t type, uint64_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetUserData(value); })
                return joint.SetUserData(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointPoint1(uint32_t entity, int32_t type, Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetPoint1(); })
            {
                const auto result = joint.GetPoint1();
                *value = {result.GetX(), result.GetY(), result.GetZ()};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointPoint1(uint32_t entity, int32_t type, const Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetPoint1(JPH::RVec3(value->x, value->y, value->z)); })
                return joint.SetPoint1(JPH::RVec3(value->x, value->y, value->z)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointPoint2(uint32_t entity, int32_t type, Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetPoint2(); })
            {
                const auto result = joint.GetPoint2();
                *value = {result.GetX(), result.GetY(), result.GetZ()};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointPoint2(uint32_t entity, int32_t type, const Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetPoint2(JPH::RVec3(value->x, value->y, value->z)); })
                return joint.SetPoint2(JPH::RVec3(value->x, value->y, value->z)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointLimits(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLimits(); })
            {
                const auto result = joint.GetLimits();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointLimits(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLimits(value->min, value->max); })
                return joint.SetLimits(value->min, value->max).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointDistance(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetDistance(); })
            {
                const auto result = joint.GetDistance();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointDistance(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetDistance(value->min, value->max); })
                return joint.SetDistance(value->min, value->max).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointLength(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLength(); })
            {
                const auto result = joint.GetLength();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointLength(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLength(value->min, value->max); })
                return joint.SetLength(value->min, value->max).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointLimitsSpringSettings(uint32_t entity, int32_t type, JointSpringSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLimitsSpringSettings(); })
            {
                const auto result = joint.GetLimitsSpringSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointLimitsSpringSettings(uint32_t entity, int32_t type, const JointSpringSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLimitsSpringSettings(ToNative(*value)); })
                return joint.SetLimitsSpringSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointMaxFrictionTorque(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMaxFrictionTorque(); })
            {
                const auto result = joint.GetMaxFrictionTorque();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointMaxFrictionTorque(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMaxFrictionTorque(value); })
                return joint.SetMaxFrictionTorque(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointMaxFrictionForce(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMaxFrictionForce(); })
            {
                const auto result = joint.GetMaxFrictionForce();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointMaxFrictionForce(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMaxFrictionForce(value); })
                return joint.SetMaxFrictionForce(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorSettings(); })
            {
                const auto result = joint.GetMotorSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorSettings(ToNative(*value)); })
                return joint.SetMotorSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointSwingMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetSwingMotorSettings(); })
            {
                const auto result = joint.GetSwingMotorSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointSwingMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetSwingMotorSettings(ToNative(*value)); })
                return joint.SetSwingMotorSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTwistMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTwistMotorSettings(); })
            {
                const auto result = joint.GetTwistMotorSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTwistMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTwistMotorSettings(ToNative(*value)); })
                return joint.SetTwistMotorSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointHalfConeAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetHalfConeAngle(); })
            {
                const auto result = joint.GetHalfConeAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointHalfConeAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetHalfConeAngle(value); })
                return joint.SetHalfConeAngle(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointNormalHalfConeAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetNormalHalfConeAngle(); })
            {
                const auto result = joint.GetNormalHalfConeAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointNormalHalfConeAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetNormalHalfConeAngle(value); })
                return joint.SetNormalHalfConeAngle(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointPlaneHalfConeAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetPlaneHalfConeAngle(); })
            {
                const auto result = joint.GetPlaneHalfConeAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointPlaneHalfConeAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetPlaneHalfConeAngle(value); })
                return joint.SetPlaneHalfConeAngle(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTwistLimits(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTwistLimits(); })
            {
                const auto result = joint.GetTwistLimits();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTwistLimits(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTwistLimits(value->min, value->max); })
                return joint.SetTwistLimits(value->min, value->max).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTranslationLimits(uint32_t entity, int32_t type, JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTranslationLimits(); })
            {
                const auto result = joint.GetTranslationLimits();
                *value = {ToInterop(result.first), ToInterop(result.second)};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTranslationLimits(uint32_t entity, int32_t type, const JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTranslationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)); })
                return joint.SetTranslationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointRotationLimits(uint32_t entity, int32_t type, JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetRotationLimits(); })
            {
                const auto result = joint.GetRotationLimits();
                *value = {ToInterop(result.first), ToInterop(result.second)};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointRotationLimits(uint32_t entity, int32_t type, const JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetRotationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)); })
                return joint.SetRotationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointAxisLimitsSpringSettings(uint32_t entity, int32_t type, uint32_t axis, JointSpringSettings *value)
    {
        if (!value)
            return 0;
        if (axis >= 3)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLimitsSpringSettings(axis); })
            {
                const auto result = joint.GetLimitsSpringSettings(axis);
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointAxisLimitsSpringSettings(uint32_t entity, int32_t type, uint32_t axis, const JointSpringSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLimitsSpringSettings(axis, ToNative(*value)); })
                return joint.SetLimitsSpringSettings(axis, ToNative(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointMaxFriction(uint32_t entity, int32_t type, uint32_t axis, float *value)
    {
        if (!value)
            return 0;
        if (axis >= 6)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMaxFriction(axis); })
            {
                const auto result = joint.GetMaxFriction(axis);
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointMaxFriction(uint32_t entity, int32_t type, uint32_t axis, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMaxFriction(axis, value); })
                return joint.SetMaxFriction(axis, value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointAxisMotorSettings(uint32_t entity, int32_t type, uint32_t axis, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        if (axis >= 6)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorSettings(axis); })
            {
                const auto result = joint.GetMotorSettings(axis);
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointAxisMotorSettings(uint32_t entity, int32_t type, uint32_t axis, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorSettings(axis, ToNative(*value)); })
                return joint.SetMotorSettings(axis, ToNative(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointMotorState(uint32_t entity, int32_t type, int32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorState(); })
            {
                const auto result = joint.GetMotorState();
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointMotorState(uint32_t entity, int32_t type, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorState(static_cast<JPH::EMotorState>(value)); })
                return joint.SetMotorState(static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointSwingMotorState(uint32_t entity, int32_t type, int32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetSwingMotorState(); })
            {
                const auto result = joint.GetSwingMotorState();
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointSwingMotorState(uint32_t entity, int32_t type, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetSwingMotorState(static_cast<JPH::EMotorState>(value)); })
                return joint.SetSwingMotorState(static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTwistMotorState(uint32_t entity, int32_t type, int32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTwistMotorState(); })
            {
                const auto result = joint.GetTwistMotorState();
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTwistMotorState(uint32_t entity, int32_t type, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTwistMotorState(static_cast<JPH::EMotorState>(value)); })
                return joint.SetTwistMotorState(static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointAxisMotorState(uint32_t entity, int32_t type, uint32_t axis, int32_t *value)
    {
        if (!value)
            return 0;
        if (axis >= 6)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorState(axis); })
            {
                const auto result = joint.GetMotorState(axis);
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointAxisMotorState(uint32_t entity, int32_t type, uint32_t axis, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorState(axis, static_cast<JPH::EMotorState>(value)); })
                return joint.SetMotorState(axis, static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetAngle(); })
            {
                const auto result = joint.GetTargetAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetAngle(value); })
                return joint.SetTargetAngle(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetAngularVelocity(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetAngularVelocity(); })
            {
                const auto result = joint.GetTargetAngularVelocity();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetAngularVelocity(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetAngularVelocity(value); })
                return joint.SetTargetAngularVelocity(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetPosition(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetPosition(); })
            {
                const auto result = joint.GetTargetPosition();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetPosition(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetPosition(value); })
                return joint.SetTargetPosition(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetVelocity(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetVelocity(); })
            {
                const auto result = joint.GetTargetVelocity();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetVelocity(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetVelocity(value); })
                return joint.SetTargetVelocity(value).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetPositionCS(uint32_t entity, int32_t type, Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetPositionCS(); })
            {
                const auto result = joint.GetTargetPositionCS();
                *value = {result.GetX(), result.GetY(), result.GetZ()};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetPositionCS(uint32_t entity, int32_t type, const Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetPositionCS(ToJoltVec3(*value)); })
                return joint.SetTargetPositionCS(ToJoltVec3(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetVelocityCS(uint32_t entity, int32_t type, Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetVelocityCS(); })
            {
                const auto result = joint.GetTargetVelocityCS();
                *value = {result.GetX(), result.GetY(), result.GetZ()};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetVelocityCS(uint32_t entity, int32_t type, const Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetVelocityCS(ToJoltVec3(*value)); })
                return joint.SetTargetVelocityCS(ToJoltVec3(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetAngularVelocityCS(uint32_t entity, int32_t type, Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetAngularVelocityCS(); })
            {
                const auto result = joint.GetTargetAngularVelocityCS();
                *value = {result.GetX(), result.GetY(), result.GetZ()};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetAngularVelocityCS(uint32_t entity, int32_t type, const Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetAngularVelocityCS(ToJoltVec3(*value)); })
                return joint.SetTargetAngularVelocityCS(ToJoltVec3(*value)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL GetJointTargetOrientationCS(uint32_t entity, int32_t type, Quaternion<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetOrientationCS(); })
            {
                const auto result = joint.GetTargetOrientationCS();
                *value = {result.GetX(), result.GetY(), result.GetZ(), result.GetW()};
                return 1;
            }
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointTargetOrientationCS(uint32_t entity, int32_t type, const Quaternion<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetOrientationCS(JPH::Quat(value->x, value->y, value->z, value->w)); })
                return joint.SetTargetOrientationCS(JPH::Quat(value->x, value->y, value->z, value->w)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointBodies(uint32_t entity, int32_t type, const JointEntityPair *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetBodies(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)); }) return joint.SetBodies(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)).has_value();
            return 0; });
    }

    int32_t VKE_INTEROP_CDECL SetJointConstraints(uint32_t entity, int32_t type, const JointEntityPair *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetConstraints(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)); }) return joint.SetConstraints(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)).has_value();
            return 0; });
    }

}
