#include <editor/editor.hpp>
#include <component/joint.hpp>

namespace vke_editor
{
    namespace
    {
        template <typename T>
        bool DrawField(const char *name, T &value)
        {
            if constexpr (std::is_same_v<T, bool>)
                return ImGui::Checkbox(name, &value);
            else if constexpr (std::is_same_v<T, float>)
                return ImGui::InputFloat(name, &value, 0, 0, "%.3f");
            else if constexpr (std::is_integral_v<T>)
                return ImGui::InputScalar(name, sizeof(T) == 8 ? ImGuiDataType_U64 : ImGuiDataType_U32, &value, nullptr, nullptr, nullptr);
            else if constexpr (std::is_same_v<T, JPH::Vec3>)
            {
                float v[] = {value.GetX(), value.GetY(), value.GetZ()};
                if (!ImGui::InputFloat3(name, v, "%.3f"))
                    return false;
                value = T(v[0], v[1], v[2]);
                return true;
            }
            else if constexpr (std::is_same_v<T, JPH::RVec3>)
            {
                double v[] = {value.GetX(), value.GetY(), value.GetZ()};
                if (!ImGui::InputScalarN(name, ImGuiDataType_Double, v, 3, nullptr, nullptr, "%.6f"))
                    return false;
                value = T(v[0], v[1], v[2]);
                return true;
            }
            else if constexpr (std::is_same_v<T, JPH::Quat>)
            {
                float v[] = {value.GetX(), value.GetY(), value.GetZ(), value.GetW()};
                if (!ImGui::InputFloat4(name, v, "%.3f"))
                    return false;
                const JPH::Quat q(v[0], v[1], v[2], v[3]);
                value = q.LengthSq() > 0 ? q.Normalized() : q;
                return true;
            }
            else if constexpr (std::is_enum_v<T>)
            {
                int v = static_cast<int>(value);
                const char *items;
                if constexpr (std::is_same_v<T, JPH::ESpringMode>)
                    items = "Frequency and damping\0Stiffness and damping\0";
                else if constexpr (std::is_same_v<T, JPH::ESwingType>)
                    items = "Cone\0Pyramid\0";
                else
                    items = "Off\0Velocity\0Position\0";
                if (!ImGui::Combo(name, &v, items))
                    return false;
                value = static_cast<T>(v);
                return true;
            }
            else if constexpr (std::is_same_v<T, std::pair<float, float>>)
            {
                float v[] = {value.first, value.second};
                if (!ImGui::InputFloat2(name, v, "%.3f"))
                    return false;
                value = {v[0], v[1]};
                return true;
            }
            else
            {
                bool changed = false;
                if (ImGui::TreeNode(name))
                {
                    if constexpr (std::is_same_v<T, std::pair<JPH::Vec3, JPH::Vec3>>)
                    {
                        changed |= DrawField("Minimum", value.first);
                        changed |= DrawField("Maximum", value.second);
                    }
                    else if constexpr (std::is_same_v<T, JPH::SpringSettings>)
                    {
                        changed |= DrawField("mode", value.mMode);
                        changed |= DrawField(value.mMode == JPH::ESpringMode::FrequencyAndDamping ? "frequency" : "stiffness", value.mFrequency);
                        changed |= DrawField("damping", value.mDamping);
                    }
                    else if constexpr (std::is_same_v<T, JPH::MotorSettings>)
                    {
                        changed |= DrawField("springSettings", value.mSpringSettings);
                        changed |= DrawField("minForceLimit", value.mMinForceLimit);
                        changed |= DrawField("maxForceLimit", value.mMaxForceLimit);
                        changed |= DrawField("minTorqueLimit", value.mMinTorqueLimit);
                        changed |= DrawField("maxTorqueLimit", value.mMaxTorqueLimit);
                    }
                    ImGui::TreePop();
                }
                return changed;
            }
        }

