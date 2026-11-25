#include <component/joint.hpp>
#include <component/rigidbody.hpp>
#include <Jolt/Physics/Body/BodyLockMulti.h>
#include <scene.hpp>
#include <algorithm>

namespace vke_component
{
    namespace
    {
        using JSON = nlohmann::json;
        using vke_common::Result;
        bool ValidRotationLimits(JPH::Vec3 minimum, JPH::Vec3 maximum, JPH::ESwingType swingType);

        template <typename T>
        JSON WriteValue(const T &value);
        template <bool Checked, typename T>
        bool ReadValue(const JSON &json, T &value);

        template <typename T, typename Visitor>
        void VisitSpring(T &s, Visitor &&field)
        {
            field("mode", s.mMode);
            if (s.mMode == JPH::ESpringMode::FrequencyAndDamping)
                field("frequency", s.mFrequency);
            else
                field("stiffness", s.mStiffness);
            field("damping", s.mDamping);
        }
        template <typename T, typename Visitor>
        void VisitMotor(T &s, Visitor &&field)
        {
            field("springSettings", s.mSpringSettings);
            field("minForceLimit", s.mMinForceLimit);
            field("maxForceLimit", s.mMaxForceLimit);
            field("minTorqueLimit", s.mMinTorqueLimit);
            field("maxTorqueLimit", s.mMaxTorqueLimit);
        }
        template <typename T, typename Visitor>
        void VisitDrive(T &s, Visitor &&field)
        {
            field("states", s.states);
            field("targetPosition", s.targetPosition);
            field("targetOrientation", s.targetOrientation);
            field("targetVelocity", s.targetVelocity);
            field("targetAngularVelocity", s.targetAngularVelocity);
        }

        template <typename T>
        JSON WriteValue(const T &value)
        {
            if constexpr (std::is_array_v<T>)
            {
                auto json = JSON::array();
                for (const auto &v : value)
                    json.push_back(WriteValue(v));
                return json;
            }
            else if constexpr (std::is_enum_v<T>)
                return static_cast<uint32_t>(value);
            else if constexpr (std::is_arithmetic_v<T>)
                return value;
            else if constexpr (std::is_same_v<T, JPH::Vec3> || std::is_same_v<T, JPH::RVec3>)
                return JSON::array({value.GetX(), value.GetY(), value.GetZ()});
            else if constexpr (std::is_same_v<T, JPH::Quat>)
                return JSON::array({value.GetX(), value.GetY(), value.GetZ(), value.GetW()});
            else
            {
                auto json = JSON::object();
                auto field = [&](const char *name, const auto &v)
                { json[name] = WriteValue(v); };
                if constexpr (std::is_same_v<T, JPH::SpringSettings>)
                    VisitSpring(value, field);
                else if constexpr (std::is_same_v<T, JPH::MotorSettings>)
                    VisitMotor(value, field);
                else
                    VisitDrive(value, field);
                return json;
            }
        }
        template <bool Checked, typename T>
        bool ReadValue(const JSON &json, T &value)
        {
            using namespace vke_common::json_validation;
            if constexpr (std::is_array_v<T>)
            {
                if constexpr (Checked)
                    if (!json.is_array() || json.size() != std::extent_v<T>)
                        return false;
                for (size_t i = 0; i < std::extent_v<T>; ++i)
                    if (!ReadValue<Checked>(json[i], value[i]))
                        return false;
            }
            else if constexpr (std::is_enum_v<T>)
            {
                constexpr uint32_t maximum = std::is_same_v<T, JPH::EMotorState> ? UINT32_MAX : 1;
                if constexpr (Checked)
                    if (!Unsigned(json, maximum))
                        return false;
                value = static_cast<T>(json.get<uint32_t>());
            }
            else if constexpr (std::is_same_v<T, bool>)
            {
                if constexpr (Checked)
                    if (!json.is_boolean())
                        return false;
                value = json.get<bool>();
            }
            else if constexpr (std::is_integral_v<T>)
            {
                if constexpr (Checked)
                    if (!Unsigned(json, std::numeric_limits<T>::max()))
                        return false;
                value = json.get<T>();
            }
            else if constexpr (std::is_floating_point_v<T>)
            {
                if constexpr (Checked)
                    if (!Number(json))
                        return false;
                value = json.get<T>();
            }
            else if constexpr (std::is_same_v<T, JPH::Vec3> || std::is_same_v<T, JPH::RVec3>)
            {
                if constexpr (Checked)
                    if (!Vector(json, 3))
                        return false;
                using Scalar = std::conditional_t<std::is_same_v<T, JPH::RVec3>, JPH::Real, float>;
                value = T(json[0].get<Scalar>(), json[1].get<Scalar>(), json[2].get<Scalar>());
            }
            else if constexpr (std::is_same_v<T, JPH::Quat>)
            {
                if constexpr (Checked)
                    if (!Vector(json, 4))
                        return false;
                value = T(json[0].get<float>(), json[1].get<float>(), json[2].get<float>(), json[3].get<float>());
            }
            else
            {
                if constexpr (Checked)
                    if (!json.is_object())
                        return false;
                bool valid = true;
                auto field = [&](const char *name, auto &v)
                { if (json.contains(name)) valid = ReadValue<Checked>(json[name], v) && valid; };
                if constexpr (std::is_same_v<T, JPH::SpringSettings>)
                    VisitSpring(value, field);
                else if constexpr (std::is_same_v<T, JPH::MotorSettings>)
                    VisitMotor(value, field);
                else
                    VisitDrive(value, field);
                if (!valid)
                    return false;
            }
            return true;
        }

