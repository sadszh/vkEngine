#ifndef RIGIDBODY_H
#define RIGIDBODY_H

#include <component.hpp>
#include <json_validation.hpp>
#include <utility>
#include <physics/shape.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <component/transform.hpp>
#include <Jolt/Physics/Body/BodyLock.h>

namespace vke_component
{
    struct RigidBodyData
    {
        vke_common::AssetRef<vke_physics::PhyscisShape> shape{vke_common::BUILTIN_PHYSICS_SHAPE_BOX_ID};
        JPH::EMotionType motionType = JPH::EMotionType::Dynamic;
        JPH::EMotionQuality motionQuality = JPH::EMotionQuality::Discrete;
        JPH::ObjectLayer layer = vke_physics::DefaultObjectLayers::MOVING;
        float friction = 0.2f;
        float restitution = 0.0f;
        float gravityFactor = 1.0f;
        bool interpolate = false;
        bool hasMassOverride = false;
        float mass = 0.0f;

        // Call before constructing from JSON; asset checks happen in LoadAssets where applicable.
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            auto result = Object(json).Require({"shape", "motionType", "layer", "friction", "restitution"}).Unsigneds({"shape"}).Unsigneds({"motionType"}, 2).Unsigneds({"motionQuality"}, 1).Unsigneds({"layer"}, UINT32_MAX).Numbers({"friction", "restitution", "gravityFactor", "mass"}).Booleans({"interpolate"}).Result();
            if (!result)
                return result;
            if (json.contains("mass") && json["mass"].get<float>() <= 0.0f)
                return std::unexpected("rigidbody requires positive mass override");
            return {};
        }

        RigidBodyData() = default;
        RigidBodyData(const nlohmann::json &json)
            : shape(json["shape"].get<vke_common::AssetHandle>()), motionType(json["motionType"]),
              motionQuality(json.value("motionQuality", JPH::EMotionQuality::Discrete)),
              layer(json["layer"]), friction(json["friction"]), restitution(json["restitution"]),
              gravityFactor(json.value("gravityFactor", 1.0f)), interpolate(json.value("interpolate", false)),
              hasMassOverride(json.contains("mass")),
              mass(hasMassOverride ? json["mass"].get<float>() : 0.0f) {}
        vke_common::Result<void> ValidateAssets() const
        {
            return shape.Get() ? vke_common::Result<void>{} : vke_common::AssetManager::ValidatePhysicsShape(shape.Handle());
        }
        void ConstructAssetLoadBatch(vke_common::LoadBatch &batch) const
        {
            if (!shape.Get())
                batch[vke_common::ASSET_PHYSICS_SHAPE].insert(shape.Handle());
        }
        vke_common::Result<void> LoadAssets()
        {
            if (!shape.Get())
            {
                auto loaded = vke_common::AssetManager::LoadPhysicsShape(shape.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                shape.Resolve(std::move(*loaded));
            }
            const auto &value = shape.Get()->shapeRef;
            if (motionType != JPH::EMotionType::Static && !vke_physics::IsMovingBodyShape(*value))
                return std::unexpected("shape is incompatible with a moving rigid body");
            return {};
        }
        vke_common::Result<void> ResolveAssets(const vke_common::BatchResult &loaded)
        {
            if (!shape.Get())
                shape.Resolve(*loaded.physicsShapes.at(shape.Handle()));
            return LoadAssets();
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json json = {{"type", vke_common::component_info::RigidBody.jsonName},
                                   {"motionType", motionType},
                                   {"motionQuality", motionQuality},
                                   {"layer", (int)layer},
                                   {"friction", friction},
                                   {"restitution", restitution},
                                   {"gravityFactor", gravityFactor},
                                   {"shape", shape.Handle()},
                                   {"interpolate", interpolate}};
            if (hasMassOverride)
                json["mass"] = mass;
            return json;
        }
    };

    class RigidBody
    {
    public:
        JPH::BodyID bodyID;
        std::shared_ptr<vke_physics::PhyscisShape> shapeAsset;

        RigidBody(const RigidBody &) = delete;
        RigidBody &operator=(const RigidBody &) = delete;

        RigidBody(RigidBody &&other) noexcept
            : bodyID(std::exchange(other.bodyID, JPH::BodyID{})), shapeAsset(std::move(other.shapeAsset)),
              hasMassOverride(other.hasMassOverride),
              mass(other.mass),
              staticMotionQuality(other.staticMotionQuality),
              staticGravityFactor(other.staticGravityFactor), interpolation(other.interpolation) {}