        template <typename Joint, typename Report>
        void drawConstructionFields(Joint &joint, Report report)
        {
            using Settings = typename Joint::SettingsType;
            auto field = [&](const char *name, auto member, JPH::Vec3 Settings::*partner = nullptr)
            {
                const auto &current = joint.GetData();
                auto value = current.settings.*member;
                if (!DrawField(name, value))
                    return;
                auto updated = current;
                if constexpr (std::is_same_v<decltype(value), JPH::Vec3>)
                {
                    value = value.NormalizedOr(JPH::Vec3::sZero());
                    if (partner && value.LengthSq() > 0)
                    {
                        const auto rotation = JPH::Quat::sFromTo(current.settings.*member, value);
                        updated.settings.*partner = rotation * (current.settings.*partner);
                    }
                }
                updated.settings.*member = value;
                report(joint.ApplyData(updated));
            };
            if constexpr (requires { &Settings::mPoint1; } && !std::is_same_v<Settings, vke_component::PointJointSettings>)
            {
                field("point1", &Settings::mPoint1);
                field("point2", &Settings::mPoint2);
            }
            if constexpr (requires { &Settings::mPosition1; })
            {
                field("position1", &Settings::mPosition1);
                field("position2", &Settings::mPosition2);
            }
            auto frame = [&](const char *axisName, auto axis, const char *normalName, auto normal)
            {
                field(axisName, axis, normal);
                field(normalName, normal, axis);
            };
            if constexpr (requires { &Settings::mAxisX1; })
            {
                frame("axisX1", &Settings::mAxisX1, "axisY1", &Settings::mAxisY1);
                frame("axisX2", &Settings::mAxisX2, "axisY2", &Settings::mAxisY2);
            }
            if constexpr (requires { &Settings::mHingeAxis1; })
            {
                if constexpr (requires { &Settings::mNormalAxis1; })
                {
                    frame("hingeAxis1", &Settings::mHingeAxis1, "normalAxis1", &Settings::mNormalAxis1);
                    frame("hingeAxis2", &Settings::mHingeAxis2, "normalAxis2", &Settings::mNormalAxis2);
                }
                else
                {
                    field("hingeAxis1", &Settings::mHingeAxis1);
                    field("hingeAxis2", &Settings::mHingeAxis2);
                }
            }
            if constexpr (requires { &Settings::mSliderAxis1; })
            {
                frame("sliderAxis1", &Settings::mSliderAxis1, "normalAxis1", &Settings::mNormalAxis1);
                frame("sliderAxis2", &Settings::mSliderAxis2, "normalAxis2", &Settings::mNormalAxis2);
            }
            if constexpr (requires { &Settings::mTwistAxis1; })
            {
                if constexpr (requires { &Settings::mPlaneAxis1; })
                {
                    frame("twistAxis1", &Settings::mTwistAxis1, "planeAxis1", &Settings::mPlaneAxis1);
                    frame("twistAxis2", &Settings::mTwistAxis2, "planeAxis2", &Settings::mPlaneAxis2);
                }
                else
                {
                    field("twistAxis1", &Settings::mTwistAxis1);
                    field("twistAxis2", &Settings::mTwistAxis2);
                }
            }
            if constexpr (requires { &Settings::mHingeAxis; })
            {
                field("hingeAxis", &Settings::mHingeAxis);
                field("sliderAxis", &Settings::mSliderAxis);
            }
            if constexpr (requires { &Settings::mRatio; })
                field("ratio", &Settings::mRatio);
            if constexpr (requires { &Settings::mBodyPoint1; })
            {
                field("bodyPoint1", &Settings::mBodyPoint1);
                field("bodyPoint2", &Settings::mBodyPoint2);
                field("fixedPoint1", &Settings::mFixedPoint1);
                field("fixedPoint2", &Settings::mFixedPoint2);
            }
            if constexpr (requires { &Settings::mSwingType; })
                field("swingType", &Settings::mSwingType);
        }
    }