        template <bool Checked, typename Settings>
        Result<void> Parse(const JSON &json, JointData<Settings> &data)
        {
            using namespace vke_common::json_validation;
            if constexpr (Checked)
                if (auto valid = Object(json)
                                     .Unsigneds({"body1", "body2", "joint1", "joint2"}, UINT32_MAX - 1)
                                     .Result();
                    !valid)
                    return valid;
            auto readEntity = [&](const char *key)
            {
                const auto id = json.value(key, uint32_t{0});
                return id == 0 ? entt::entity(entt::null) : static_cast<entt::entity>(id);
            };
            data.body1 = readEntity("body1");
            data.body2 = readEntity("body2");
            data.joint1 = readEntity("joint1");
            data.joint2 = readEntity("joint2");
            if (json.contains("settings"))
            {
                const auto &settings = json["settings"];
                if constexpr (Checked)
                    if (!settings.is_object())
                        return std::unexpected("settings must be an object");
                Result<void> valid;
                VisitJointSettings(data.settings, [&](const char *key, auto &value)
                                   { if (settings.contains(key) && !ReadValue<Checked>(settings[key], value)) valid = std::unexpected(std::string("invalid settings.") + key); });
                if (!valid)
                    return valid;
            }
            if constexpr (Settings::HasMotor)
            {
                if (json.contains("motor"))
                {
                    JointMotorData motor;
                    if (!ReadValue<Checked>(json["motor"], motor))
                        return std::unexpected("invalid motor");
                    if (auto valid = data.SetMotor(motor); !valid)
                        return valid;
                }
            }
            else if constexpr (Checked)
                if (json.contains("motor"))
                    return std::unexpected("this joint type has no motor");
            if constexpr (Checked)
                return data.Validate();
            return {};
        }

        template <typename T>
        bool ValidValue(const T &v)
        {
            if constexpr (std::is_array_v<T>)
            {
                for (const auto &entry : v)
                    if (!ValidValue(entry))
                        return false;
                return true;
            }
            else if constexpr (std::is_floating_point_v<T>)
                return std::isfinite(v);
            else if constexpr (std::is_same_v<T, JPH::SpringSettings>)
                return static_cast<uint32_t>(v.mMode) <= 1 && std::isfinite(v.mFrequency) && v.mFrequency >= 0 && std::isfinite(v.mDamping) && v.mDamping >= 0;
            else if constexpr (std::is_same_v<T, JPH::MotorSettings>)
                return ValidValue(v.mSpringSettings) && ValidValue(v.mMinForceLimit) && ValidValue(v.mMaxForceLimit) &&
                       ValidValue(v.mMinTorqueLimit) && ValidValue(v.mMaxTorqueLimit) && v.IsValid();
            else if constexpr (std::is_same_v<T, JPH::Vec3> || std::is_same_v<T, JPH::RVec3>)
                return std::isfinite(v.GetX()) && std::isfinite(v.GetY()) && std::isfinite(v.GetZ());
            else if constexpr (std::is_same_v<T, JPH::ESwingType>)
                return static_cast<uint32_t>(v) <= 1;
            else
                return true;
        }
    }

    template <typename Settings>
    JointData<Settings>::JointData(const JSON &json) { Parse<false>(json, *this); }
    template <typename Settings>
    Result<void> JointData<Settings>::ValidateJSON(const JSON &json)
    {
        JointData data;
        return Parse<true>(json, data);
    }

    template <typename Settings>
    JSON JointData<Settings>::ToJSON(uint32_t nullID) const
    {
        auto id = [nullID](entt::entity e)
        { return e == entt::null ? nullID : static_cast<uint32_t>(e); };
        JSON json = {{"type", Settings::Name}, {"body1", id(body1)}, {"body2", id(body2)}, {"settings", JSON::object()}};
        if constexpr (Settings::IsTransmission)
        {
            json["joint1"] = id(joint1);
            json["joint2"] = id(joint2);
        }
        VisitJointSettings(settings, [&](const char *key, const auto &value)
                           { json["settings"][key] = WriteValue(value); });
        if constexpr (Settings::HasMotor)
            json["motor"] = WriteValue(this->GetMotor());
        return json;
    }