        RigidBody &operator=(RigidBody &&other) noexcept
        {
            if (this != &other)
            {
                Unload();
                bodyID = std::exchange(other.bodyID, JPH::BodyID{});
                shapeAsset = std::move(other.shapeAsset);
                hasMassOverride = other.hasMassOverride;
                mass = other.mass;
                staticMotionQuality = other.staticMotionQuality;
                staticGravityFactor = other.staticGravityFactor;
                interpolation = other.interpolation;
            }
            return *this;
        }

        RigidBody(entt::entity entity, const vke_common::Transform &transform,
                  const RigidBodyData &data)
        {
            shapeAsset = data.shape.Get();
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            JPH::BodyCreationSettings settings(shapeAsset->shapeRef,
                                               JPH::RVec3(position.x, position.y, position.z),
                                               JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w), data.motionType, data.layer);
            settings.mUserData = static_cast<uint64_t>(entity);
            settings.mFriction = data.friction;
            settings.mRestitution = data.restitution;
            settings.mMotionQuality = data.motionQuality;
            settings.mGravityFactor = data.gravityFactor;
            hasMassOverride = data.hasMassOverride;
            mass = data.mass;
            staticMotionQuality = data.motionQuality;
            staticGravityFactor = data.gravityFactor;
            interpolation.enabled = data.interpolate;
            ResetInterpolation(position, rotation);
            applyMassOverride(settings);
            bodyID = vke_physics::PhysicsManager::GetBodyInterface().CreateAndAddBody(settings, JPH::EActivation::Activate);
        }

        // A transient snapshot for export/editor use, with authoring intent restored.
        JPH::BodyCreationSettings GetSettings() const
        {
            JPH::BodyLockRead lock(vke_physics::PhysicsManager::GetPhysicsSystem().GetBodyLockInterface(), bodyID);
            VKE_FATAL_IF(!lock.Succeeded(), "RigidBody is not loaded")
            auto settings = lock.GetBody().GetBodyCreationSettings();
            if (!settings.mAllowDynamicOrKinematic)
            {
                settings.mMotionQuality = staticMotionQuality;
                settings.mGravityFactor = staticGravityFactor;
            }
            applyMassOverride(settings);
            return settings;
        }

        void FillData(RigidBodyData &data) const
        {
            const auto settings = GetSettings();
            data.motionType = settings.mMotionType;
            data.motionQuality = settings.mMotionQuality;
            data.layer = settings.mObjectLayer;
            data.friction = settings.mFriction;
            data.restitution = settings.mRestitution;
            data.gravityFactor = settings.mGravityFactor;
            data.interpolate = interpolation.enabled;
            data.hasMassOverride = hasMassOverride;
            data.mass = mass;
            data.shape.SetAsset(shapeAsset);
        }

        bool IsInterpolationEnabled() const { return interpolation.enabled; }

        void SetInterpolationEnabled(bool enabled)
        {
            interpolation.enabled = enabled;
            JPH::RVec3 position;
            JPH::Quat rotation;
            vke_physics::PhysicsManager::GetBodyInterface().GetPositionAndRotation(bodyID, position, rotation);
            ResetInterpolation(glm::vec3(position.GetX(), position.GetY(), position.GetZ()),
                               glm::quat(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()));
        }

        // Call after a teleport, including native changes made directly through Jolt.
        void ResetInterpolation(const glm::vec3 &position, const glm::quat &rotation)
        {
            interpolation.previousPosition = interpolation.currentPosition = position;
            interpolation.previousRotation = interpolation.currentRotation = rotation;
        }

        void RecordPhysicsPose(const glm::vec3 &position, const glm::quat &rotation)
        {
            if (!interpolation.enabled)
                return;
            interpolation.previousPosition = interpolation.currentPosition;
            interpolation.previousRotation = interpolation.currentRotation;
            interpolation.currentPosition = position;
            interpolation.currentRotation = rotation;
        }

        glm::mat4 GetPresentationMatrix(const vke_common::Transform &transform, float alpha) const
        {
            if (!interpolation.enabled)
                return transform.model;
            const auto position = glm::mix(interpolation.previousPosition, interpolation.currentPosition, alpha);
            const auto rotation = glm::slerp(interpolation.previousRotation, interpolation.currentRotation, alpha);
            // Apply a world-space rigid offset, preserving the model's scale and shear.
            return glm::translate(glm::mat4(1.0f), position) *
                   glm::mat4_cast(rotation * glm::inverse(transform.GetGlobalRotation())) *
                   glm::translate(glm::mat4(1.0f), -transform.GetGlobalPosition()) * transform.model;
        }

