using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace vkEngine.EngineCore
{
    [StructLayout(LayoutKind.Sequential)]
    public struct JointEntityPair
    {
        public uint First, Second;
        public JointEntityPair(uint first, uint second) { First = first; Second = second; }
    }

    public enum JointAxis { TranslationX, TranslationY, TranslationZ, RotationX, RotationY, RotationZ }
    [StructLayout(LayoutKind.Sequential)]
    public struct JointLimits
    {
        public float Min, Max;
        public JointLimits(float min, float max) { Min = min; Max = max; }
    }
    [StructLayout(LayoutKind.Sequential)]
    public struct JointVectorLimits
    {
        public NVec3 Min, Max;
        public JointVectorLimits(NVec3 min, NVec3 max) { Min = min; Max = max; }
    }

    public enum JointMotorMode { Off, Velocity, Position }
    public enum JointSpringMode { FrequencyAndDamping, StiffnessAndDamping }
    public enum JointSwingType { Cone, Pyramid }

    [StructLayout(LayoutKind.Sequential)]
    public struct JointPoint
    {
        public double X, Y, Z;
        public JointPoint(double x, double y, double z) { X = x; Y = y; Z = z; }
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct JointCommonSettings
    {
        private int enabled;
        public uint ConstraintPriority, NumVelocityStepsOverride, NumPositionStepsOverride;
        public float DrawConstraintSize;
        public ulong UserData;
        public bool Enabled { readonly get => enabled != 0; set => enabled = value ? 1 : 0; }
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct JointSpringSettings
    {
        public JointSpringMode Mode;
        // Frequency in FrequencyAndDamping mode; stiffness in StiffnessAndDamping mode.
        public float FrequencyOrStiffness;
        public float Damping;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct JointMotorSettings
    {
        public JointSpringSettings SpringSettings;
        public float MinForceLimit, MaxForceLimit, MinTorqueLimit, MaxTorqueLimit;
    }

    [InlineArray(3)] public struct JointSpringSettings3 { private JointSpringSettings element; }
    [InlineArray(6)] public struct JointMotorSettings6 { private JointMotorSettings element; }
    [InlineArray(6)] public struct JointAxisValues { private float element; }

    [StructLayout(LayoutKind.Sequential)]
    public struct FixedJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Point1;
        public NVec3 AxisX1;
        public NVec3 AxisY1;
        public JointPoint Point2;
        public NVec3 AxisX2;
        public NVec3 AxisY2;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct PointJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Point1;
        public JointPoint Point2;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct HingeJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Point1;
        public NVec3 HingeAxis1;
        public NVec3 NormalAxis1;
        public JointPoint Point2;
        public NVec3 HingeAxis2;
        public NVec3 NormalAxis2;
        public float LimitsMin;
        public float LimitsMax;
        public JointSpringSettings LimitsSpringSettings;
        public float MaxFrictionTorque;
        public JointMotorSettings MotorSettings;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct SliderJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Point1;
        public NVec3 SliderAxis1;
        public NVec3 NormalAxis1;
        public JointPoint Point2;
        public NVec3 SliderAxis2;
        public NVec3 NormalAxis2;
        public float LimitsMin;
        public float LimitsMax;
        public JointSpringSettings LimitsSpringSettings;
        public float MaxFrictionForce;
        public JointMotorSettings MotorSettings;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct DistanceJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Point1;
        public JointPoint Point2;
        public float MinDistance;
        public float MaxDistance;
        public JointSpringSettings LimitsSpringSettings;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct ConeJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Point1;
        public NVec3 TwistAxis1;
        public JointPoint Point2;
        public NVec3 TwistAxis2;
        public float HalfConeAngle;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct SwingTwistJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Position1;
        public NVec3 TwistAxis1;
        public NVec3 PlaneAxis1;
        public JointPoint Position2;
        public NVec3 TwistAxis2;
        public NVec3 PlaneAxis2;
        public JointSwingType SwingType;
        public float NormalHalfConeAngle;
        public float PlaneHalfConeAngle;
        public float TwistMinAngle;
        public float TwistMaxAngle;
        public float MaxFrictionTorque;
        public JointMotorSettings SwingMotorSettings;
        public JointMotorSettings TwistMotorSettings;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct SixDOFJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint Position1;
        public NVec3 AxisX1;
        public NVec3 AxisY1;
        public JointPoint Position2;
        public NVec3 AxisX2;
        public NVec3 AxisY2;
        public JointAxisValues MaxFriction;
        public JointSwingType SwingType;
        public JointAxisValues LimitMin;
        public JointAxisValues LimitMax;
        public JointSpringSettings3 LimitsSpringSettings;
        public JointMotorSettings6 MotorSettings;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct GearJointSettings
    {
        public uint Body1, Body2;
        public uint Joint1, Joint2;
        public JointCommonSettings Common;
        public NVec3 HingeAxis1;
        public NVec3 HingeAxis2;
        public float Ratio;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct RackAndPinionJointSettings
    {
        public uint Body1, Body2;
        public uint Joint1, Joint2;
        public JointCommonSettings Common;
        public NVec3 HingeAxis;
        public NVec3 SliderAxis;
        public float Ratio;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct PulleyJointSettings
    {
        public uint Body1, Body2;
        public JointCommonSettings Common;
        public JointPoint BodyPoint1;
        public JointPoint FixedPoint1;
        public JointPoint BodyPoint2;
        public JointPoint FixedPoint2;
        public float Ratio;
        public float MinLength;
        public float MaxLength;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct JointInfo
    {
        public ComponentType Type;
        internal int EnabledValue, LoadedValue;
        public uint Body1, Body2, Joint1, Joint2;
        public bool Enabled => EnabledValue != 0;
        public bool IsLoaded => LoadedValue != 0;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct JointMotor
    {
        // SixDOF: TX, TY, TZ, RX, RY, RZ. Hinge/Slider: State0. SwingTwist: swing, twist.
        public JointMotorMode State0, State1, State2, State3, State4, State5;
        public NVec3 TargetPosition;
        public NQuat TargetOrientation;
        public NVec3 TargetVelocity, TargetAngularVelocity;
    }

    public abstract unsafe class Joint
    {
        public const uint World = uint.MaxValue;
        public const uint Unassigned = uint.MaxValue;
        public uint Entity { get; }
        public ComponentType Type { get; }
        private protected Joint(uint entity, ComponentType type) { Entity = entity; Type = type; }
        public JointInfo Info
        {
            get
            {
                JointInfo info;
                if (NativeFunctionRegistry.Functions.GetJointInfo(Entity, (int)Type, &info) == 0)
                    throw new InvalidOperationException($"Entity has no {Type} component.");
                return info;
            }
        }
        public bool Enabled
        {
            get => Info.Enabled;
            set
            {
                if (NativeFunctionRegistry.Functions.SetJointEnabled(Entity, (int)Type, value ? 1 : 0) == 0)
                    throw new InvalidOperationException($"Entity has no {Type} component.");
            }
        }
        public uint ConstraintPriority
        {
            get
            {
                uint value;
                Check(NativeFunctionRegistry.Functions.GetJointConstraintPriority(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointConstraintPriority(Entity, (int)Type, value)); }
        }

        public uint NumVelocityStepsOverride
        {
            get
            {
                uint value;
                Check(NativeFunctionRegistry.Functions.GetJointNumVelocityStepsOverride(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointNumVelocityStepsOverride(Entity, (int)Type, value)); }
        }

        public uint NumPositionStepsOverride
        {
            get
            {
                uint value;
                Check(NativeFunctionRegistry.Functions.GetJointNumPositionStepsOverride(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointNumPositionStepsOverride(Entity, (int)Type, value)); }
        }

        public float DrawConstraintSize
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointDrawConstraintSize(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointDrawConstraintSize(Entity, (int)Type, value)); }
        }

        public ulong UserData
        {
            get
            {
                ulong value;
                Check(NativeFunctionRegistry.Functions.GetJointUserData(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointUserData(Entity, (int)Type, value)); }
        }

        public bool IsLoaded => Info.IsLoaded;
        public void SetBodies(uint body1, uint body2)
        {
            var value = new JointEntityPair(body1, body2);
            Check(NativeFunctionRegistry.Functions.SetJointBodies(Entity, (int)Type, &value));
        }
        private protected void Check(int result)
        {
            if (result == 0) throw new InvalidOperationException($"Invalid {Type} property value, axis, or missing component.");
        }
    }

    public abstract unsafe class Joint<TSettings> : Joint where TSettings : unmanaged
    {
        private protected Joint(uint entity, ComponentType type) : base(entity, type) { }
        // Snapshot for inspection or configuring construction-only attributes.
        public TSettings Settings
        {
            get
            {
                TSettings value;
                if (NativeFunctionRegistry.Functions.GetJointSettings(Entity, (int)Type, &value) == 0)
                    throw new InvalidOperationException($"Entity has no {Type} component.");
                return value;
            }
        }

        // Rebuilds the constraint. Use individual properties for live parameter changes.
        public void Configure(TSettings value)
        {
            Check(NativeFunctionRegistry.Functions.ConfigureJoint(Entity, (int)Type, &value));
        }
    }

    public abstract unsafe class MotorJoint<TSettings> : Joint<TSettings> where TSettings : unmanaged
    {
        private protected MotorJoint(uint entity, ComponentType type) : base(entity, type) { }
        public JointMotor Motor
        {
            get
            {
                JointMotor value;
                if (NativeFunctionRegistry.Functions.GetJointMotor(Entity, (int)Type, &value) == 0)
                    throw new InvalidOperationException($"Entity has no {Type} component.");
                return value;
            }
            set
            {
                if (NativeFunctionRegistry.Functions.SetJointMotor(Entity, (int)Type, &value) == 0)
                    throw new InvalidOperationException("Invalid joint motor settings or missing component.");
            }
        }
    }

    public sealed unsafe class FixedJoint : Joint<FixedJointSettings>
    {
        public FixedJoint(uint entity) : base(entity, ComponentType.FixedJoint) { }


    }

    public sealed unsafe class PointJoint : Joint<PointJointSettings>
    {
        public PointJoint(uint entity) : base(entity, ComponentType.PointJoint) { }

        public JointPoint Point1
        {
            get
            {
                JointPoint value;
                Check(NativeFunctionRegistry.Functions.GetJointPoint1(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointPoint1(Entity, (int)Type, &value)); }
        }

        public JointPoint Point2
        {
            get
            {
                JointPoint value;
                Check(NativeFunctionRegistry.Functions.GetJointPoint2(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointPoint2(Entity, (int)Type, &value)); }
        }
    }

    public sealed unsafe class HingeJoint : MotorJoint<HingeJointSettings>
    {
        public HingeJoint(uint entity) : base(entity, ComponentType.HingeJoint) { }

        public JointLimits Limits
        {
            get
            {
                JointLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointLimits(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointLimits(Entity, (int)Type, &value)); }
        }
        public void SetLimits(float minimum, float maximum)
            => Limits = new JointLimits(minimum, maximum);

        public JointSpringSettings LimitsSpringSettings
        {
            get
            {
                JointSpringSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointLimitsSpringSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointLimitsSpringSettings(Entity, (int)Type, &value)); }
        }

        public float MaxFrictionTorque
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointMaxFrictionTorque(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMaxFrictionTorque(Entity, (int)Type, value)); }
        }

        public JointMotorSettings MotorSettings
        {
            get
            {
                JointMotorSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointMotorSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMotorSettings(Entity, (int)Type, &value)); }
        }

        public JointMotorMode MotorState
        {
            get
            {
                JointMotorMode value;
                Check(NativeFunctionRegistry.Functions.GetJointMotorState(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMotorState(Entity, (int)Type, value)); }
        }

        public float TargetAngle
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetAngle(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetAngle(Entity, (int)Type, value)); }
        }

        public float TargetAngularVelocity
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetAngularVelocity(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetAngularVelocity(Entity, (int)Type, value)); }
        }
    }

    public sealed unsafe class SliderJoint : MotorJoint<SliderJointSettings>
    {
        public SliderJoint(uint entity) : base(entity, ComponentType.SliderJoint) { }

        public JointLimits Limits
        {
            get
            {
                JointLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointLimits(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointLimits(Entity, (int)Type, &value)); }
        }
        public void SetLimits(float minimum, float maximum)
            => Limits = new JointLimits(minimum, maximum);

        public JointSpringSettings LimitsSpringSettings
        {
            get
            {
                JointSpringSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointLimitsSpringSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointLimitsSpringSettings(Entity, (int)Type, &value)); }
        }

        public float MaxFrictionForce
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointMaxFrictionForce(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMaxFrictionForce(Entity, (int)Type, value)); }
        }

        public JointMotorSettings MotorSettings
        {
            get
            {
                JointMotorSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointMotorSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMotorSettings(Entity, (int)Type, &value)); }
        }

        public JointMotorMode MotorState
        {
            get
            {
                JointMotorMode value;
                Check(NativeFunctionRegistry.Functions.GetJointMotorState(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMotorState(Entity, (int)Type, value)); }
        }

        public float TargetPosition
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetPosition(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetPosition(Entity, (int)Type, value)); }
        }

        public float TargetVelocity
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetVelocity(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetVelocity(Entity, (int)Type, value)); }
        }
    }

    public sealed unsafe class DistanceJoint : Joint<DistanceJointSettings>
    {
        public DistanceJoint(uint entity) : base(entity, ComponentType.DistanceJoint) { }

        public JointLimits Distance
        {
            get
            {
                JointLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointDistance(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointDistance(Entity, (int)Type, &value)); }
        }
        public void SetDistance(float minimum, float maximum)
            => Distance = new JointLimits(minimum, maximum);

        public JointSpringSettings LimitsSpringSettings
        {
            get
            {
                JointSpringSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointLimitsSpringSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointLimitsSpringSettings(Entity, (int)Type, &value)); }
        }
    }

    public sealed unsafe class ConeJoint : Joint<ConeJointSettings>
    {
        public ConeJoint(uint entity) : base(entity, ComponentType.ConeJoint) { }

        public float HalfConeAngle
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointHalfConeAngle(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointHalfConeAngle(Entity, (int)Type, value)); }
        }
    }

    public sealed unsafe class SwingTwistJoint : MotorJoint<SwingTwistJointSettings>
    {
        public SwingTwistJoint(uint entity) : base(entity, ComponentType.SwingTwistJoint) { }

        public float MaxFrictionTorque
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointMaxFrictionTorque(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointMaxFrictionTorque(Entity, (int)Type, value)); }
        }

        public JointMotorSettings SwingMotorSettings
        {
            get
            {
                JointMotorSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointSwingMotorSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointSwingMotorSettings(Entity, (int)Type, &value)); }
        }

        public JointMotorSettings TwistMotorSettings
        {
            get
            {
                JointMotorSettings value;
                Check(NativeFunctionRegistry.Functions.GetJointTwistMotorSettings(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTwistMotorSettings(Entity, (int)Type, &value)); }
        }

        public float NormalHalfConeAngle
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointNormalHalfConeAngle(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointNormalHalfConeAngle(Entity, (int)Type, value)); }
        }

        public float PlaneHalfConeAngle
        {
            get
            {
                float value;
                Check(NativeFunctionRegistry.Functions.GetJointPlaneHalfConeAngle(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointPlaneHalfConeAngle(Entity, (int)Type, value)); }
        }

        public JointLimits TwistLimits
        {
            get
            {
                JointLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointTwistLimits(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTwistLimits(Entity, (int)Type, &value)); }
        }
        public void SetTwistLimits(float minimum, float maximum)
            => TwistLimits = new JointLimits(minimum, maximum);

        public JointMotorMode SwingMotorState
        {
            get
            {
                JointMotorMode value;
                Check(NativeFunctionRegistry.Functions.GetJointSwingMotorState(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointSwingMotorState(Entity, (int)Type, value)); }
        }

        public JointMotorMode TwistMotorState
        {
            get
            {
                JointMotorMode value;
                Check(NativeFunctionRegistry.Functions.GetJointTwistMotorState(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTwistMotorState(Entity, (int)Type, value)); }
        }

        public NVec3 TargetAngularVelocityCS
        {
            get
            {
                NVec3 value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetAngularVelocityCS(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetAngularVelocityCS(Entity, (int)Type, &value)); }
        }

        public NQuat TargetOrientationCS
        {
            get
            {
                NQuat value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetOrientationCS(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetOrientationCS(Entity, (int)Type, &value)); }
        }
    }

    public sealed unsafe class SixDOFJoint : MotorJoint<SixDOFJointSettings>
    {
        public SixDOFJoint(uint entity) : base(entity, ComponentType.SixDOFJoint) { }

        public JointVectorLimits TranslationLimits
        {
            get
            {
                JointVectorLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointTranslationLimits(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTranslationLimits(Entity, (int)Type, &value)); }
        }
        public void SetTranslationLimits(NVec3 minimum, NVec3 maximum)
            => TranslationLimits = new JointVectorLimits(minimum, maximum);

        public JointVectorLimits RotationLimits
        {
            get
            {
                JointVectorLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointRotationLimits(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointRotationLimits(Entity, (int)Type, &value)); }
        }
        public void SetRotationLimits(NVec3 minimum, NVec3 maximum)
            => RotationLimits = new JointVectorLimits(minimum, maximum);

        public JointSpringSettings GetLimitsSpringSettings(JointAxis axis)
        {
            JointSpringSettings value;
            Check(NativeFunctionRegistry.Functions.GetJointAxisLimitsSpringSettings(Entity, (int)Type, (uint)axis, &value));
            return value;
        }
        public void SetLimitsSpringSettings(JointAxis axis, JointSpringSettings value)
        {
            Check(NativeFunctionRegistry.Functions.SetJointAxisLimitsSpringSettings(Entity, (int)Type, (uint)axis, &value));
        }

        public float GetMaxFriction(JointAxis axis)
        {
            float value;
            Check(NativeFunctionRegistry.Functions.GetJointMaxFriction(Entity, (int)Type, (uint)axis, &value));
            return value;
        }
        public void SetMaxFriction(JointAxis axis, float value)
        {
            Check(NativeFunctionRegistry.Functions.SetJointMaxFriction(Entity, (int)Type, (uint)axis, value));
        }

        public JointMotorSettings GetMotorSettings(JointAxis axis)
        {
            JointMotorSettings value;
            Check(NativeFunctionRegistry.Functions.GetJointAxisMotorSettings(Entity, (int)Type, (uint)axis, &value));
            return value;
        }
        public void SetMotorSettings(JointAxis axis, JointMotorSettings value)
        {
            Check(NativeFunctionRegistry.Functions.SetJointAxisMotorSettings(Entity, (int)Type, (uint)axis, &value));
        }

        public JointMotorMode GetMotorState(JointAxis axis)
        {
            JointMotorMode value;
            Check(NativeFunctionRegistry.Functions.GetJointAxisMotorState(Entity, (int)Type, (uint)axis, &value));
            return value;
        }
        public void SetMotorState(JointAxis axis, JointMotorMode value)
        {
            Check(NativeFunctionRegistry.Functions.SetJointAxisMotorState(Entity, (int)Type, (uint)axis, value));
        }

        public NVec3 TargetPositionCS
        {
            get
            {
                NVec3 value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetPositionCS(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetPositionCS(Entity, (int)Type, &value)); }
        }

        public NVec3 TargetVelocityCS
        {
            get
            {
                NVec3 value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetVelocityCS(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetVelocityCS(Entity, (int)Type, &value)); }
        }

        public NVec3 TargetAngularVelocityCS
        {
            get
            {
                NVec3 value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetAngularVelocityCS(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetAngularVelocityCS(Entity, (int)Type, &value)); }
        }

        public NQuat TargetOrientationCS
        {
            get
            {
                NQuat value;
                Check(NativeFunctionRegistry.Functions.GetJointTargetOrientationCS(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointTargetOrientationCS(Entity, (int)Type, &value)); }
        }
    }

    public sealed unsafe class GearJoint : Joint<GearJointSettings>
    {
        public GearJoint(uint entity) : base(entity, ComponentType.GearJoint) { }
        public void SetConstraints(uint joint1, uint joint2)
        {
            var value = new JointEntityPair(joint1, joint2);
            Check(NativeFunctionRegistry.Functions.SetJointConstraints(Entity, (int)Type, &value));
        }



    }

    public sealed unsafe class RackAndPinionJoint : Joint<RackAndPinionJointSettings>
    {
        public RackAndPinionJoint(uint entity) : base(entity, ComponentType.RackAndPinionJoint) { }
        public void SetConstraints(uint joint1, uint joint2)
        {
            var value = new JointEntityPair(joint1, joint2);
            Check(NativeFunctionRegistry.Functions.SetJointConstraints(Entity, (int)Type, &value));
        }



    }

    public sealed unsafe class PulleyJoint : Joint<PulleyJointSettings>
    {
        public PulleyJoint(uint entity) : base(entity, ComponentType.PulleyJoint) { }

        public JointLimits Length
        {
            get
            {
                JointLimits value;
                Check(NativeFunctionRegistry.Functions.GetJointLength(Entity, (int)Type, &value));
                return value;
            }
            set { Check(NativeFunctionRegistry.Functions.SetJointLength(Entity, (int)Type, &value)); }
        }
        public void SetLength(float minimum, float maximum)
            => Length = new JointLimits(minimum, maximum);
    }

}