    template <typename Settings>
        requires Settings::HasMotor
    Result<void> JointMotorStorage<Settings>::SetMotor(const JointMotorData &value)
    {
        constexpr bool sixDOF = std::is_same_v<Settings, SixDOFJointSettings>;
        constexpr bool swingTwist = std::is_same_v<Settings, SwingTwistJointSettings>;
        constexpr int stateCount = sixDOF ? 6 : (swingTwist ? 2 : 1);
        for (int i = 0; i < stateCount; ++i)
            if (static_cast<uint32_t>(value.states[i]) > 2)
                return std::unexpected("invalid motor state");

        if constexpr (sixDOF || swingTwist)
        {
            if (!value.targetOrientation.IsNormalized() || !ValidValue(value.targetAngularVelocity))
                return std::unexpected("invalid motor target");
            if constexpr (sixDOF)
            {
                if (!ValidValue(value.targetPosition) || !ValidValue(value.targetVelocity))
                    return std::unexpected("invalid motor target");
                motor.targetPosition = value.targetPosition;
                motor.targetVelocity = value.targetVelocity;
            }
            motor.targetOrientation = value.targetOrientation;
            motor.targetAngularVelocity = value.targetAngularVelocity;
        }
        else
        {
            constexpr bool hinge = std::is_same_v<Settings, HingeJointSettings>;
            const float position = value.targetPosition.GetX();
            const float velocity = (hinge ? value.targetAngularVelocity : value.targetVelocity).GetX();
            if (!std::isfinite(position) || !std::isfinite(velocity))
                return std::unexpected("invalid motor target");
            motor.targetPosition.SetX(position);
            (hinge ? motor.targetAngularVelocity : motor.targetVelocity).SetX(velocity);
        }
        for (int i = 0; i < stateCount; ++i)
            motor.states[i] = value.states[i];
        return {};
    }

    template <typename Settings>
    Result<void> JointData<Settings>::Validate() const
    {
        if (body1 != entt::null && body1 == body2)
            return std::unexpected("joint endpoints must differ");
        if (!IsTransmission() && (joint1 != entt::null || joint2 != entt::null))
            return std::unexpected("only transmissions reference joints");
        if ((joint1 == entt::null) != (joint2 == entt::null))
            return std::unexpected("provide both transmission joint references or neither");
        return [](const auto &s) -> Result<void>
        {
            bool valid = true;
            VisitJointSettings(s, [&](const char *, const auto &v)
                               { valid &= ValidValue(v); });
            if (!valid)
                return std::unexpected("non-finite joint value or invalid spring/motor settings");
            if (s.mNumVelocityStepsOverride > 255 || s.mNumPositionStepsOverride > 255 || s.mDrawConstraintSize < 0)
                return std::unexpected("invalid solver steps or draw size");
            auto axis = [](JPH::Vec3Arg a)
            { return a.IsNormalized(); };
            auto frame = [&](JPH::Vec3Arg a, JPH::Vec3Arg b)
            { return axis(a) && axis(b) && std::abs(a.Dot(b)) < 1.0e-4f; };
            if constexpr (requires { s.mAxisX1; })
                valid &= frame(s.mAxisX1, s.mAxisY1) && frame(s.mAxisX2, s.mAxisY2);
            if constexpr (requires { s.mHingeAxis1; })
                valid &= axis(s.mHingeAxis1) && axis(s.mHingeAxis2);
            if constexpr (requires { s.mHingeAxis1; s.mNormalAxis1; })
                valid &= frame(s.mHingeAxis1, s.mNormalAxis1) && frame(s.mHingeAxis2, s.mNormalAxis2);
            if constexpr (requires { s.mSliderAxis1; })
                valid &= frame(s.mSliderAxis1, s.mNormalAxis1) && frame(s.mSliderAxis2, s.mNormalAxis2);
            if constexpr (requires { s.mTwistAxis1; })
                valid &= axis(s.mTwistAxis1) && axis(s.mTwistAxis2);
            if constexpr (requires { s.mPlaneAxis1; })
                valid &= frame(s.mTwistAxis1, s.mPlaneAxis1) && frame(s.mTwistAxis2, s.mPlaneAxis2);
            if constexpr (requires { s.mHingeAxis; })
                valid &= axis(s.mHingeAxis) && axis(s.mSliderAxis);
            if (!valid)
                return std::unexpected("joint axes must be normalized and frame axes perpendicular");
            if constexpr (requires { s.mLimitsMin; })
                if (s.mLimitsMin > 0 || s.mLimitsMax < 0)
                    return std::unexpected("limits must include zero");
            if constexpr (std::is_same_v<std::decay_t<decltype(s)>, HingeJointSettings>)
                if (s.mLimitsMin < -JPH::JPH_PI || s.mLimitsMax > JPH::JPH_PI)
                    return std::unexpected("hinge limits must be within [-pi, pi]");
            if constexpr (requires { s.mMaxFrictionTorque; })
                if (s.mMaxFrictionTorque < 0)
                    return std::unexpected("negative friction");
            if constexpr (requires { s.mMaxFrictionForce; })
                if (s.mMaxFrictionForce < 0)
                    return std::unexpected("negative friction");
            if constexpr (requires { s.mRatio; })
                if (s.mRatio == 0)
                    return std::unexpected("ratio must be nonzero");
            if constexpr (requires { s.mMinDistance; })
                if (s.mMinDistance < -1 || s.mMaxDistance < -1 || (s.mMinDistance >= 0 && s.mMaxDistance >= 0 && s.mMinDistance > s.mMaxDistance))
                    return std::unexpected("invalid distance limits");
            if constexpr (requires { s.mMinLength; })
                if (s.mRatio <= 0 || s.mMinLength < -1 || s.mMaxLength < -1 || (s.mMinLength >= 0 && s.mMaxLength >= 0 && s.mMinLength > s.mMaxLength))
                    return std::unexpected("invalid pulley limits");
            auto angle = [](float a)
            { return a >= 0 && a <= JPH::JPH_PI; };
            if constexpr (requires { s.mHalfConeAngle; })
                if (!angle(s.mHalfConeAngle))
                    return std::unexpected("invalid cone angle");
            if constexpr (requires { s.mNormalHalfConeAngle; })
                if (!angle(s.mNormalHalfConeAngle) || !angle(s.mPlaneHalfConeAngle) || s.mTwistMinAngle < -JPH::JPH_PI || s.mTwistMaxAngle > JPH::JPH_PI || s.mTwistMinAngle > s.mTwistMaxAngle)
                    return std::unexpected("invalid swing/twist limits");
            if constexpr (requires { s.mLimitMin; })
            {
                for (float friction : s.mMaxFriction)
                    if (friction < 0)
                        return std::unexpected("negative friction");
                if (!ValidRotationLimits(JPH::Vec3(s.mLimitMin[3], s.mLimitMin[4], s.mLimitMin[5]),
                                         JPH::Vec3(s.mLimitMax[3], s.mLimitMax[4], s.mLimitMax[5]), s.mSwingType))
                    return std::unexpected("invalid sixDOF angular limits");
            }
            return {};
        }(settings);
    }

