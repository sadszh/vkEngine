#ifndef INTEROP_PHYSICS_H
#define INTEROP_PHYSICS_H

#include <cstdint>
#include <interop/interop.hpp>
#include <interop/math.hpp>
#include <interop/native_reference.hpp>

namespace JPH
{
    class Shape;
    template <class T>
    class RefConst;
}

namespace vke_interop
{
    using ShapeReference = SharedReference<JPH::RefConst<JPH::Shape>>;

    struct CSharpPhysicsFunctions
    {
        void (*rebindRigidBody)(uint32_t, uint32_t) = nullptr;
    };

    struct RaycastHit
    {
        uint32_t Entity;
        uint32_t BodyID;
        uint32_t SubShapeID;
        Vector3<float> Point;
        Vector3<float> Normal;
        float Distance;
        float Fraction;
        int32_t IsSensor;
    };

    struct NativeSphereShape
    {
        float Radius;
    };

    struct NativeBoxShape
    {
        Vector3<float> HalfExtent;
    };

    struct NativeCapsuleShape
    {
        float HalfHeight;
        float Radius;
    };

    struct NativeCylinderShape
    {
        float HalfHeight;
        float Radius;
    };

    struct NativeTriangleShape
    {
        Vector3<float> V1;
        Vector3<float> V2;
        Vector3<float> V3;
    };

    struct NativePlaneShape
    {
        Vector3<float> Normal;
        float Constant;
    };

    struct NativeCompoundChild
    {
        const ShapeReference *Shape;
        Vector3<float> Position;
        Quaternion<float> Rotation;
    };

    struct CollidePointHit
    {
        uint32_t Entity;
        uint32_t BodyID;
        uint32_t SubShapeID;
        int32_t IsSensor;
    };

    struct CollideShapeHit
    {
        uint32_t Entity;
        uint32_t BodyID;
        uint32_t SubShapeID1;
        uint32_t SubShapeID2;
        Vector3<float> ContactPointOnShape;
        Vector3<float> ContactPointOnBody;
        Vector3<float> PenetrationAxis;
        float PenetrationDepth;
        int32_t IsSensor;
    };

    struct ShapeCastHit
    {
        uint32_t Entity;
        uint32_t BodyID;
        uint32_t SubShapeID1;
        uint32_t SubShapeID2;
        Vector3<float> ContactPointOnShape;
        Vector3<float> ContactPointOnBody;
        Vector3<float> PenetrationAxis;
        float PenetrationDepth;
        float Distance;
        float Fraction;
        int32_t IsBackFaceHit;
        int32_t IsSensor;
    };

    struct ContactEvent
    {
        int32_t Type;
        uint32_t Entity1;
        uint32_t Entity2;
        uint32_t BodyID1;
        uint32_t BodyID2;
        uint32_t SubShapeID1;
        uint32_t SubShapeID2;
        Vector3<float> Point1;
        Vector3<float> Point2;
        Vector3<float> Normal;
        float PenetrationDepth;
        int32_t IsSensor;
    };

    struct JointEntityPair
    {
        uint32_t first, second;
    };
    struct JointLimits
    {
        float min, max;
    };
    struct JointVectorLimits
    {
        Vector3<float> min, max;
    };

    struct JointInfo
    {
        int32_t type, enabled, loaded;
        uint32_t body1, body2, joint1, joint2;
    };