        vke_common::Result<void> SetShape(const JPH::ShapeRefC &shape)
        {
            auto settings = GetSettings();
            if (settings.GetShape() == shape.GetPtr())
                return {};

            const bool hasVolume = vke_physics::IsMovingBodyShape(*shape);
            if (settings.mMotionType != JPH::EMotionType::Static && !hasVolume)
                return std::unexpected("Shape is incompatible with this rigid body");

            const auto entity = static_cast<entt::entity>(settings.mUserData);
            vke_physics::PhysicsManager::SuspendBodyJoints(entity);
            vke_physics::PhysicsManager::GetBodyInterface().SetShape(bodyID, shape.GetPtr(), false, JPH::EActivation::Activate);
            if (hasVolume && settings.mAllowDynamicOrKinematic)
            {
                settings.SetShape(shape.GetPtr());
                applyMassProperties(settings);
            }
            vke_physics::PhysicsManager::RefreshBodyJoints(entity);
            return {};
        }

        bool HasMassOverride() const { return hasMassOverride; }
        float GetMassOverride() const { return mass; }

        void SetMassOverride(bool enabled, float value)
        {
            hasMassOverride = enabled;
            mass = value;
            const auto settings = GetSettings();
            if (settings.mMotionType != JPH::EMotionType::Static)
                applyMassProperties(settings);
        }

        void SetGravityFactor(float factor)
        {
            staticGravityFactor = factor;
            vke_physics::PhysicsManager::GetBodyInterface().SetGravityFactor(bodyID, factor);
        }

        void SetMotionQuality(JPH::EMotionQuality quality)
        {
            staticMotionQuality = quality;
            vke_physics::PhysicsManager::GetBodyInterface().SetMotionQuality(bodyID, quality);
        }

        vke_common::Result<void> SetShapeAsset(std::shared_ptr<vke_physics::PhyscisShape> shape)
        {
            if (auto result = SetShape(shape->shapeRef); !result)
                return result;
            shapeAsset = std::move(shape);
            return {};
        }

        void Unload()
        {
            if (bodyID.IsInvalid())
                return;
            auto &interface = vke_physics::PhysicsManager::GetBodyInterface();
            vke_physics::PhysicsManager::SuspendBodyJoints(static_cast<entt::entity>(interface.GetUserData(bodyID)));
            interface.RemoveBody(bodyID);
            interface.DestroyBody(bodyID);
            bodyID = JPH::BodyID();
        }

        void OnTransformed(const vke_common::Transform &transform)
        {
            if (bodyID.IsInvalid() || vke_physics::PhysicsManager::GetInstance() == nullptr)
                return;
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            ResetInterpolation(position, rotation);
            auto &interface = vke_physics::PhysicsManager::GetBodyInterface();
            if (interface.IsAdded(bodyID))
                interface.SetPositionAndRotationWhenChanged(bodyID,
                                                            JPH::RVec3(position.x, position.y, position.z),
                                                            JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w), JPH::EActivation::Activate);
        }

    private:
        // Jolt stores the resulting mass, not whether it was explicitly overridden.
        bool hasMassOverride = false;
        float mass = 0.0f;

        // Initially static bodies have no MotionProperties in Jolt. Preserve these
        // settings for serialization even though they do not affect a static body.
        JPH::EMotionQuality staticMotionQuality = JPH::EMotionQuality::Discrete;
        float staticGravityFactor = 1.0f;

        struct InterpolationState
        {
            bool enabled = false;
            glm::vec3 previousPosition{0.0f};
            glm::vec3 currentPosition{0.0f};
            glm::quat previousRotation{1.0f, 0.0f, 0.0f, 0.0f};
            glm::quat currentRotation{1.0f, 0.0f, 0.0f, 0.0f};
        } interpolation;

        void applyMassProperties(const JPH::BodyCreationSettings &settings)
        {
            JPH::BodyLockWrite lock(vke_physics::PhysicsManager::GetPhysicsSystem().GetBodyLockInterface(), bodyID);
            if (lock.Succeeded())
                lock.GetBody().GetMotionPropertiesUnchecked()->SetMassProperties(settings.mAllowedDOFs, settings.GetMassProperties());
        }

        void applyMassOverride(JPH::BodyCreationSettings &settings) const
        {
            settings.mOverrideMassProperties = hasMassOverride
                                                   ? JPH::EOverrideMassProperties::CalculateInertia
                                                   : JPH::EOverrideMassProperties::CalculateMassAndInertia;
            if (hasMassOverride)
                settings.mMassPropertiesOverride.mMass = mass;
        }
    };
}

#endif
