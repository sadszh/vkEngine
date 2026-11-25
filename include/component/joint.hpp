#ifndef JOINT_H
#define JOINT_H

#include <Jolt/Jolt.h>
#include <json_validation.hpp>
#include <component/transform.hpp>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/GearConstraint.h>
#include <Jolt/Physics/Constraints/RackAndPinionConstraint.h>
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include <component.hpp>
#include <tuple>

namespace vke_physics
{
    class PhysicsManager;
}

namespace vke_component
{
    struct JointCommonSettings
    {
        bool mEnabled = true;
        uint32_t mConstraintPriority = 0;
        uint32_t mNumVelocityStepsOverride = 0;
        uint32_t mNumPositionStepsOverride = 0;
        float mDrawConstraintSize = 1.0f;
        uint64_t mUserData = 0;
        void FillSettings(JPH::ConstraintSettings &s) const
        {
            s.mEnabled = mEnabled;
            s.mConstraintPriority = mConstraintPriority;
            s.mNumVelocityStepsOverride = mNumVelocityStepsOverride;
            s.mNumPositionStepsOverride = mNumPositionStepsOverride;
            s.mDrawConstraintSize = mDrawConstraintSize;
            s.mUserData = mUserData;
        }
    };

    struct FixedJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::FixedJoint;
        static constexpr const char *Name = "fixedJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::FixedConstraint;
        using NativeSettings = JPH::FixedConstraintSettings;
        JPH::RVec3 mPoint1 = JPH::RVec3::sZero();
        JPH::Vec3 mAxisX1 = JPH::Vec3::sAxisX();
        JPH::Vec3 mAxisY1 = JPH::Vec3::sAxisY();
        JPH::RVec3 mPoint2 = JPH::RVec3::sZero();
        JPH::Vec3 mAxisX2 = JPH::Vec3::sAxisX();
        JPH::Vec3 mAxisY2 = JPH::Vec3::sAxisY();
        void FillSettings(JPH::FixedConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPoint1 = mPoint1;
            s.mAxisX1 = mAxisX1;
            s.mAxisY1 = mAxisY1;
            s.mPoint2 = mPoint2;
            s.mAxisX2 = mAxisX2;
            s.mAxisY2 = mAxisY2;
        }
    };

    struct PointJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::PointJoint;
        static constexpr const char *Name = "pointJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::PointConstraint;
        using NativeSettings = JPH::PointConstraintSettings;
        JPH::RVec3 mPoint1 = JPH::RVec3::sZero();
        JPH::RVec3 mPoint2 = JPH::RVec3::sZero();
        void FillSettings(JPH::PointConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPoint1 = mPoint1;
            s.mPoint2 = mPoint2;
        }
    };

    struct HingeJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::HingeJoint;
        static constexpr const char *Name = "hingeJoint";
        static constexpr bool HasMotor = true;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::HingeConstraint;
        using NativeSettings = JPH::HingeConstraintSettings;
        JPH::RVec3 mPoint1 = JPH::RVec3::sZero();
        JPH::Vec3 mHingeAxis1 = JPH::Vec3::sAxisY();
        JPH::Vec3 mNormalAxis1 = JPH::Vec3::sAxisX();
        JPH::RVec3 mPoint2 = JPH::RVec3::sZero();
        JPH::Vec3 mHingeAxis2 = JPH::Vec3::sAxisY();
        JPH::Vec3 mNormalAxis2 = JPH::Vec3::sAxisX();
        float mLimitsMin = -JPH::JPH_PI;
        float mLimitsMax = JPH::JPH_PI;
        JPH::SpringSettings mLimitsSpringSettings;
        float mMaxFrictionTorque = 0.0f;
        JPH::MotorSettings mMotorSettings;
        void FillSettings(JPH::HingeConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPoint1 = mPoint1;
            s.mHingeAxis1 = mHingeAxis1;
            s.mNormalAxis1 = mNormalAxis1;
            s.mPoint2 = mPoint2;
            s.mHingeAxis2 = mHingeAxis2;
            s.mNormalAxis2 = mNormalAxis2;
            s.mLimitsMin = mLimitsMin;
            s.mLimitsMax = mLimitsMax;
            s.mLimitsSpringSettings = mLimitsSpringSettings;
            s.mMaxFrictionTorque = mMaxFrictionTorque;
            s.mMotorSettings = mMotorSettings;
        }
    };

    struct SliderJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::SliderJoint;
        static constexpr const char *Name = "sliderJoint";
        static constexpr bool HasMotor = true;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::SliderConstraint;
        using NativeSettings = JPH::SliderConstraintSettings;
        JPH::RVec3 mPoint1 = JPH::RVec3::sZero();
        JPH::Vec3 mSliderAxis1 = JPH::Vec3::sAxisX();
        JPH::Vec3 mNormalAxis1 = JPH::Vec3::sAxisY();
        JPH::RVec3 mPoint2 = JPH::RVec3::sZero();
        JPH::Vec3 mSliderAxis2 = JPH::Vec3::sAxisX();
        JPH::Vec3 mNormalAxis2 = JPH::Vec3::sAxisY();
        float mLimitsMin = -FLT_MAX;
        float mLimitsMax = FLT_MAX;
        JPH::SpringSettings mLimitsSpringSettings;
        float mMaxFrictionForce = 0.0f;
        JPH::MotorSettings mMotorSettings;
        void FillSettings(JPH::SliderConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPoint1 = mPoint1;
            s.mSliderAxis1 = mSliderAxis1;
            s.mNormalAxis1 = mNormalAxis1;
            s.mPoint2 = mPoint2;
            s.mSliderAxis2 = mSliderAxis2;
            s.mNormalAxis2 = mNormalAxis2;
            s.mLimitsMin = mLimitsMin;
            s.mLimitsMax = mLimitsMax;
            s.mLimitsSpringSettings = mLimitsSpringSettings;
            s.mMaxFrictionForce = mMaxFrictionForce;
            s.mMotorSettings = mMotorSettings;
        }
    };

    struct DistanceJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::DistanceJoint;
        static constexpr const char *Name = "distanceJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::DistanceConstraint;
        using NativeSettings = JPH::DistanceConstraintSettings;
        JPH::RVec3 mPoint1 = JPH::RVec3::sZero();
        JPH::RVec3 mPoint2 = JPH::RVec3::sZero();
        float mMinDistance = -1.0f;
        float mMaxDistance = -1.0f;
        JPH::SpringSettings mLimitsSpringSettings;
        void FillSettings(JPH::DistanceConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPoint1 = mPoint1;
            s.mPoint2 = mPoint2;
            s.mMinDistance = mMinDistance;
            s.mMaxDistance = mMaxDistance;
            s.mLimitsSpringSettings = mLimitsSpringSettings;
        }
    };

    struct ConeJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::ConeJoint;
        static constexpr const char *Name = "coneJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::ConeConstraint;
        using NativeSettings = JPH::ConeConstraintSettings;
        JPH::RVec3 mPoint1 = JPH::RVec3::sZero();
        JPH::Vec3 mTwistAxis1 = JPH::Vec3::sAxisX();
        JPH::RVec3 mPoint2 = JPH::RVec3::sZero();
        JPH::Vec3 mTwistAxis2 = JPH::Vec3::sAxisX();
        float mHalfConeAngle = 0.0f;
        void FillSettings(JPH::ConeConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPoint1 = mPoint1;
            s.mTwistAxis1 = mTwistAxis1;
            s.mPoint2 = mPoint2;
            s.mTwistAxis2 = mTwistAxis2;
            s.mHalfConeAngle = mHalfConeAngle;
        }
    };

    struct SwingTwistJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::SwingTwistJoint;
        static constexpr const char *Name = "swingTwistJoint";
        static constexpr bool HasMotor = true;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::SwingTwistConstraint;
        using NativeSettings = JPH::SwingTwistConstraintSettings;
        JPH::RVec3 mPosition1 = JPH::RVec3::sZero();
        JPH::Vec3 mTwistAxis1 = JPH::Vec3::sAxisX();
        JPH::Vec3 mPlaneAxis1 = JPH::Vec3::sAxisY();
        JPH::RVec3 mPosition2 = JPH::RVec3::sZero();
        JPH::Vec3 mTwistAxis2 = JPH::Vec3::sAxisX();
        JPH::Vec3 mPlaneAxis2 = JPH::Vec3::sAxisY();
        JPH::ESwingType mSwingType = JPH::ESwingType::Cone;
        float mNormalHalfConeAngle = 0.0f;
        float mPlaneHalfConeAngle = 0.0f;
        float mTwistMinAngle = 0.0f;
        float mTwistMaxAngle = 0.0f;
        float mMaxFrictionTorque = 0.0f;
        JPH::MotorSettings mSwingMotorSettings;
        JPH::MotorSettings mTwistMotorSettings;
        void FillSettings(JPH::SwingTwistConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPosition1 = mPosition1;
            s.mTwistAxis1 = mTwistAxis1;
            s.mPlaneAxis1 = mPlaneAxis1;
            s.mPosition2 = mPosition2;
            s.mTwistAxis2 = mTwistAxis2;
            s.mPlaneAxis2 = mPlaneAxis2;
            s.mSwingType = mSwingType;
            s.mNormalHalfConeAngle = mNormalHalfConeAngle;
            s.mPlaneHalfConeAngle = mPlaneHalfConeAngle;
            s.mTwistMinAngle = mTwistMinAngle;
            s.mTwistMaxAngle = mTwistMaxAngle;
            s.mMaxFrictionTorque = mMaxFrictionTorque;
            s.mSwingMotorSettings = mSwingMotorSettings;
            s.mTwistMotorSettings = mTwistMotorSettings;
        }
    };

    struct SixDOFJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::SixDOFJoint;
        static constexpr const char *Name = "sixDOFJoint";
        static constexpr bool HasMotor = true;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::SixDOFConstraint;
        using NativeSettings = JPH::SixDOFConstraintSettings;
        JPH::RVec3 mPosition1 = JPH::RVec3::sZero();
        JPH::Vec3 mAxisX1 = JPH::Vec3::sAxisX();
        JPH::Vec3 mAxisY1 = JPH::Vec3::sAxisY();
        JPH::RVec3 mPosition2 = JPH::RVec3::sZero();
        JPH::Vec3 mAxisX2 = JPH::Vec3::sAxisX();
        JPH::Vec3 mAxisY2 = JPH::Vec3::sAxisY();
        float mMaxFriction[6] = {0, 0, 0, 0, 0, 0};
        JPH::ESwingType mSwingType = JPH::ESwingType::Cone;
        float mLimitMin[6] = {-FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
        float mLimitMax[6] = {FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX};
        JPH::SpringSettings mLimitsSpringSettings[3];
        JPH::MotorSettings mMotorSettings[6];
        void FillSettings(JPH::SixDOFConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mPosition1 = mPosition1;
            s.mAxisX1 = mAxisX1;
            s.mAxisY1 = mAxisY1;
            s.mPosition2 = mPosition2;
            s.mAxisX2 = mAxisX2;
            s.mAxisY2 = mAxisY2;
            std::copy(std::begin(mMaxFriction), std::end(mMaxFriction), std::begin(s.mMaxFriction));
            s.mSwingType = mSwingType;
            std::copy(std::begin(mLimitMin), std::end(mLimitMin), std::begin(s.mLimitMin));
            std::copy(std::begin(mLimitMax), std::end(mLimitMax), std::begin(s.mLimitMax));
            std::copy(std::begin(mLimitsSpringSettings), std::end(mLimitsSpringSettings), std::begin(s.mLimitsSpringSettings));
            std::copy(std::begin(mMotorSettings), std::end(mMotorSettings), std::begin(s.mMotorSettings));
        }
    };

    struct GearJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::GearJoint;
        static constexpr const char *Name = "gearJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = true;
        using NativeConstraint = JPH::GearConstraint;
        using NativeSettings = JPH::GearConstraintSettings;
        JPH::Vec3 mHingeAxis1 = JPH::Vec3::sAxisX();
        JPH::Vec3 mHingeAxis2 = JPH::Vec3::sAxisX();
        float mRatio = 1.0f;
        void FillSettings(JPH::GearConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mHingeAxis1 = mHingeAxis1;
            s.mHingeAxis2 = mHingeAxis2;
            s.mRatio = mRatio;
        }
    };

    struct RackAndPinionJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::RackAndPinionJoint;
        static constexpr const char *Name = "rackAndPinionJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = true;
        using NativeConstraint = JPH::RackAndPinionConstraint;
        using NativeSettings = JPH::RackAndPinionConstraintSettings;
        JPH::Vec3 mHingeAxis = JPH::Vec3::sAxisX();
        JPH::Vec3 mSliderAxis = JPH::Vec3::sAxisX();
        float mRatio = 1.0f;
        void FillSettings(JPH::RackAndPinionConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mHingeAxis = mHingeAxis;
            s.mSliderAxis = mSliderAxis;
            s.mRatio = mRatio;
        }
    };

    struct PulleyJointSettings : JointCommonSettings
    {
        static constexpr auto Component = vke_common::ComponentType::PulleyJoint;
        static constexpr const char *Name = "pulleyJoint";
        static constexpr bool HasMotor = false;
        static constexpr bool IsTransmission = false;
        using NativeConstraint = JPH::PulleyConstraint;
        using NativeSettings = JPH::PulleyConstraintSettings;
        JPH::RVec3 mBodyPoint1 = JPH::RVec3::sZero();
        JPH::RVec3 mFixedPoint1 = JPH::RVec3::sZero();
        JPH::RVec3 mBodyPoint2 = JPH::RVec3::sZero();
        JPH::RVec3 mFixedPoint2 = JPH::RVec3::sZero();
        float mRatio = 1.0f;
        float mMinLength = 0.0f;
        float mMaxLength = -1.0f;
        void FillSettings(JPH::PulleyConstraintSettings &s) const
        {
            JointCommonSettings::FillSettings(s);
            s.mBodyPoint1 = mBodyPoint1;
            s.mFixedPoint1 = mFixedPoint1;
            s.mBodyPoint2 = mBodyPoint2;
            s.mFixedPoint2 = mFixedPoint2;
            s.mRatio = mRatio;
            s.mMinLength = mMinLength;
            s.mMaxLength = mMaxLength;
        }
    };

    template <typename Settings, typename Visitor>
    void VisitJointSettings(Settings &s, Visitor &&field)
    {
        field("enabled", s.mEnabled);
        field("constraintPriority", s.mConstraintPriority);
        field("numVelocityStepsOverride", s.mNumVelocityStepsOverride);
        field("numPositionStepsOverride", s.mNumPositionStepsOverride);
        field("drawConstraintSize", s.mDrawConstraintSize);
        field("userData", s.mUserData);
        if constexpr (requires { s.mPoint1; })
        {
            field("point1", s.mPoint1);
            field("point2", s.mPoint2);
        }
        if constexpr (requires { s.mPosition1; })
        {
            field("position1", s.mPosition1);
            field("position2", s.mPosition2);
        }
        if constexpr (requires { s.mAxisX1; })
        {
            field("axisX1", s.mAxisX1);
            field("axisY1", s.mAxisY1);
            field("axisX2", s.mAxisX2);
            field("axisY2", s.mAxisY2);
        }
        if constexpr (requires { s.mHingeAxis1; })
        {
            field("hingeAxis1", s.mHingeAxis1);
            field("hingeAxis2", s.mHingeAxis2);
        }
        if constexpr (requires { s.mNormalAxis1; })
        {
            field("normalAxis1", s.mNormalAxis1);
            field("normalAxis2", s.mNormalAxis2);
        }
        if constexpr (requires { s.mSliderAxis1; })
        {
            field("sliderAxis1", s.mSliderAxis1);
            field("sliderAxis2", s.mSliderAxis2);
        }
        if constexpr (requires { s.mTwistAxis1; })
        {
            field("twistAxis1", s.mTwistAxis1);
            field("twistAxis2", s.mTwistAxis2);
        }
        if constexpr (requires { s.mPlaneAxis1; })
        {
            field("planeAxis1", s.mPlaneAxis1);
            field("planeAxis2", s.mPlaneAxis2);
        }
        if constexpr (requires { s.mLimitsMin; })
        {
            field("limitsMin", s.mLimitsMin);
            field("limitsMax", s.mLimitsMax);
        }
        if constexpr (requires { s.mMinDistance; })
        {
            field("minDistance", s.mMinDistance);
            field("maxDistance", s.mMaxDistance);
        }
        if constexpr (requires { s.mLimitsSpringSettings; })
            field("limitsSpringSettings", s.mLimitsSpringSettings);
        if constexpr (requires { s.mMaxFrictionTorque; })
            field("maxFrictionTorque", s.mMaxFrictionTorque);
        if constexpr (requires { s.mMaxFrictionForce; })
            field("maxFrictionForce", s.mMaxFrictionForce);
        if constexpr (requires { s.mMotorSettings; })
            field("motorSettings", s.mMotorSettings);
        if constexpr (requires { s.mHalfConeAngle; })
            field("halfConeAngle", s.mHalfConeAngle);
        if constexpr (requires { s.mSwingType; })
            field("swingType", s.mSwingType);
        if constexpr (requires { s.mNormalHalfConeAngle; })
        {
            field("normalHalfConeAngle", s.mNormalHalfConeAngle);
            field("planeHalfConeAngle", s.mPlaneHalfConeAngle);
            field("twistMinAngle", s.mTwistMinAngle);
            field("twistMaxAngle", s.mTwistMaxAngle);
            field("swingMotorSettings", s.mSwingMotorSettings);
            field("twistMotorSettings", s.mTwistMotorSettings);
        }
        if constexpr (requires { s.mLimitMin; })
        {
            field("limitMin", s.mLimitMin);
            field("limitMax", s.mLimitMax);
            field("maxFriction", s.mMaxFriction);
        }
        if constexpr (requires { s.mHingeAxis; })
        {
            field("hingeAxis", s.mHingeAxis);
            field("sliderAxis", s.mSliderAxis);
        }
        if constexpr (requires { s.mRatio; })
            field("ratio", s.mRatio);
        if constexpr (requires { s.mBodyPoint1; })
        {
            field("bodyPoint1", s.mBodyPoint1);
            field("bodyPoint2", s.mBodyPoint2);
            field("fixedPoint1", s.mFixedPoint1);
            field("fixedPoint2", s.mFixedPoint2);
            field("minLength", s.mMinLength);
            field("maxLength", s.mMaxLength);
        }
    }

    struct JointMotorData
    {
        JPH::EMotorState states[6]{};
        JPH::Vec3 targetPosition = JPH::Vec3::sZero();
        JPH::Quat targetOrientation = JPH::Quat::sIdentity();
        JPH::Vec3 targetVelocity = JPH::Vec3::sZero();
        JPH::Vec3 targetAngularVelocity = JPH::Vec3::sZero();
    };

    struct JointReferences
    {
        entt::entity body1 = entt::null, body2 = entt::null;
        entt::entity joint1 = entt::null, joint2 = entt::null;
        template <typename Visitor>
        void VisitReferences(Visitor &&visit)
        {
            visit(body1);
            visit(body2);
            visit(joint1);
            visit(joint2);
        }
    };

    template <typename Settings>
    class JointComponent;

    template <typename Settings>
    struct JointMotorStorage
    {
    };
    template <typename Settings>
        requires Settings::HasMotor
    struct JointMotorStorage<Settings>
    {
        const JointMotorData &GetMotor() const { return motor; }
        vke_common::Result<void> SetMotor(const JointMotorData &value);

    private:
        friend class JointComponent<Settings>;
        JointMotorData motor;
    };

    template <typename Settings>
    struct JointData : JointReferences, JointMotorStorage<Settings>
    {
        Settings settings;
        JointData() = default;
        explicit JointData(const nlohmann::json &json);
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json);
        vke_common::Result<void> Validate() const;
        nlohmann::json ToJSON(uint32_t nullID = 0) const;
        static constexpr bool HasMotor() { return Settings::HasMotor; }
        static constexpr bool IsTransmission() { return Settings::IsTransmission; }
    };

    class Joint
    {
    public:
        virtual ~Joint() = default;
        Joint(const Joint &) = delete;
        Joint &operator=(const Joint &) = delete;
        Joint(Joint &&other) noexcept;
        Joint &operator=(Joint &&other) noexcept;
        JPH::TwoBodyConstraint *GetConstraint() const { return constraint.GetPtr(); }
        virtual const JointReferences &GetReferences() const = 0;
        virtual const JointCommonSettings &GetCommonSettings() const = 0;
        void SetEnabled(bool enabled);
        uint32_t GetConstraintPriority() const { return GetCommonSettings().mConstraintPriority; }
        vke_common::Result<void> SetConstraintPriority(uint32_t value);
        uint32_t GetNumVelocityStepsOverride() const { return GetCommonSettings().mNumVelocityStepsOverride; }
        vke_common::Result<void> SetNumVelocityStepsOverride(uint32_t value);
        uint32_t GetNumPositionStepsOverride() const { return GetCommonSettings().mNumPositionStepsOverride; }
        vke_common::Result<void> SetNumPositionStepsOverride(uint32_t value);
        float GetDrawConstraintSize() const { return GetCommonSettings().mDrawConstraintSize; }
        vke_common::Result<void> SetDrawConstraintSize(float value);
        uint64_t GetUserData() const { return GetCommonSettings().mUserData; }
        vke_common::Result<void> SetUserData(uint64_t value);

        void Unload();

    protected:
        Joint(entt::registry &registry, entt::entity entity, vke_common::ComponentType type);
        entt::registry *registry;
        entt::entity entity;
        vke_common::ComponentType type;
        JPH::Ref<JPH::TwoBodyConstraint> constraint;
        virtual JointCommonSettings &commonSettings() = 0;
        void activateConstraint();

    private:
        friend class vke_physics::PhysicsManager;
        virtual void loadConstraint() = 0;
        void unloadConstraint();
    };

    template <typename Settings>
    class JointComponent final : public Joint
    {
    public:
        using Data = JointData<Settings>;
        using SettingsType = Settings;
        static constexpr auto Type = Settings::Component;
        static constexpr const char *Name = Settings::Name;
        JointComponent(entt::registry &registry, entt::entity entity, vke_common::Transform &, const Data &data);
        JointComponent(JointComponent &&) noexcept = default;
        JointComponent &operator=(JointComponent &&) noexcept = default;
        void FillData(Data &out) const { out = data; }
        const Data &GetData() const { return data; }
        const JointReferences &GetReferences() const override { return data; }
        const JointCommonSettings &GetCommonSettings() const override { return data.settings; }
        vke_common::Result<void> ApplyData(const Data &value);
        vke_common::Result<void> SetBodies(entt::entity body1, entt::entity body2);
        vke_common::Result<void> SetConstraints(entt::entity joint1, entt::entity joint2)
            requires Settings::IsTransmission;
        vke_common::Result<void> SetMotor(const JointMotorData &value)
            requires Settings::HasMotor;
        JPH::RVec3 GetPoint1() const
            requires(std::is_same_v<Settings, PointJointSettings>)
        {
            return data.settings.mPoint1;
        }
        vke_common::Result<void> SetPoint1(JPH::RVec3 value)
            requires(std::is_same_v<Settings, PointJointSettings>);
        JPH::RVec3 GetPoint2() const
            requires(std::is_same_v<Settings, PointJointSettings>)
        {
            return data.settings.mPoint2;
        }
        vke_common::Result<void> SetPoint2(JPH::RVec3 value)
            requires(std::is_same_v<Settings, PointJointSettings>);
        std::pair<float, float> GetLimits() const
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>)
        {
            return std::pair{data.settings.mLimitsMin, data.settings.mLimitsMax};
        }
        vke_common::Result<void> SetLimits(float minimum, float maximum)
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>);
        std::pair<float, float> GetDistance() const
            requires(std::is_same_v<Settings, DistanceJointSettings>)
        {
            return constraint ? std::pair{nativeConstraint()->GetMinDistance(), nativeConstraint()->GetMaxDistance()} : std::pair{data.settings.mMinDistance, data.settings.mMaxDistance};
        }
        vke_common::Result<void> SetDistance(float minimum, float maximum)
            requires(std::is_same_v<Settings, DistanceJointSettings>);
        std::pair<float, float> GetLength() const
            requires(std::is_same_v<Settings, PulleyJointSettings>)
        {
            return constraint ? std::pair{nativeConstraint()->GetMinLength(), nativeConstraint()->GetMaxLength()} : std::pair{data.settings.mMinLength, data.settings.mMaxLength};
        }
        vke_common::Result<void> SetLength(float minimum, float maximum)
            requires(std::is_same_v<Settings, PulleyJointSettings>);
        JPH::SpringSettings GetLimitsSpringSettings() const
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings> || std::is_same_v<Settings, DistanceJointSettings>)
        {
            return data.settings.mLimitsSpringSettings;
        }
        vke_common::Result<void> SetLimitsSpringSettings(JPH::SpringSettings value)
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings> || std::is_same_v<Settings, DistanceJointSettings>);
        float GetMaxFrictionTorque() const
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.settings.mMaxFrictionTorque;
        }
        vke_common::Result<void> SetMaxFrictionTorque(float value)
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SwingTwistJointSettings>);
        float GetMaxFrictionForce() const
            requires(std::is_same_v<Settings, SliderJointSettings>)
        {
            return data.settings.mMaxFrictionForce;
        }
        vke_common::Result<void> SetMaxFrictionForce(float value)
            requires(std::is_same_v<Settings, SliderJointSettings>);
        JPH::MotorSettings GetMotorSettings() const
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>)
        {
            return data.settings.mMotorSettings;
        }
        vke_common::Result<void> SetMotorSettings(JPH::MotorSettings value)
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>);
        JPH::MotorSettings GetSwingMotorSettings() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.settings.mSwingMotorSettings;
        }
        vke_common::Result<void> SetSwingMotorSettings(JPH::MotorSettings value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        JPH::MotorSettings GetTwistMotorSettings() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.settings.mTwistMotorSettings;
        }
        vke_common::Result<void> SetTwistMotorSettings(JPH::MotorSettings value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        float GetHalfConeAngle() const
            requires(std::is_same_v<Settings, ConeJointSettings>)
        {
            return data.settings.mHalfConeAngle;
        }
        vke_common::Result<void> SetHalfConeAngle(float value)
            requires(std::is_same_v<Settings, ConeJointSettings>);
        float GetNormalHalfConeAngle() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.settings.mNormalHalfConeAngle;
        }
        vke_common::Result<void> SetNormalHalfConeAngle(float value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        float GetPlaneHalfConeAngle() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.settings.mPlaneHalfConeAngle;
        }
        vke_common::Result<void> SetPlaneHalfConeAngle(float value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        std::pair<float, float> GetTwistLimits() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return std::pair{data.settings.mTwistMinAngle, data.settings.mTwistMaxAngle};
        }
        vke_common::Result<void> SetTwistLimits(float minimum, float maximum)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        std::pair<JPH::Vec3, JPH::Vec3> GetTranslationLimits() const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return std::pair{JPH::Vec3(data.settings.mLimitMin[0], data.settings.mLimitMin[1], data.settings.mLimitMin[2]), JPH::Vec3(data.settings.mLimitMax[0], data.settings.mLimitMax[1], data.settings.mLimitMax[2])};
        }
        vke_common::Result<void> SetTranslationLimits(JPH::Vec3 minimum, JPH::Vec3 maximum)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        std::pair<JPH::Vec3, JPH::Vec3> GetRotationLimits() const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return std::pair{JPH::Vec3(data.settings.mLimitMin[3], data.settings.mLimitMin[4], data.settings.mLimitMin[5]), JPH::Vec3(data.settings.mLimitMax[3], data.settings.mLimitMax[4], data.settings.mLimitMax[5])};
        }
        vke_common::Result<void> SetRotationLimits(JPH::Vec3 minimum, JPH::Vec3 maximum)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        JPH::SpringSettings GetLimitsSpringSettings(uint32_t axis) const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return data.settings.mLimitsSpringSettings[axis];
        }
        vke_common::Result<void> SetLimitsSpringSettings(uint32_t axis, JPH::SpringSettings value)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        float GetMaxFriction(uint32_t axis) const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return data.settings.mMaxFriction[axis];
        }
        vke_common::Result<void> SetMaxFriction(uint32_t axis, float value)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        JPH::MotorSettings GetMotorSettings(uint32_t axis) const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return data.settings.mMotorSettings[axis];
        }
        vke_common::Result<void> SetMotorSettings(uint32_t axis, JPH::MotorSettings value)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        JPH::EMotorState GetMotorState() const
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>)
        {
            return data.motor.states[0];
        }
        vke_common::Result<void> SetMotorState(JPH::EMotorState value)
            requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>);
        JPH::EMotorState GetSwingMotorState() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.motor.states[0];
        }
        vke_common::Result<void> SetSwingMotorState(JPH::EMotorState value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        JPH::EMotorState GetTwistMotorState() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings>)
        {
            return data.motor.states[1];
        }
        vke_common::Result<void> SetTwistMotorState(JPH::EMotorState value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings>);
        JPH::EMotorState GetMotorState(uint32_t axis) const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return data.motor.states[axis];
        }
        vke_common::Result<void> SetMotorState(uint32_t axis, JPH::EMotorState value)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        float GetTargetAngle() const
            requires(std::is_same_v<Settings, HingeJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetAngle() : data.motor.targetPosition.GetX();
        }
        vke_common::Result<void> SetTargetAngle(float value)
            requires(std::is_same_v<Settings, HingeJointSettings>);
        float GetTargetAngularVelocity() const
            requires(std::is_same_v<Settings, HingeJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetAngularVelocity() : data.motor.targetAngularVelocity.GetX();
        }
        vke_common::Result<void> SetTargetAngularVelocity(float value)
            requires(std::is_same_v<Settings, HingeJointSettings>);
        float GetTargetPosition() const
            requires(std::is_same_v<Settings, SliderJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetPosition() : data.motor.targetPosition.GetX();
        }
        vke_common::Result<void> SetTargetPosition(float value)
            requires(std::is_same_v<Settings, SliderJointSettings>);
        float GetTargetVelocity() const
            requires(std::is_same_v<Settings, SliderJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetVelocity() : data.motor.targetVelocity.GetX();
        }
        vke_common::Result<void> SetTargetVelocity(float value)
            requires(std::is_same_v<Settings, SliderJointSettings>);
        JPH::Vec3 GetTargetPositionCS() const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetPositionCS() : data.motor.targetPosition;
        }
        vke_common::Result<void> SetTargetPositionCS(JPH::Vec3 value)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        JPH::Vec3 GetTargetVelocityCS() const
            requires(std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetVelocityCS() : data.motor.targetVelocity;
        }
        vke_common::Result<void> SetTargetVelocityCS(JPH::Vec3 value)
            requires(std::is_same_v<Settings, SixDOFJointSettings>);
        JPH::Vec3 GetTargetAngularVelocityCS() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings> || std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetAngularVelocityCS() : data.motor.targetAngularVelocity;
        }
        vke_common::Result<void> SetTargetAngularVelocityCS(JPH::Vec3 value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings> || std::is_same_v<Settings, SixDOFJointSettings>);
        JPH::Quat GetTargetOrientationCS() const
            requires(std::is_same_v<Settings, SwingTwistJointSettings> || std::is_same_v<Settings, SixDOFJointSettings>)
        {
            return constraint ? nativeConstraint()->GetTargetOrientationCS() : data.motor.targetOrientation;
        }
        vke_common::Result<void> SetTargetOrientationCS(JPH::Quat value)
            requires(std::is_same_v<Settings, SwingTwistJointSettings> || std::is_same_v<Settings, SixDOFJointSettings>);

    private:
        Data data;
        JointCommonSettings &commonSettings() override { return data.settings; }
        void loadConstraint() override;
        void applyMotor();
        typename Settings::NativeConstraint *nativeConstraint() const
        {
            return static_cast<typename Settings::NativeConstraint *>(constraint.GetPtr());
        }
    };

    using FixedJointData = JointData<FixedJointSettings>;
    using FixedJoint = JointComponent<FixedJointSettings>;
    using PointJointData = JointData<PointJointSettings>;
    using PointJoint = JointComponent<PointJointSettings>;
    using HingeJointData = JointData<HingeJointSettings>;
    using HingeJoint = JointComponent<HingeJointSettings>;
    using SliderJointData = JointData<SliderJointSettings>;
    using SliderJoint = JointComponent<SliderJointSettings>;
    using DistanceJointData = JointData<DistanceJointSettings>;
    using DistanceJoint = JointComponent<DistanceJointSettings>;
    using ConeJointData = JointData<ConeJointSettings>;
    using ConeJoint = JointComponent<ConeJointSettings>;
    using SwingTwistJointData = JointData<SwingTwistJointSettings>;
    using SwingTwistJoint = JointComponent<SwingTwistJointSettings>;
    using SixDOFJointData = JointData<SixDOFJointSettings>;
    using SixDOFJoint = JointComponent<SixDOFJointSettings>;
    using GearJointData = JointData<GearJointSettings>;
    using GearJoint = JointComponent<GearJointSettings>;
    using RackAndPinionJointData = JointData<RackAndPinionJointSettings>;
    using RackAndPinionJoint = JointComponent<RackAndPinionJointSettings>;
    using PulleyJointData = JointData<PulleyJointSettings>;
    using PulleyJoint = JointComponent<PulleyJointSettings>;

    Joint *FindJoint(entt::registry &registry, entt::entity entity, vke_common::ComponentType type);
}

#endif