    namespace
    {
        bool ValidRotationLimits(JPH::Vec3 minimum, JPH::Vec3 maximum, JPH::ESwingType swingType)
        {
            for (int i = 0; i < 3; ++i)
            {
                if ((minimum[i] == FLT_MAX && maximum[i] == -FLT_MAX) ||
                    (minimum[i] == -FLT_MAX && maximum[i] == FLT_MAX))
                    continue;
                if (std::abs(minimum[i]) > JPH::JPH_PI || std::abs(maximum[i]) > JPH::JPH_PI)
                    return false;
                if (i > 0 && swingType == JPH::ESwingType::Cone && minimum[i] != -maximum[i])
                    return false;
            }
            return true;
        }
    }

    void Joint::activateConstraint()
    {
        if (constraint)
            vke_physics::PhysicsManager::GetBodyInterface().ActivateConstraint(constraint);
    }

    Result<void> Joint::SetConstraintPriority(uint32_t value)
    {
        commonSettings().mConstraintPriority = value;
        if (constraint)
        {
            auto &c = *constraint;
            c.SetConstraintPriority(value);
            activateConstraint();
        }
        return {};
    }

    Result<void> Joint::SetNumVelocityStepsOverride(uint32_t value)
    {
        if (value > 255)
            return std::unexpected("invalid NumVelocityStepsOverride");
        commonSettings().mNumVelocityStepsOverride = value;
        if (constraint)
        {
            auto &c = *constraint;
            c.SetNumVelocityStepsOverride(value);
            activateConstraint();
        }
        return {};
    }

    Result<void> Joint::SetNumPositionStepsOverride(uint32_t value)
    {
        if (value > 255)
            return std::unexpected("invalid NumPositionStepsOverride");
        commonSettings().mNumPositionStepsOverride = value;
        if (constraint)
        {
            auto &c = *constraint;
            c.SetNumPositionStepsOverride(value);
            activateConstraint();
        }
        return {};
    }

    Result<void> Joint::SetDrawConstraintSize(float value)
    {
        if (!std::isfinite(value) || value < 0)
            return std::unexpected("invalid DrawConstraintSize");
        commonSettings().mDrawConstraintSize = value;
#ifdef JPH_DEBUG_RENDERER
        if (constraint)
            constraint->SetDrawConstraintSize(value);
#endif
        return {};
    }