    struct JointCommonSettings
    {
        int32_t enabled;
        uint32_t constraintPriority, numVelocityStepsOverride, numPositionStepsOverride;
        float drawConstraintSize;
        uint64_t userData;
    };
    struct JointSpringSettings
    {
        int32_t mode;
        float frequency, damping;
    };
    struct JointMotorSettings
    {
        JointSpringSettings springSettings;
        float minForceLimit, maxForceLimit, minTorqueLimit, maxTorqueLimit;
    };
    struct FixedJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> point1;
        Vector3<float> axisX1;
        Vector3<float> axisY1;
        Vector3<double> point2;
        Vector3<float> axisX2;
        Vector3<float> axisY2;
    };
    struct PointJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> point1;
        Vector3<double> point2;
    };
    struct HingeJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> point1;
        Vector3<float> hingeAxis1;
        Vector3<float> normalAxis1;
        Vector3<double> point2;
        Vector3<float> hingeAxis2;
        Vector3<float> normalAxis2;
        float limitsMin;
        float limitsMax;
        JointSpringSettings limitsSpringSettings;
        float maxFrictionTorque;
        JointMotorSettings motorSettings;
    };
    struct SliderJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> point1;
        Vector3<float> sliderAxis1;
        Vector3<float> normalAxis1;
        Vector3<double> point2;
        Vector3<float> sliderAxis2;
        Vector3<float> normalAxis2;
        float limitsMin;
        float limitsMax;
        JointSpringSettings limitsSpringSettings;
        float maxFrictionForce;
        JointMotorSettings motorSettings;
    };
    struct DistanceJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> point1;
        Vector3<double> point2;
        float minDistance;
        float maxDistance;
        JointSpringSettings limitsSpringSettings;
    };
    struct ConeJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> point1;
        Vector3<float> twistAxis1;
        Vector3<double> point2;
        Vector3<float> twistAxis2;
        float halfConeAngle;
    };
    struct SwingTwistJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> position1;
        Vector3<float> twistAxis1;
        Vector3<float> planeAxis1;
        Vector3<double> position2;
        Vector3<float> twistAxis2;
        Vector3<float> planeAxis2;
        int32_t swingType;
        float normalHalfConeAngle;
        float planeHalfConeAngle;
        float twistMinAngle;
        float twistMaxAngle;
        float maxFrictionTorque;
        JointMotorSettings swingMotorSettings;
        JointMotorSettings twistMotorSettings;
    };
    struct SixDOFJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> position1;
        Vector3<float> axisX1;
        Vector3<float> axisY1;
        Vector3<double> position2;
        Vector3<float> axisX2;
        Vector3<float> axisY2;
        float maxFriction[6];
        int32_t swingType;
        float limitMin[6];
        float limitMax[6];
        JointSpringSettings limitsSpringSettings[3];
        JointMotorSettings motorSettings[6];
    };
    struct GearJointSettings
    {
        uint32_t body1, body2;
        uint32_t joint1, joint2;
        JointCommonSettings common;
        Vector3<float> hingeAxis1;
        Vector3<float> hingeAxis2;
        float ratio;
    };
    struct RackAndPinionJointSettings
    {
        uint32_t body1, body2;
        uint32_t joint1, joint2;
        JointCommonSettings common;
        Vector3<float> hingeAxis;
        Vector3<float> sliderAxis;
        float ratio;
    };
    struct PulleyJointSettings
    {
        uint32_t body1, body2;
        JointCommonSettings common;
        Vector3<double> bodyPoint1;
        Vector3<double> fixedPoint1;
        Vector3<double> bodyPoint2;
        Vector3<double> fixedPoint2;
        float ratio;
        float minLength;
        float maxLength;
    };

    struct JointMotor
    {
        int32_t states[6];
        Vector3<float> targetPosition;
        Quaternion<float> targetOrientation;
        Vector3<float> targetVelocity;
        Vector3<float> targetAngularVelocity;
    };

    using GetRigidBodyBodyIDFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using GetSensorBodyIDFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using ActivateBodyFn = void(VKE_INTEROP_CDECL *)(uint32_t);
    using DeactivateBodyFn = void(VKE_INTEROP_CDECL *)(uint32_t);
    using IsBodyActiveFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using SetBodyObjectLayerFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using GetBodyObjectLayerFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using SetBodyRestitutionFn = void(VKE_INTEROP_CDECL *)(uint32_t, float);
    using GetBodyRestitutionFn = float(VKE_INTEROP_CDECL *)(uint32_t);
    using SetBodyFrictionFn = void(VKE_INTEROP_CDECL *)(uint32_t, float);
    using GetBodyFrictionFn = float(VKE_INTEROP_CDECL *)(uint32_t);
    using SetBodyGravityFactorFn = void(VKE_INTEROP_CDECL *)(uint32_t, float);
    using GetBodyGravityFactorFn = float(VKE_INTEROP_CDECL *)(uint32_t);
    using GetBodyCenterOfMassPositionFn = void(VKE_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using MoveKinematicBodyFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Quaternion<float> *, float);
    using SetBodyLinearAndAngularVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *);
    using GetBodyLinearAndAngularVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, Vector3<float> *, Vector3<float> *);
    using SetBodyLinearVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using GetBodyLinearVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using AddBodyLinearVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using AddBodyLinearAndAngularVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *);
    using SetBodyAngularVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using GetBodyAngularVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using GetBodyPointVelocityFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, Vector3<float> *);
    using AddBodyForceFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, int32_t);
    using AddBodyForceAtPointFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, int32_t);
    using AddBodyTorqueFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, int32_t);
    using AddBodyForceAndTorqueFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, int32_t);
    using AddBodyImpulseFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using AddBodyImpulseAtPointFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *);
    using AddBodyAngularImpulseFn = void(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using ApplyBodyBuoyancyImpulseFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, const Vector3<float> *, const Vector3<float> *, float, float, float, const Vector3<float> *, const Vector3<float> *, float);
    using SetBodyMotionTypeFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t);
    using GetBodyMotionTypeFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using SetBodyMotionQualityFn = void(VKE_INTEROP_CDECL *)(uint32_t, int32_t);
    using GetBodyMotionQualityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using GetPhysicsObjectLayerCountFn = uint32_t(VKE_INTEROP_CDECL *)();
    using GetPhysicsBroadPhaseLayerCountFn = uint32_t(VKE_INTEROP_CDECL *)();
    using GetPhysicsObjectLayerBroadPhaseLayerFn = uint32_t(VKE_INTEROP_CDECL *)(uint32_t);
    using SetPhysicsObjectLayerCollisionFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, int32_t);
    using GetPhysicsObjectLayerCollisionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using SetPhysicsObjectVsBroadPhaseLayerCollisionFn = void(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, int32_t);
    using GetPhysicsObjectVsBroadPhaseLayerCollisionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t);
    using GetPhysicsContactEventCountFn = uint32_t(VKE_INTEROP_CDECL *)();
    using GetPhysicsContactEventsFn = uint32_t(VKE_INTEROP_CDECL *)(ContactEvent *, uint32_t);
    using GetMouseRayFn = int32_t(VKE_INTEROP_CDECL *)(Vector3<float> *, Vector3<float> *);
    using PhysicsRaycastFn = int32_t(VKE_INTEROP_CDECL *)(const Vector3<float> *, const Vector3<float> *, float, uint32_t, uint32_t, uint32_t, int32_t, RaycastHit *);
    using PhysicsRaycastAllFn = uint32_t(VKE_INTEROP_CDECL *)(const Vector3<float> *, const Vector3<float> *, float, uint32_t, uint32_t, uint32_t, int32_t, RaycastHit *, uint32_t);
    using PhysicsCollidePointFn = uint32_t(VKE_INTEROP_CDECL *)(const Vector3<float> *, uint32_t, uint32_t, uint32_t, int32_t, CollidePointHit *, uint32_t);
    using CreatePhysicsShapeFn = ShapeReference *(VKE_INTEROP_CDECL *)(int32_t, const void *);
    using GetSphereRadiusFn = float(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetBoxHalfExtentFn = void(VKE_INTEROP_CDECL *)(const ShapeReference *, Vector3<float> *);
    using GetCapsuleHalfHeightFn = float(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetCapsuleRadiusFn = float(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetCylinderHalfHeightFn = float(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetCylinderRadiusFn = float(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetTriangleVertex1Fn = void(VKE_INTEROP_CDECL *)(const ShapeReference *, Vector3<float> *);
    using GetTriangleVertex2Fn = void(VKE_INTEROP_CDECL *)(const ShapeReference *, Vector3<float> *);
    using GetTriangleVertex3Fn = void(VKE_INTEROP_CDECL *)(const ShapeReference *, Vector3<float> *);
    using GetPlaneNormalFn = void(VKE_INTEROP_CDECL *)(const ShapeReference *, Vector3<float> *);
    using CreateCompoundShapeFn = ShapeReference *(VKE_INTEROP_CDECL *)(const NativeCompoundChild *, uint32_t);
    using GetCompoundChildCountFn = uint32_t(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetCompoundChildFn = ShapeReference *(VKE_INTEROP_CDECL *)(const ShapeReference *, uint32_t, Vector3<float> *, Quaternion<float> *, int32_t *);
    using GetPlaneConstantFn = float(VKE_INTEROP_CDECL *)(const ShapeReference *);
    using GetBodyShapeFn = ShapeReference *(VKE_INTEROP_CDECL *)(uint32_t, int32_t *);
    using SetRigidBodyShapeFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, uint32_t, const ShapeReference *);
    using PhysicsCollideShapeFn = uint32_t(VKE_INTEROP_CDECL *)(const ShapeReference *, const Vector3<float> *, const Quaternion<float> *, const Vector3<float> *, uint32_t, uint32_t, uint32_t, int32_t, CollideShapeHit *, uint32_t);
    using PhysicsCastShapeFn = uint32_t(VKE_INTEROP_CDECL *)(const ShapeReference *, const Vector3<float> *, const Quaternion<float> *, const Vector3<float> *, const Vector3<float> *, float, uint32_t, uint32_t, uint32_t, int32_t, ShapeCastHit *, uint32_t);
    using GetJointInfoFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointInfo *);
    using SetJointEnabledFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t);
    using GetJointMotorFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointMotor *);
    using SetJointMotorFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointMotor *);

    using GetJointSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, void *);
    using ConfigureJointFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const void *);

    using GetJointConstraintPriorityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t *);
    using SetJointConstraintPriorityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t);
    using GetJointNumVelocityStepsOverrideFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t *);
    using SetJointNumVelocityStepsOverrideFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t);
    using GetJointNumPositionStepsOverrideFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t *);
    using SetJointNumPositionStepsOverrideFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t);
    using GetJointDrawConstraintSizeFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointDrawConstraintSizeFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointUserDataFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint64_t *);
    using SetJointUserDataFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint64_t);
    using GetJointPoint1Fn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Vector3<double> *);
    using SetJointPoint1Fn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Vector3<double> *);
    using GetJointPoint2Fn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Vector3<double> *);
    using SetJointPoint2Fn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Vector3<double> *);
    using GetJointLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointLimits *);
    using SetJointLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointLimits *);
    using GetJointDistanceFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointLimits *);
    using SetJointDistanceFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointLimits *);
    using GetJointLengthFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointLimits *);
    using SetJointLengthFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointLimits *);
    using GetJointLimitsSpringSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointSpringSettings *);
    using SetJointLimitsSpringSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointSpringSettings *);
    using GetJointMaxFrictionTorqueFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointMaxFrictionTorqueFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointMaxFrictionForceFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointMaxFrictionForceFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointMotorSettings *);
    using SetJointMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointMotorSettings *);
    using GetJointSwingMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointMotorSettings *);
    using SetJointSwingMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointMotorSettings *);
    using GetJointTwistMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointMotorSettings *);
    using SetJointTwistMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointMotorSettings *);
    using GetJointHalfConeAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointHalfConeAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointNormalHalfConeAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointNormalHalfConeAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointPlaneHalfConeAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointPlaneHalfConeAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointTwistLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointLimits *);
    using SetJointTwistLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointLimits *);
    using GetJointTranslationLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointVectorLimits *);
    using SetJointTranslationLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointVectorLimits *);
    using GetJointRotationLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, JointVectorLimits *);
    using SetJointRotationLimitsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointVectorLimits *);
    using GetJointAxisLimitsSpringSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, JointSpringSettings *);
    using SetJointAxisLimitsSpringSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, const JointSpringSettings *);
    using GetJointMaxFrictionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, float *);
    using SetJointMaxFrictionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, float);
    using GetJointAxisMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, JointMotorSettings *);
    using SetJointAxisMotorSettingsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, const JointMotorSettings *);
    using GetJointMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t *);
    using SetJointMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t);
    using GetJointSwingMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t *);
    using SetJointSwingMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t);
    using GetJointTwistMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t *);
    using SetJointTwistMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, int32_t);
    using GetJointAxisMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, int32_t *);
    using SetJointAxisMotorStateFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, uint32_t, int32_t);
    using GetJointTargetAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointTargetAngleFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointTargetAngularVelocityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointTargetAngularVelocityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointTargetPositionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointTargetPositionFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointTargetVelocityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float *);
    using SetJointTargetVelocityFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, float);
    using GetJointTargetPositionCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Vector3<float> *);
    using SetJointTargetPositionCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Vector3<float> *);
    using GetJointTargetVelocityCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Vector3<float> *);
    using SetJointTargetVelocityCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Vector3<float> *);
    using GetJointTargetAngularVelocityCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Vector3<float> *);
    using SetJointTargetAngularVelocityCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Vector3<float> *);
    using GetJointTargetOrientationCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, Quaternion<float> *);
    using SetJointTargetOrientationCSFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const Quaternion<float> *);

    using SetJointBodiesFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointEntityPair *);
    using SetJointConstraintsFn = int32_t(VKE_INTEROP_CDECL *)(uint32_t, int32_t, const JointEntityPair *);
    uint32_t VKE_INTEROP_CDECL GetRigidBodyBodyID(uint32_t entity);
    uint32_t VKE_INTEROP_CDECL GetSensorBodyID(uint32_t entity);
    void VKE_INTEROP_CDECL ActivateBody(uint32_t bodyID);
    void VKE_INTEROP_CDECL DeactivateBody(uint32_t bodyID);
    int32_t VKE_INTEROP_CDECL IsBodyActive(uint32_t bodyID);
    void VKE_INTEROP_CDECL SetBodyObjectLayer(uint32_t bodyID, uint32_t objectLayer);
    uint32_t VKE_INTEROP_CDECL GetBodyObjectLayer(uint32_t bodyID);
    void VKE_INTEROP_CDECL SetBodyRestitution(uint32_t bodyID, float restitution);
    float VKE_INTEROP_CDECL GetBodyRestitution(uint32_t bodyID);
    void VKE_INTEROP_CDECL SetBodyFriction(uint32_t bodyID, float friction);
    float VKE_INTEROP_CDECL GetBodyFriction(uint32_t bodyID);
    void VKE_INTEROP_CDECL SetBodyGravityFactor(uint32_t bodyID, float gravityFactor);
    float VKE_INTEROP_CDECL GetBodyGravityFactor(uint32_t bodyID);
    void VKE_INTEROP_CDECL GetBodyCenterOfMassPosition(uint32_t bodyID, Vector3<float> *position);
    void VKE_INTEROP_CDECL MoveKinematicBody(uint32_t bodyID, const Vector3<float> *targetPosition, const Quaternion<float> *targetRotation, float deltaTime);
    void VKE_INTEROP_CDECL SetBodyLinearAndAngularVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity, const Vector3<float> *angularVelocity);
    void VKE_INTEROP_CDECL GetBodyLinearAndAngularVelocity(uint32_t bodyID, Vector3<float> *linearVelocity, Vector3<float> *angularVelocity);
    void VKE_INTEROP_CDECL SetBodyLinearVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity);
    void VKE_INTEROP_CDECL GetBodyLinearVelocity(uint32_t bodyID, Vector3<float> *linearVelocity);
    void VKE_INTEROP_CDECL AddBodyLinearVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity);
    void VKE_INTEROP_CDECL AddBodyLinearAndAngularVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity, const Vector3<float> *angularVelocity);
    void VKE_INTEROP_CDECL SetBodyAngularVelocity(uint32_t bodyID, const Vector3<float> *angularVelocity);
    void VKE_INTEROP_CDECL GetBodyAngularVelocity(uint32_t bodyID, Vector3<float> *angularVelocity);
    void VKE_INTEROP_CDECL GetBodyPointVelocity(uint32_t bodyID, const Vector3<float> *point, Vector3<float> *velocity);
    void VKE_INTEROP_CDECL AddBodyForce(uint32_t bodyID, const Vector3<float> *force, int32_t activation);
    void VKE_INTEROP_CDECL AddBodyForceAtPoint(uint32_t bodyID, const Vector3<float> *force, const Vector3<float> *point, int32_t activation);
    void VKE_INTEROP_CDECL AddBodyTorque(uint32_t bodyID, const Vector3<float> *torque, int32_t activation);
    void VKE_INTEROP_CDECL AddBodyForceAndTorque(uint32_t bodyID, const Vector3<float> *force, const Vector3<float> *torque, int32_t activation);
    void VKE_INTEROP_CDECL AddBodyImpulse(uint32_t bodyID, const Vector3<float> *impulse);
    void VKE_INTEROP_CDECL AddBodyImpulseAtPoint(uint32_t bodyID, const Vector3<float> *impulse, const Vector3<float> *point);
    void VKE_INTEROP_CDECL AddBodyAngularImpulse(uint32_t bodyID, const Vector3<float> *angularImpulse);
    int32_t VKE_INTEROP_CDECL ApplyBodyBuoyancyImpulse(uint32_t bodyID, const Vector3<float> *surfacePosition, const Vector3<float> *surfaceNormal, float buoyancy, float linearDrag, float angularDrag, const Vector3<float> *fluidVelocity, const Vector3<float> *gravity, float deltaTime);
    int32_t VKE_INTEROP_CDECL SetBodyMotionType(uint32_t bodyID, int32_t motionType, int32_t activation);
    int32_t VKE_INTEROP_CDECL GetBodyMotionType(uint32_t bodyID);
    void VKE_INTEROP_CDECL SetBodyMotionQuality(uint32_t bodyID, int32_t motionQuality);
    int32_t VKE_INTEROP_CDECL GetBodyMotionQuality(uint32_t bodyID);
    uint32_t VKE_INTEROP_CDECL GetPhysicsObjectLayerCount();
    uint32_t VKE_INTEROP_CDECL GetPhysicsBroadPhaseLayerCount();
    uint32_t VKE_INTEROP_CDECL GetPhysicsObjectLayerBroadPhaseLayer(uint32_t objectLayer);
    void VKE_INTEROP_CDECL SetPhysicsObjectLayerCollision(uint32_t layer1, uint32_t layer2, int32_t shouldCollide);
    int32_t VKE_INTEROP_CDECL GetPhysicsObjectLayerCollision(uint32_t layer1, uint32_t layer2);
    void VKE_INTEROP_CDECL SetPhysicsObjectVsBroadPhaseLayerCollision(uint32_t objectLayer, uint32_t broadPhaseLayer, int32_t shouldCollide);
    int32_t VKE_INTEROP_CDECL GetPhysicsObjectVsBroadPhaseLayerCollision(uint32_t objectLayer, uint32_t broadPhaseLayer);
    uint32_t VKE_INTEROP_CDECL GetPhysicsContactEventCount();
    uint32_t VKE_INTEROP_CDECL GetPhysicsContactEvents(ContactEvent *events, uint32_t maxEvents);
    int32_t VKE_INTEROP_CDECL GetMouseRay(Vector3<float> *origin, Vector3<float> *direction);
    int32_t VKE_INTEROP_CDECL PhysicsRaycast(const Vector3<float> *origin, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, RaycastHit *hit);
    uint32_t VKE_INTEROP_CDECL PhysicsRaycastAll(const Vector3<float> *origin, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, RaycastHit *hits, uint32_t maxHits);
    uint32_t VKE_INTEROP_CDECL PhysicsCollidePoint(const Vector3<float> *point, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, CollidePointHit *hits, uint32_t maxHits);
    ShapeReference *VKE_INTEROP_CDECL CreatePhysicsShape(int32_t shapeType, const void *parameters);
    float VKE_INTEROP_CDECL GetSphereRadius(const ShapeReference *reference);
    void VKE_INTEROP_CDECL GetBoxHalfExtent(const ShapeReference *reference, Vector3<float> *value);
    float VKE_INTEROP_CDECL GetCapsuleHalfHeight(const ShapeReference *reference);
    float VKE_INTEROP_CDECL GetCapsuleRadius(const ShapeReference *reference);
    float VKE_INTEROP_CDECL GetCylinderHalfHeight(const ShapeReference *reference);
    float VKE_INTEROP_CDECL GetCylinderRadius(const ShapeReference *reference);
    void VKE_INTEROP_CDECL GetTriangleVertex1(const ShapeReference *reference, Vector3<float> *value);
    void VKE_INTEROP_CDECL GetTriangleVertex2(const ShapeReference *reference, Vector3<float> *value);
    void VKE_INTEROP_CDECL GetTriangleVertex3(const ShapeReference *reference, Vector3<float> *value);
    void VKE_INTEROP_CDECL GetPlaneNormal(const ShapeReference *reference, Vector3<float> *value);
    ShapeReference *VKE_INTEROP_CDECL CreateCompoundShape(const NativeCompoundChild *children, uint32_t count);
    uint32_t VKE_INTEROP_CDECL GetCompoundChildCount(const ShapeReference *reference);
    ShapeReference *VKE_INTEROP_CDECL GetCompoundChild(const ShapeReference *reference, uint32_t index, Vector3<float> *position, Quaternion<float> *rotation, int32_t *type);
    float VKE_INTEROP_CDECL GetPlaneConstant(const ShapeReference *reference);
    ShapeReference *VKE_INTEROP_CDECL GetBodyShape(uint32_t bodyID, int32_t *shapeType);
    int32_t VKE_INTEROP_CDECL SetRigidBodyShape(uint32_t entity, uint32_t bodyID, const ShapeReference *shape);
    uint32_t VKE_INTEROP_CDECL PhysicsCollideShape(const ShapeReference *shape, const Vector3<float> *position, const Quaternion<float> *rotation, const Vector3<float> *scale, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, CollideShapeHit *hits, uint32_t maxHits);
    uint32_t VKE_INTEROP_CDECL PhysicsCastShape(const ShapeReference *shape, const Vector3<float> *position, const Quaternion<float> *rotation, const Vector3<float> *scale, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, ShapeCastHit *hits, uint32_t maxHits);
    int32_t VKE_INTEROP_CDECL GetJointInfo(uint32_t entity, int32_t type, JointInfo *info);
    int32_t VKE_INTEROP_CDECL SetJointEnabled(uint32_t entity, int32_t type, int32_t enabled);
    int32_t VKE_INTEROP_CDECL GetJointMotor(uint32_t entity, int32_t type, JointMotor *motor);
    int32_t VKE_INTEROP_CDECL SetJointMotor(uint32_t entity, int32_t type, const JointMotor *motor);
    int32_t VKE_INTEROP_CDECL GetJointSettings(uint32_t entity, int32_t type, void *settings);
    int32_t VKE_INTEROP_CDECL ConfigureJoint(uint32_t entity, int32_t type, const void *settings);
    int32_t VKE_INTEROP_CDECL GetJointConstraintPriority(uint32_t entity, int32_t type, uint32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointConstraintPriority(uint32_t entity, int32_t type, uint32_t value);
    int32_t VKE_INTEROP_CDECL GetJointNumVelocityStepsOverride(uint32_t entity, int32_t type, uint32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointNumVelocityStepsOverride(uint32_t entity, int32_t type, uint32_t value);
    int32_t VKE_INTEROP_CDECL GetJointNumPositionStepsOverride(uint32_t entity, int32_t type, uint32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointNumPositionStepsOverride(uint32_t entity, int32_t type, uint32_t value);
    int32_t VKE_INTEROP_CDECL GetJointDrawConstraintSize(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointDrawConstraintSize(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointUserData(uint32_t entity, int32_t type, uint64_t *value);
    int32_t VKE_INTEROP_CDECL SetJointUserData(uint32_t entity, int32_t type, uint64_t value);
    int32_t VKE_INTEROP_CDECL GetJointPoint1(uint32_t entity, int32_t type, Vector3<double> *value);
    int32_t VKE_INTEROP_CDECL SetJointPoint1(uint32_t entity, int32_t type, const Vector3<double> *value);
    int32_t VKE_INTEROP_CDECL GetJointPoint2(uint32_t entity, int32_t type, Vector3<double> *value);
    int32_t VKE_INTEROP_CDECL SetJointPoint2(uint32_t entity, int32_t type, const Vector3<double> *value);
    int32_t VKE_INTEROP_CDECL GetJointLimits(uint32_t entity, int32_t type, JointLimits *value);
    int32_t VKE_INTEROP_CDECL SetJointLimits(uint32_t entity, int32_t type, const JointLimits *value);
    int32_t VKE_INTEROP_CDECL GetJointDistance(uint32_t entity, int32_t type, JointLimits *value);
    int32_t VKE_INTEROP_CDECL SetJointDistance(uint32_t entity, int32_t type, const JointLimits *value);
    int32_t VKE_INTEROP_CDECL GetJointLength(uint32_t entity, int32_t type, JointLimits *value);
    int32_t VKE_INTEROP_CDECL SetJointLength(uint32_t entity, int32_t type, const JointLimits *value);
    int32_t VKE_INTEROP_CDECL GetJointLimitsSpringSettings(uint32_t entity, int32_t type, JointSpringSettings *value);
    int32_t VKE_INTEROP_CDECL SetJointLimitsSpringSettings(uint32_t entity, int32_t type, const JointSpringSettings *value);
    int32_t VKE_INTEROP_CDECL GetJointMaxFrictionTorque(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointMaxFrictionTorque(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointMaxFrictionForce(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointMaxFrictionForce(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL SetJointMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL GetJointSwingMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL SetJointSwingMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL GetJointTwistMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL SetJointTwistMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL GetJointHalfConeAngle(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointHalfConeAngle(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointNormalHalfConeAngle(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointNormalHalfConeAngle(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointPlaneHalfConeAngle(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointPlaneHalfConeAngle(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointTwistLimits(uint32_t entity, int32_t type, JointLimits *value);
    int32_t VKE_INTEROP_CDECL SetJointTwistLimits(uint32_t entity, int32_t type, const JointLimits *value);
    int32_t VKE_INTEROP_CDECL GetJointTranslationLimits(uint32_t entity, int32_t type, JointVectorLimits *value);
    int32_t VKE_INTEROP_CDECL SetJointTranslationLimits(uint32_t entity, int32_t type, const JointVectorLimits *value);
    int32_t VKE_INTEROP_CDECL GetJointRotationLimits(uint32_t entity, int32_t type, JointVectorLimits *value);
    int32_t VKE_INTEROP_CDECL SetJointRotationLimits(uint32_t entity, int32_t type, const JointVectorLimits *value);
    int32_t VKE_INTEROP_CDECL GetJointAxisLimitsSpringSettings(uint32_t entity, int32_t type, uint32_t axis, JointSpringSettings *value);
    int32_t VKE_INTEROP_CDECL SetJointAxisLimitsSpringSettings(uint32_t entity, int32_t type, uint32_t axis, const JointSpringSettings *value);
    int32_t VKE_INTEROP_CDECL GetJointMaxFriction(uint32_t entity, int32_t type, uint32_t axis, float *value);
    int32_t VKE_INTEROP_CDECL SetJointMaxFriction(uint32_t entity, int32_t type, uint32_t axis, float value);
    int32_t VKE_INTEROP_CDECL GetJointAxisMotorSettings(uint32_t entity, int32_t type, uint32_t axis, JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL SetJointAxisMotorSettings(uint32_t entity, int32_t type, uint32_t axis, const JointMotorSettings *value);
    int32_t VKE_INTEROP_CDECL GetJointMotorState(uint32_t entity, int32_t type, int32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointMotorState(uint32_t entity, int32_t type, int32_t value);
    int32_t VKE_INTEROP_CDECL GetJointSwingMotorState(uint32_t entity, int32_t type, int32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointSwingMotorState(uint32_t entity, int32_t type, int32_t value);
    int32_t VKE_INTEROP_CDECL GetJointTwistMotorState(uint32_t entity, int32_t type, int32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointTwistMotorState(uint32_t entity, int32_t type, int32_t value);
    int32_t VKE_INTEROP_CDECL GetJointAxisMotorState(uint32_t entity, int32_t type, uint32_t axis, int32_t *value);
    int32_t VKE_INTEROP_CDECL SetJointAxisMotorState(uint32_t entity, int32_t type, uint32_t axis, int32_t value);
    int32_t VKE_INTEROP_CDECL GetJointTargetAngle(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetAngle(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointTargetAngularVelocity(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetAngularVelocity(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointTargetPosition(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetPosition(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointTargetVelocity(uint32_t entity, int32_t type, float *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetVelocity(uint32_t entity, int32_t type, float value);
    int32_t VKE_INTEROP_CDECL GetJointTargetPositionCS(uint32_t entity, int32_t type, Vector3<float> *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetPositionCS(uint32_t entity, int32_t type, const Vector3<float> *value);
    int32_t VKE_INTEROP_CDECL GetJointTargetVelocityCS(uint32_t entity, int32_t type, Vector3<float> *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetVelocityCS(uint32_t entity, int32_t type, const Vector3<float> *value);
    int32_t VKE_INTEROP_CDECL GetJointTargetAngularVelocityCS(uint32_t entity, int32_t type, Vector3<float> *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetAngularVelocityCS(uint32_t entity, int32_t type, const Vector3<float> *value);
    int32_t VKE_INTEROP_CDECL GetJointTargetOrientationCS(uint32_t entity, int32_t type, Quaternion<float> *value);
    int32_t VKE_INTEROP_CDECL SetJointTargetOrientationCS(uint32_t entity, int32_t type, const Quaternion<float> *value);

    int32_t VKE_INTEROP_CDECL SetJointBodies(uint32_t entity, int32_t type, const JointEntityPair *value);
    int32_t VKE_INTEROP_CDECL SetJointConstraints(uint32_t entity, int32_t type, const JointEntityPair *value);
}

#endif
