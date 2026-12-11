#include <editor/editor.hpp>
#include <editor/physics_shape_editor.hpp>
#include <editor/rigidbody_editor.hpp>
#include <component/rigidbody.hpp>
#include <physics/physics.hpp>
#include <algorithm>

namespace vke_editor
{
    static void DrawReadOnlyUInt(const char *label, uint32_t value)
    {
        int displayValue = static_cast<int>(value);
        ImGui::BeginDisabled();
        ImGui::InputInt(label, &displayValue);
        ImGui::EndDisabled();
    }

    void Editor::drawRigidBodyComponent()
    {
        if (selectedEntity == entt::null ||
            !sceneManager->registry.all_of<vke_component::RigidBody>(selectedEntity))
            return;

        if (!ImGui::TreeNodeEx("RigidBody", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        vke_component::RigidBody &body = sceneManager->registry.get<vke_component::RigidBody>(selectedEntity);
        JPH::BodyInterface &bodyInterface = vke_physics::PhysicsManager::GetBodyInterface();
        auto settings = body.GetSettings();
        const JPH::EMotionType currentMotionType = settings.mMotionType;

        bool interpolate = body.IsInterpolationEnabled();
        if (ImGui::Checkbox("Interpolate", &interpolate))
            body.SetInterpolationEnabled(interpolate);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Smooth rendering between physics updates; adds one physics step of display latency.");

        const uint32_t objectLayer = settings.mObjectLayer;
        DrawReadOnlyUInt("Object Layer", objectLayer);

        if (auto shape = drawPhysicsShapeAssetPicker(body.shapeAsset))
        {
            if (auto result = body.SetShapeAsset(shape); result)
                settings.SetShape(shape->shapeRef.GetPtr());
            else
                VKE_LOG_ERROR("Cannot set shape: {}", result.error())
        }

        float restitution = settings.mRestitution;
        if (ImGui::InputFloat("Restitution", &restitution, 0.05f, 0.25f, "%.3f"))
        {
            bodyInterface.SetRestitution(body.bodyID, std::max(restitution, 0.0f));
        }

        float friction = settings.mFriction;
        if (ImGui::InputFloat("Friction", &friction, 0.05f, 0.25f, "%.3f"))
        {
            bodyInterface.SetFriction(body.bodyID, std::max(friction, 0.0f));
        }

        float gravityFactor = settings.mGravityFactor;
        if (ImGui::InputFloat("Gravity Factor", &gravityFactor, 0.05f, 0.25f, "%.3f"))
        {
            body.SetGravityFactor(gravityFactor);
        }

        bool hasMassOverride = body.HasMassOverride();
        float mass = body.GetMassOverride();
        if (ImGui::Checkbox("Override Mass", &hasMassOverride))
        {
            if (hasMassOverride && mass <= 0.0f)
                mass = settings.GetShape()->MustBeStatic() ? 1.0f : settings.GetMassProperties().mMass;
            if (hasMassOverride)
                mass = std::max(mass, 0.001f);
            body.SetMassOverride(hasMassOverride, mass);
        }

        ImGui::BeginDisabled(!hasMassOverride);
        if (ImGui::InputFloat("Mass", &mass, 0.1f, 1.0f, "%.3f"))
            body.SetMassOverride(true, std::max(mass, 0.001f));
        ImGui::EndDisabled();

        int motionType = static_cast<int>(currentMotionType);
        const char *motionTypeItems[] = {"Static", "Kinematic", "Dynamic"};
        const bool editMode = EditorStateManager::GetState() == EditorState::Edit;
        const bool staticLocked = !editMode && currentMotionType == JPH::EMotionType::Static;
        ImGui::BeginDisabled(staticLocked);
        if (ImGui::Combo("Motion Type", &motionType, motionTypeItems, IM_ARRAYSIZE(motionTypeItems)))
        {
            const auto newMotionType = static_cast<JPH::EMotionType>(motionType);
            if (editMode)
            {
                if (auto result = RebuildRigidBodyMotionType(body, newMotionType); !result)
                    vke_common::Logger::Warn("Cannot change rigid body motion type: {}", result.error());
            }
            else if (auto result = vke_physics::PhysicsManager::SetMotionType(body.bodyID, newMotionType, JPH::EActivation::Activate); !result)
                VKE_LOG_ERROR("Cannot change motion type: {}", result.error())
            settings = body.GetSettings();
        }
        ImGui::EndDisabled();
        if (staticLocked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Static rigid bodies remain static during a run. Stop the run to edit the type.");

        int motionQuality = static_cast<int>(settings.mMotionQuality);
        const char *motionQualityItems[] = {"Discrete", "LinearCast"};
        if (ImGui::Combo("Motion Quality", &motionQuality, motionQualityItems, IM_ARRAYSIZE(motionQualityItems)))
        {
            motionQuality = std::clamp(motionQuality, 0, 1);
            body.SetMotionQuality(static_cast<JPH::EMotionQuality>(motionQuality));
        }

        ImGui::TreePop();
    }
}