    Result<void> Joint::SetUserData(uint64_t value)
    {
        commonSettings().mUserData = value;
        if (constraint)
        {
            auto &c = *constraint;
            c.SetUserData(value);
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetPoint1(JPH::RVec3 value)
        requires(std::is_same_v<Settings, PointJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid Point1");
        data.settings.mPoint1 = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetPoint1(JPH::EConstraintSpace::LocalToBodyCOM, data.body1 == entt::null ? value : value - JPH::RVec3(c.GetBody1()->GetShape()->GetCenterOfMass()));
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetPoint2(JPH::RVec3 value)
        requires(std::is_same_v<Settings, PointJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid Point2");
        data.settings.mPoint2 = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetPoint2(JPH::EConstraintSpace::LocalToBodyCOM, value - JPH::RVec3(c.GetBody2()->GetShape()->GetCenterOfMass()));
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetLimits(float minimum, float maximum)
        requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>)
    {
        if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum > 0 || maximum < 0 || (std::is_same_v<Settings, HingeJointSettings> && (minimum < -JPH::JPH_PI || maximum > JPH::JPH_PI)))
            return std::unexpected("invalid Limits");
        data.settings.mLimitsMin = minimum;
        data.settings.mLimitsMax = maximum;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetLimits(minimum, maximum);
            applyMotor();
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetDistance(float minimum, float maximum)
        requires(std::is_same_v<Settings, DistanceJointSettings>)
    {
        if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum < 0 || maximum < minimum)
            return std::unexpected("invalid Distance");
        data.settings.mMinDistance = minimum;
        data.settings.mMaxDistance = maximum;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetDistance(minimum, maximum);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetLength(float minimum, float maximum)
        requires(std::is_same_v<Settings, PulleyJointSettings>)
    {
        if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum < 0 || maximum < minimum)
            return std::unexpected("invalid Length");
        data.settings.mMinLength = minimum;
        data.settings.mMaxLength = maximum;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetLength(minimum, maximum);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetLimitsSpringSettings(JPH::SpringSettings value)
        requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings> || std::is_same_v<Settings, DistanceJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid LimitsSpringSettings");
        data.settings.mLimitsSpringSettings = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetLimitsSpringSettings(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMaxFrictionTorque(float value)
        requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (!std::isfinite(value) || value < 0)
            return std::unexpected("invalid MaxFrictionTorque");
        data.settings.mMaxFrictionTorque = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetMaxFrictionTorque(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMaxFrictionForce(float value)
        requires(std::is_same_v<Settings, SliderJointSettings>)
    {
        if (!std::isfinite(value) || value < 0)
            return std::unexpected("invalid MaxFrictionForce");
        data.settings.mMaxFrictionForce = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetMaxFrictionForce(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMotorSettings(JPH::MotorSettings value)
        requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid MotorSettings");
        data.settings.mMotorSettings = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.GetMotorSettings() = value;
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetSwingMotorSettings(JPH::MotorSettings value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid SwingMotorSettings");
        data.settings.mSwingMotorSettings = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.GetSwingMotorSettings() = value;
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTwistMotorSettings(JPH::MotorSettings value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid TwistMotorSettings");
        data.settings.mTwistMotorSettings = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.GetTwistMotorSettings() = value;
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetHalfConeAngle(float value)
        requires(std::is_same_v<Settings, ConeJointSettings>)
    {
        if (!std::isfinite(value) || value < 0 || value > JPH::JPH_PI)
            return std::unexpected("invalid HalfConeAngle");
        data.settings.mHalfConeAngle = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetHalfConeAngle(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetNormalHalfConeAngle(float value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (!std::isfinite(value) || value < 0 || value > JPH::JPH_PI)
            return std::unexpected("invalid NormalHalfConeAngle");
        data.settings.mNormalHalfConeAngle = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetNormalHalfConeAngle(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetPlaneHalfConeAngle(float value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (!std::isfinite(value) || value < 0 || value > JPH::JPH_PI)
            return std::unexpected("invalid PlaneHalfConeAngle");
        data.settings.mPlaneHalfConeAngle = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetPlaneHalfConeAngle(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTwistLimits(float minimum, float maximum)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum < -JPH::JPH_PI || maximum > JPH::JPH_PI || minimum > maximum)
            return std::unexpected("invalid TwistLimits");
        data.settings.mTwistMinAngle = minimum;
        data.settings.mTwistMaxAngle = maximum;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            // Widen first so each intermediate Jolt limit pair stays valid.
            c.SetTwistMinAngle(std::min(minimum, c.GetTwistMinAngle()));
            c.SetTwistMaxAngle(maximum);
            c.SetTwistMinAngle(minimum);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTranslationLimits(JPH::Vec3 minimum, JPH::Vec3 maximum)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (!ValidValue(minimum) || !ValidValue(maximum))
            return std::unexpected("invalid TranslationLimits");
        for (int i = 0; i < 3; ++i)
        {
            data.settings.mLimitMin[i + 0] = minimum[i];
            data.settings.mLimitMax[i + 0] = maximum[i];
        }
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTranslationLimits(minimum, maximum);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetRotationLimits(JPH::Vec3 minimum, JPH::Vec3 maximum)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (!ValidValue(minimum) || !ValidValue(maximum) || !ValidRotationLimits(minimum, maximum, data.settings.mSwingType))
            return std::unexpected("invalid RotationLimits");
        for (int i = 0; i < 3; ++i)
        {
            data.settings.mLimitMin[i + 3] = minimum[i];
            data.settings.mLimitMax[i + 3] = maximum[i];
        }
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetRotationLimits(minimum, maximum);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetLimitsSpringSettings(uint32_t axis, JPH::SpringSettings value)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (axis >= 3 || !ValidValue(value))
            return std::unexpected("invalid AxisLimitsSpringSettings");
        data.settings.mLimitsSpringSettings[axis] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetLimitsSpringSettings(static_cast<JPH::SixDOFConstraint::EAxis>(axis), value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMaxFriction(uint32_t axis, float value)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (axis >= 6 || !std::isfinite(value) || value < 0)
            return std::unexpected("invalid MaxFriction");
        data.settings.mMaxFriction[axis] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetMaxFriction(static_cast<JPH::SixDOFConstraint::EAxis>(axis), value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMotorSettings(uint32_t axis, JPH::MotorSettings value)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (axis >= 6 || !ValidValue(value))
            return std::unexpected("invalid AxisMotorSettings");
        data.settings.mMotorSettings[axis] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.GetMotorSettings(static_cast<JPH::SixDOFConstraint::EAxis>(axis)) = value;
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMotorState(JPH::EMotorState value)
        requires(std::is_same_v<Settings, HingeJointSettings> || std::is_same_v<Settings, SliderJointSettings>)
    {
        if (static_cast<uint32_t>(value) > 2)
            return std::unexpected("invalid MotorState");
        data.motor.states[0] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetMotorState(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetSwingMotorState(JPH::EMotorState value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (static_cast<uint32_t>(value) > 2)
            return std::unexpected("invalid SwingMotorState");
        data.motor.states[0] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetSwingMotorState(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTwistMotorState(JPH::EMotorState value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings>)
    {
        if (static_cast<uint32_t>(value) > 2)
            return std::unexpected("invalid TwistMotorState");
        data.motor.states[1] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTwistMotorState(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMotorState(uint32_t axis, JPH::EMotorState value)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (axis >= 6 || static_cast<uint32_t>(value) > 2)
            return std::unexpected("invalid AxisMotorState");
        data.motor.states[axis] = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetMotorState(static_cast<JPH::SixDOFConstraint::EAxis>(axis), value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetAngle(float value)
        requires(std::is_same_v<Settings, HingeJointSettings>)
    {
        if (!std::isfinite(value))
            return std::unexpected("invalid TargetAngle");
        data.motor.targetPosition.SetX(value);
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetAngle(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetAngularVelocity(float value)
        requires(std::is_same_v<Settings, HingeJointSettings>)
    {
        if (!std::isfinite(value))
            return std::unexpected("invalid TargetAngularVelocity");
        data.motor.targetAngularVelocity.SetX(value);
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetAngularVelocity(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetPosition(float value)
        requires(std::is_same_v<Settings, SliderJointSettings>)
    {
        if (!std::isfinite(value))
            return std::unexpected("invalid TargetPosition");
        data.motor.targetPosition.SetX(value);
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetPosition(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetVelocity(float value)
        requires(std::is_same_v<Settings, SliderJointSettings>)
    {
        if (!std::isfinite(value))
            return std::unexpected("invalid TargetVelocity");
        data.motor.targetVelocity.SetX(value);
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetVelocity(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetPositionCS(JPH::Vec3 value)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid TargetPositionCS");
        data.motor.targetPosition = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetPositionCS(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetVelocityCS(JPH::Vec3 value)
        requires(std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid TargetVelocityCS");
        data.motor.targetVelocity = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetVelocityCS(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetAngularVelocityCS(JPH::Vec3 value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings> || std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (!ValidValue(value))
            return std::unexpected("invalid TargetAngularVelocityCS");
        data.motor.targetAngularVelocity = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetAngularVelocityCS(value);
            activateConstraint();
        }
        return {};
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetTargetOrientationCS(JPH::Quat value)
        requires(std::is_same_v<Settings, SwingTwistJointSettings> || std::is_same_v<Settings, SixDOFJointSettings>)
    {
        if (!std::isfinite(value.LengthSq()) || !value.IsNormalized())
            return std::unexpected("invalid TargetOrientationCS");
        data.motor.targetOrientation = value;
        if (constraint)
        {
            auto &c = *nativeConstraint();
            c.SetTargetOrientationCS(value);
            activateConstraint();
        }
        return {};
    }

    Joint::Joint(entt::registry &registry, entt::entity entity, vke_common::ComponentType type)
        : registry(&registry), entity(entity), type(type) {}

    template <typename Settings>
    JointComponent<Settings>::JointComponent(entt::registry &registry, entt::entity entity, vke_common::Transform &, const Data &data)
        : Joint(registry, entity, Type), data(data)
    {
        vke_physics::PhysicsManager::RegisterJoint(entity, Type, data);
    }

    Joint::Joint(Joint &&other) noexcept
        : registry(other.registry), entity(std::exchange(other.entity, entt::null)),
          type(other.type), constraint(std::move(other.constraint)) {}

    Joint &Joint::operator=(Joint &&other) noexcept
    {
        if (this != &other)
        {
            Unload();
            registry = other.registry;
            entity = std::exchange(other.entity, entt::null);
            type = other.type;
            constraint = std::move(other.constraint);
        }
        return *this;
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::ApplyData(const Data &value)
    {
        if (auto valid = value.Validate(); !valid)
            return valid;
        if (auto valid = vke_physics::PhysicsManager::ValidateJointReferences(*registry, entity, type, value); !valid)
            return valid;
        vke_physics::PhysicsManager::SuspendJoint(entity, type);
        vke_physics::PhysicsManager::UnregisterJoint(entity, type, GetReferences());
        data = value;
        vke_physics::PhysicsManager::RegisterJoint(entity, type, data);
        vke_physics::PhysicsManager::RefreshJoint(entity, type);
        return {};
    }
    template <typename Settings>
    Result<void> JointComponent<Settings>::SetBodies(entt::entity body1, entt::entity body2)
    {
        auto updated = data;
        updated.body1 = body1;
        updated.body2 = body2;
        return ApplyData(updated);
    }

    template <typename Settings>
    Result<void> JointComponent<Settings>::SetConstraints(entt::entity joint1, entt::entity joint2)
        requires Settings::IsTransmission
    {
        if ((joint1 == entt::null) != (joint2 == entt::null))
            return std::unexpected("provide both transmission references or neither");
        JointReferences references = data;
        references.joint1 = joint1;
        references.joint2 = joint2;
        if (auto valid = vke_physics::PhysicsManager::ValidateJointReferences(*registry, entity, type, references); !valid)
            return valid;
        vke_physics::PhysicsManager::UnregisterJoint(entity, type, data);
        data.joint1 = joint1;
        data.joint2 = joint2;
        vke_physics::PhysicsManager::RegisterJoint(entity, type, data);
        JPH::TwoBodyConstraint *first = nullptr, *second = nullptr;
        if (joint1 != entt::null)
        {
            first = registry->get<HingeJoint>(joint1).GetConstraint();
            if constexpr (std::is_same_v<Settings, GearJointSettings>)
                second = registry->get<HingeJoint>(joint2).GetConstraint();
            else
                second = registry->get<SliderJoint>(joint2).GetConstraint();
        }
        if (constraint && (joint1 == entt::null || (first && second)))
        {
            nativeConstraint()->SetConstraints(first, second);
            activateConstraint();
        }
        else
        {
            vke_physics::PhysicsManager::SuspendJoint(entity, type);
            vke_physics::PhysicsManager::RefreshJoint(entity, type);
        }
        return {};
    }

    void Joint::Unload()
    {
        if (entity == entt::null)
            return;
        vke_physics::PhysicsManager::SuspendJoint(entity, type);
        vke_physics::PhysicsManager::UnregisterJoint(entity, type, GetReferences());
        entity = entt::null;
    }
    void Joint::unloadConstraint()
    {
        if (constraint == nullptr)
            return;
        vke_physics::PhysicsManager::GetPhysicsSystem().RemoveConstraint(constraint);
        constraint = nullptr;
    }
    template <typename Settings>
    void JointComponent<Settings>::loadConstraint()
    {
        if (constraint != nullptr || data.body2 == entt::null)
            return;
        auto *body2 = registry->try_get<RigidBody>(data.body2);
        auto *body1 = data.body1 == entt::null ? nullptr : registry->try_get<RigidBody>(data.body1);
        if (!body2 || (data.body1 != entt::null && !body1))
            return;
        Joint *joint1 = nullptr, *joint2 = nullptr;
        if (data.joint1 != entt::null)
        {
            joint1 = registry->try_get<HingeJoint>(data.joint1);
            joint2 = FindJoint(*registry, data.joint2, Settings::Component == vke_common::ComponentType::GearJoint ? vke_common::ComponentType::HingeJoint : vke_common::ComponentType::SliderJoint);
            if (!joint1 || !joint2 || !joint1->GetConstraint() || !joint2->GetConstraint())
                return;
        }
        auto &system = vke_physics::PhysicsManager::GetPhysicsSystem();
        JPH::BodyID ids[] = {body1 ? body1->bodyID : JPH::BodyID{}, body2->bodyID};
        {
            JPH::BodyLockMultiWrite lock(system.GetBodyLockInterface(), ids, 2);
            JPH::Body &a = body1 ? *lock.GetBody(0) : JPH::Body::sFixedToWorld;
            JPH::Body &b = *lock.GetBody(1);
            if (!a.IsDynamic() && !b.IsDynamic())
                return;
            [&](const auto &source)
            {
                typename std::decay_t<decltype(source)>::NativeSettings s;
                source.FillSettings(s);
                s.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
                auto point = [](JPH::RVec3 p, const JPH::Body &body)
                { return p - JPH::RVec3(body.GetShape()->GetCenterOfMass()); };
                auto point1 = [&](JPH::RVec3 p)
                { return body1 ? point(p, a) : p; };
                if constexpr (requires { s.mPoint1; })
                {
                    s.mPoint1 = point1(s.mPoint1);
                    s.mPoint2 = point(s.mPoint2, b);
                }
                if constexpr (requires { s.mPosition1; })
                {
                    s.mPosition1 = point1(s.mPosition1);
                    s.mPosition2 = point(s.mPosition2, b);
                }
                if constexpr (requires { s.mBodyPoint1; })
                {
                    s.mBodyPoint1 = point1(s.mBodyPoint1);
                    s.mBodyPoint2 = point(s.mBodyPoint2, b);
                }
                if constexpr (requires { s.mMinDistance; })
                {
                    const float distance = float((a.GetCenterOfMassTransform() * s.mPoint1 - b.GetCenterOfMassTransform() * s.mPoint2).Length());
                    if (s.mMinDistance < 0)
                        s.mMinDistance = distance;
                    if (s.mMaxDistance < 0)
                        s.mMaxDistance = distance;
                    if (s.mMinDistance > s.mMaxDistance)
                        return;
                }
                if constexpr (requires { s.mMinLength; })
                {
                    const float length = float((a.GetCenterOfMassTransform() * s.mBodyPoint1 - s.mFixedPoint1).Length()) +
                                         s.mRatio * float((b.GetCenterOfMassTransform() * s.mBodyPoint2 - s.mFixedPoint2).Length());
                    if (s.mMinLength < 0)
                        s.mMinLength = length;
                    if (s.mMaxLength < 0)
                        s.mMaxLength = length;
                    if (s.mMinLength > s.mMaxLength)
                        return;
                }
                constraint = s.Create(a, b);
            }(data.settings);
        }
        if (!constraint)
            return;
        if (joint1)
        {
            if (Settings::Component == vke_common::ComponentType::GearJoint)
                static_cast<JPH::GearConstraint *>(constraint.GetPtr())->SetConstraints(joint1->GetConstraint(), joint2->GetConstraint());
            else
                static_cast<JPH::RackAndPinionConstraint *>(constraint.GetPtr())->SetConstraints(joint1->GetConstraint(), joint2->GetConstraint());
        }
        applyMotor();
        system.AddConstraint(constraint);
        system.GetBodyInterface().ActivateConstraint(constraint);
    }
    void Joint::SetEnabled(bool enabled)
    {
        commonSettings().mEnabled = enabled;
        if (constraint)
        {
            constraint->SetEnabled(enabled);
            if (enabled)
                vke_physics::PhysicsManager::GetBodyInterface().ActivateConstraint(constraint);
        }
    }
    template <typename Settings>
    Result<void> JointComponent<Settings>::SetMotor(const JointMotorData &value)
        requires Settings::HasMotor
    {
        if (auto valid = data.SetMotor(value); !valid)
            return valid;
        applyMotor();
        if (constraint)
            vke_physics::PhysicsManager::GetBodyInterface().ActivateConstraint(constraint);
        return {};
    }
    template <typename Settings>
    void JointComponent<Settings>::applyMotor()
    {
        if constexpr (Settings::HasMotor)
        {
            if (!constraint)
                return;
            const auto &m = data.motor;
            if constexpr (std::is_same_v<Settings, HingeJointSettings>)
            {
                auto &c = *static_cast<JPH::HingeConstraint *>(constraint.GetPtr());
                c.SetMotorState(m.states[0]);
                c.SetTargetAngle(m.targetPosition.GetX());
                c.SetTargetAngularVelocity(m.targetAngularVelocity.GetX());
            }
            else if constexpr (std::is_same_v<Settings, SliderJointSettings>)
            {
                auto &c = *static_cast<JPH::SliderConstraint *>(constraint.GetPtr());
                c.SetMotorState(m.states[0]);
                c.SetTargetPosition(m.targetPosition.GetX());
                c.SetTargetVelocity(m.targetVelocity.GetX());
            }
            else if constexpr (std::is_same_v<Settings, SwingTwistJointSettings>)
            {
                auto &c = *static_cast<JPH::SwingTwistConstraint *>(constraint.GetPtr());
                c.SetSwingMotorState(m.states[0]);
                c.SetTwistMotorState(m.states[1]);
                c.SetTargetOrientationCS(m.targetOrientation);
                c.SetTargetAngularVelocityCS(m.targetAngularVelocity);
            }
            else if constexpr (std::is_same_v<Settings, SixDOFJointSettings>)
            {
                auto &c = *static_cast<JPH::SixDOFConstraint *>(constraint.GetPtr());
                for (int i = 0; i < 6; ++i)
                    c.SetMotorState(static_cast<JPH::SixDOFConstraint::EAxis>(i), m.states[i]);
                c.SetTargetPositionCS(m.targetPosition);
                c.SetTargetOrientationCS(m.targetOrientation);
                c.SetTargetVelocityCS(m.targetVelocity);
                c.SetTargetAngularVelocityCS(m.targetAngularVelocity);
            }
        }
    }

    Joint *FindJoint(entt::registry &registry, entt::entity entity, vke_common::ComponentType type)
    {
        switch (type)
        {
        case vke_common::ComponentType::FixedJoint:
            return registry.try_get<FixedJoint>(entity);
        case vke_common::ComponentType::PointJoint:
            return registry.try_get<PointJoint>(entity);
        case vke_common::ComponentType::HingeJoint:
            return registry.try_get<HingeJoint>(entity);
        case vke_common::ComponentType::SliderJoint:
            return registry.try_get<SliderJoint>(entity);
        case vke_common::ComponentType::DistanceJoint:
            return registry.try_get<DistanceJoint>(entity);
        case vke_common::ComponentType::ConeJoint:
            return registry.try_get<ConeJoint>(entity);
        case vke_common::ComponentType::SwingTwistJoint:
            return registry.try_get<SwingTwistJoint>(entity);
        case vke_common::ComponentType::SixDOFJoint:
            return registry.try_get<SixDOFJoint>(entity);
        case vke_common::ComponentType::GearJoint:
            return registry.try_get<GearJoint>(entity);
        case vke_common::ComponentType::RackAndPinionJoint:
            return registry.try_get<RackAndPinionJoint>(entity);
        case vke_common::ComponentType::PulleyJoint:
            return registry.try_get<PulleyJoint>(entity);
        default:
            return nullptr;
        }
    }

    template struct JointData<FixedJointSettings>;
    template class JointComponent<FixedJointSettings>;
    template struct JointData<PointJointSettings>;
    template class JointComponent<PointJointSettings>;
    template struct JointMotorStorage<HingeJointSettings>;
    template struct JointData<HingeJointSettings>;
    template class JointComponent<HingeJointSettings>;
    template struct JointMotorStorage<SliderJointSettings>;
    template struct JointData<SliderJointSettings>;
    template class JointComponent<SliderJointSettings>;
    template struct JointData<DistanceJointSettings>;
    template class JointComponent<DistanceJointSettings>;
    template struct JointData<ConeJointSettings>;
    template class JointComponent<ConeJointSettings>;
    template struct JointMotorStorage<SwingTwistJointSettings>;
    template struct JointData<SwingTwistJointSettings>;
    template class JointComponent<SwingTwistJointSettings>;
    template struct JointMotorStorage<SixDOFJointSettings>;
    template struct JointData<SixDOFJointSettings>;
    template class JointComponent<SixDOFJointSettings>;
    template struct JointData<GearJointSettings>;
    template class JointComponent<GearJointSettings>;
    template struct JointData<RackAndPinionJointSettings>;
    template class JointComponent<RackAndPinionJointSettings>;
    template struct JointData<PulleyJointSettings>;
    template class JointComponent<PulleyJointSettings>;

}