    void Editor::drawJointComponent()
    {
        auto drawJoint = [&]<typename Joint>()
        {
            auto *joint = sceneManager->registry.try_get<Joint>(selectedEntity);
            if (!joint || !ImGui::TreeNodeEx(Joint::Name, ImGuiTreeNodeFlags_DefaultOpen))
                return;
            ImGui::TextUnformatted(joint->GetConstraint() ? "Constraint loaded" : "Constraint not loaded");
            ImGui::TextDisabled("Angles: radians. Lengths: meters.");
            auto apply = [](vke_common::Result<void> result)
            {
                if (!result)
                    VKE_LOG_ERROR("Cannot edit {}: {}", Joint::Name, result.error());
            };
            bool enabled = joint->GetCommonSettings().mEnabled;
            if (DrawField("Enabled", enabled))
                joint->SetEnabled(enabled);
            if constexpr (requires { joint->GetConstraintPriority(); })
            {
                auto value = joint->GetConstraintPriority();
                if (DrawField("ConstraintPriority", value))
                    apply(joint->SetConstraintPriority(value));
            }
            if constexpr (requires { joint->GetNumVelocityStepsOverride(); })
            {
                auto value = joint->GetNumVelocityStepsOverride();
                if (DrawField("NumVelocityStepsOverride", value))
                    apply(joint->SetNumVelocityStepsOverride(value));
            }
            if constexpr (requires { joint->GetNumPositionStepsOverride(); })
            {
                auto value = joint->GetNumPositionStepsOverride();
                if (DrawField("NumPositionStepsOverride", value))
                    apply(joint->SetNumPositionStepsOverride(value));
            }
            if constexpr (requires { joint->GetDrawConstraintSize(); })
            {
                auto value = joint->GetDrawConstraintSize();
                if (DrawField("DrawConstraintSize", value))
                    apply(joint->SetDrawConstraintSize(value));
            }
            if constexpr (requires { joint->GetUserData(); })
            {
                auto value = joint->GetUserData();
                if (DrawField("UserData", value))
                    apply(joint->SetUserData(value));
            }
            if constexpr (requires { joint->GetPoint1(); })
            {
                auto value = joint->GetPoint1();
                if (DrawField("Point1", value))
                    apply(joint->SetPoint1(value));
            }
            if constexpr (requires { joint->GetPoint2(); })
            {
                auto value = joint->GetPoint2();
                if (DrawField("Point2", value))
                    apply(joint->SetPoint2(value));
            }
            if constexpr (requires { joint->GetLimits(); })
            {
                auto value = joint->GetLimits();
                if (DrawField("Limits", value))
                    apply(joint->SetLimits(value.first, value.second));
            }
            if constexpr (requires { joint->GetDistance(); })
            {
                auto value = joint->GetDistance();
                if (DrawField("Distance", value))
                    apply(joint->SetDistance(value.first, value.second));
            }
            if constexpr (requires { joint->GetLength(); })
            {
                auto value = joint->GetLength();
                if (DrawField("Length", value))
                    apply(joint->SetLength(value.first, value.second));
            }
            if constexpr (requires { joint->GetLimitsSpringSettings(); })
            {
                auto value = joint->GetLimitsSpringSettings();
                if (DrawField("LimitsSpringSettings", value))
                    apply(joint->SetLimitsSpringSettings(value));
            }
            if constexpr (requires { joint->GetMaxFrictionTorque(); })
            {
                auto value = joint->GetMaxFrictionTorque();
                if (DrawField("MaxFrictionTorque", value))
                    apply(joint->SetMaxFrictionTorque(value));
            }
            if constexpr (requires { joint->GetMaxFrictionForce(); })
            {
                auto value = joint->GetMaxFrictionForce();
                if (DrawField("MaxFrictionForce", value))
                    apply(joint->SetMaxFrictionForce(value));
            }
            if constexpr (requires { joint->GetMotorSettings(); })
            {
                auto value = joint->GetMotorSettings();
                if (DrawField("MotorSettings", value))
                    apply(joint->SetMotorSettings(value));
            }
            if constexpr (requires { joint->GetSwingMotorSettings(); })
            {
                auto value = joint->GetSwingMotorSettings();
                if (DrawField("SwingMotorSettings", value))
                    apply(joint->SetSwingMotorSettings(value));
            }
            if constexpr (requires { joint->GetTwistMotorSettings(); })
            {
                auto value = joint->GetTwistMotorSettings();
                if (DrawField("TwistMotorSettings", value))
                    apply(joint->SetTwistMotorSettings(value));
            }
            if constexpr (requires { joint->GetHalfConeAngle(); })
            {
                auto value = joint->GetHalfConeAngle();
                if (DrawField("HalfConeAngle", value))
                    apply(joint->SetHalfConeAngle(value));
            }
            if constexpr (requires { joint->GetNormalHalfConeAngle(); })
            {
                auto value = joint->GetNormalHalfConeAngle();
                if (DrawField("NormalHalfConeAngle", value))
                    apply(joint->SetNormalHalfConeAngle(value));
            }
            if constexpr (requires { joint->GetPlaneHalfConeAngle(); })
            {
                auto value = joint->GetPlaneHalfConeAngle();
                if (DrawField("PlaneHalfConeAngle", value))
                    apply(joint->SetPlaneHalfConeAngle(value));
            }
            if constexpr (requires { joint->GetTwistLimits(); })
            {
                auto value = joint->GetTwistLimits();
                if (DrawField("TwistLimits", value))
                    apply(joint->SetTwistLimits(value.first, value.second));
            }
            if constexpr (requires { joint->GetTranslationLimits(); })
            {
                auto value = joint->GetTranslationLimits();
                if (DrawField("TranslationLimits", value))
                    apply(joint->SetTranslationLimits(value.first, value.second));
            }
            if constexpr (requires { joint->GetRotationLimits(); })
            {
                const auto previous = joint->GetRotationLimits();
                auto value = previous;
                if (DrawField("RotationLimits", value))
                {
                    if (joint->GetData().settings.mSwingType == JPH::ESwingType::Cone)
                    {
                        for (int axis = 1; axis < 3; ++axis)
                        {
                            if (value.first[axis] < value.second[axis])
                            {
                                if (value.first[axis] != previous.first[axis])
                                    value.second.SetComponent(axis, -value.first[axis]);
                                else if (value.second[axis] != previous.second[axis])
                                    value.first.SetComponent(axis, -value.second[axis]);
                            }
                        }
                    }
                    apply(joint->SetRotationLimits(value.first, value.second));
                }
            }
            if constexpr (requires { joint->GetLimitsSpringSettings(uint32_t{}); })
            {
                if (ImGui::TreeNode("AxisLimitsSpringSettings"))
                {
                    constexpr const char *axes[] = {"TX", "TY", "TZ", "RX", "RY", "RZ"};
                    for (uint32_t axis = 0; axis < 3; ++axis)
                    {
                        auto value = joint->GetLimitsSpringSettings(axis);
                        if (DrawField(axes[axis], value))
                            apply(joint->SetLimitsSpringSettings(axis, value));
                    }
                    ImGui::TreePop();
                }
            }
            if constexpr (requires { joint->GetMaxFriction(uint32_t{}); })
            {
                if (ImGui::TreeNode("MaxFriction"))
                {
                    constexpr const char *axes[] = {"TX", "TY", "TZ", "RX", "RY", "RZ"};
                    for (uint32_t axis = 0; axis < 6; ++axis)
                    {
                        auto value = joint->GetMaxFriction(axis);
                        if (DrawField(axes[axis], value))
                            apply(joint->SetMaxFriction(axis, value));
                    }
                    ImGui::TreePop();
                }
            }
            if constexpr (requires { joint->GetMotorSettings(uint32_t{}); })
            {
                if (ImGui::TreeNode("AxisMotorSettings"))
                {
                    constexpr const char *axes[] = {"TX", "TY", "TZ", "RX", "RY", "RZ"};
                    for (uint32_t axis = 0; axis < 6; ++axis)
                    {
                        auto value = joint->GetMotorSettings(axis);
                        if (DrawField(axes[axis], value))
                            apply(joint->SetMotorSettings(axis, value));
                    }
                    ImGui::TreePop();
                }
            }
            if constexpr (requires { joint->GetMotorState(); })
            {
                auto value = joint->GetMotorState();
                if (DrawField("MotorState", value))
                    apply(joint->SetMotorState(value));
            }
            if constexpr (requires { joint->GetSwingMotorState(); })
            {
                auto value = joint->GetSwingMotorState();
                if (DrawField("SwingMotorState", value))
                    apply(joint->SetSwingMotorState(value));
            }
            if constexpr (requires { joint->GetTwistMotorState(); })
            {
                auto value = joint->GetTwistMotorState();
                if (DrawField("TwistMotorState", value))
                    apply(joint->SetTwistMotorState(value));
            }
            if constexpr (requires { joint->GetMotorState(uint32_t{}); })
            {
                if (ImGui::TreeNode("AxisMotorState"))
                {
                    constexpr const char *axes[] = {"TX", "TY", "TZ", "RX", "RY", "RZ"};
                    for (uint32_t axis = 0; axis < 6; ++axis)
                    {
                        auto value = joint->GetMotorState(axis);
                        if (DrawField(axes[axis], value))
                            apply(joint->SetMotorState(axis, value));
                    }
                    ImGui::TreePop();
                }
            }
            if constexpr (requires { joint->GetTargetAngle(); })
            {
                auto value = joint->GetTargetAngle();
                if (DrawField("TargetAngle", value))
                    apply(joint->SetTargetAngle(value));
            }
            if constexpr (requires { joint->GetTargetAngularVelocity(); })
            {
                auto value = joint->GetTargetAngularVelocity();
                if (DrawField("TargetAngularVelocity", value))
                    apply(joint->SetTargetAngularVelocity(value));
            }
            if constexpr (requires { joint->GetTargetPosition(); })
            {
                auto value = joint->GetTargetPosition();
                if (DrawField("TargetPosition", value))
                    apply(joint->SetTargetPosition(value));
            }
            if constexpr (requires { joint->GetTargetVelocity(); })
            {
                auto value = joint->GetTargetVelocity();
                if (DrawField("TargetVelocity", value))
                    apply(joint->SetTargetVelocity(value));
            }
            if constexpr (requires { joint->GetTargetPositionCS(); })
            {
                auto value = joint->GetTargetPositionCS();
                if (DrawField("TargetPositionCS", value))
                    apply(joint->SetTargetPositionCS(value));
            }
            if constexpr (requires { joint->GetTargetVelocityCS(); })
            {
                auto value = joint->GetTargetVelocityCS();
                if (DrawField("TargetVelocityCS", value))
                    apply(joint->SetTargetVelocityCS(value));
            }
            if constexpr (requires { joint->GetTargetAngularVelocityCS(); })
            {
                auto value = joint->GetTargetAngularVelocityCS();
                if (DrawField("TargetAngularVelocityCS", value))
                    apply(joint->SetTargetAngularVelocityCS(value));
            }
            if constexpr (requires { joint->GetTargetOrientationCS(); })
            {
                auto value = joint->GetTargetOrientationCS();
                if (DrawField("TargetOrientationCS", value))
                    apply(joint->SetTargetOrientationCS(value));
            }
            if (ImGui::TreeNode("Connection configuration"))
            {
                const auto &refs = joint->GetReferences();
                auto &registry = sceneManager->registry;
                auto entityName = [&](entt::entity entity, const char *empty) -> const char *
                {
                    if (entity == entt::null)
                        return empty;
                    const auto *object = registry.try_get<vke_common::GameObject>(entity);
                    return object ? object->name.c_str() : "Missing entity";
                };
                auto bodyPicker = [&](const char *label, entt::entity &value, const char *empty)
                {
                    const auto previous = value;
                    if (ImGui::BeginCombo(label, entityName(value, empty)))
                    {
                        if (ImGui::Selectable(empty, value == entt::null))
                            value = entt::null;
                        for (auto entity : registry.view<vke_component::RigidBody, vke_common::GameObject>())
                        {
                            ImGui::PushID(static_cast<int>(entity));
                            if (ImGui::Selectable(entityName(entity, empty), entity == value))
                                value = entity;
                            ImGui::PopID();
                        }
                        ImGui::EndCombo();
                    }
                    return previous != value;
                };
                auto body1 = refs.body1;
                auto body2 = refs.body2;
                if (bodyPicker("Body 1", body1, "World"))
                    apply(joint->SetBodies(body1, refs.body2));
                if (bodyPicker("Body 2", body2, "Unassigned"))
                    apply(joint->SetBodies(refs.body1, body2));
                if constexpr (Joint::Data::IsTransmission())
                {
                    using SecondJoint = std::conditional_t<Joint::Type == vke_common::ComponentType::GearJoint,
                                                           vke_component::HingeJoint, vke_component::SliderJoint>;
                    const std::string preview = refs.joint1 == entt::null ? "None" : std::string(entityName(refs.joint1, "None")) + " / " + entityName(refs.joint2, "None");
                    if (ImGui::BeginCombo("Transmission joints", preview.c_str()))
                    {
                        if (ImGui::Selectable("None", refs.joint1 == entt::null) && refs.joint1 != entt::null)
                            apply(joint->SetConstraints(entt::null, entt::null));
                        auto first = registry.view<vke_component::HingeJoint, vke_common::GameObject>();
                        for (auto entity : first)
                        {
                            if (refs.body1 == entt::null || first.get<vke_component::HingeJoint>(entity).GetReferences().body2 != refs.body1)
                                continue;
                            ImGui::PushID(static_cast<int>(entity));
                            if (ImGui::BeginMenu(entityName(entity, "None")))
                            {
                                auto second = registry.template view<SecondJoint, vke_common::GameObject>();
                                for (auto other : second)
                                {
                                    if (second.template get<SecondJoint>(other).GetReferences().body2 != refs.body2)
                                        continue;
                                    ImGui::PushID(static_cast<int>(other));
                                    const bool selected = refs.joint1 == entity && refs.joint2 == other;
                                    if (ImGui::MenuItem(entityName(other, "None"), nullptr, selected) && !selected)
                                        apply(joint->SetConstraints(entity, other));
                                    ImGui::PopID();
                                }
                                ImGui::EndMenu();
                            }
                            ImGui::PopID();
                        }
                        ImGui::EndCombo();
                    }
                }
                ImGui::TextDisabled("Anchors: body-local origin. Scale is not applied.");
                drawConstructionFields(*joint, apply);
                ImGui::TreePop();
            }
            ImGui::TreePop();
        };
        drawJoint.operator()<vke_component::FixedJoint>();
        drawJoint.operator()<vke_component::PointJoint>();
        drawJoint.operator()<vke_component::HingeJoint>();
        drawJoint.operator()<vke_component::SliderJoint>();
        drawJoint.operator()<vke_component::DistanceJoint>();
        drawJoint.operator()<vke_component::ConeJoint>();
        drawJoint.operator()<vke_component::SwingTwistJoint>();
        drawJoint.operator()<vke_component::SixDOFJoint>();
        drawJoint.operator()<vke_component::GearJoint>();
        drawJoint.operator()<vke_component::RackAndPinionJoint>();
        drawJoint.operator()<vke_component::PulleyJoint>();
    }
}
