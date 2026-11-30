#ifndef SENSOR_H
#define SENSOR_H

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
    struct SensorData
    {
        vke_common::AssetRef<vke_physics::PhyscisShape> shape{vke_common::BUILTIN_PHYSICS_SHAPE_BOX_ID};
        bool isStatic = true;
        JPH::EMotionQuality motionQuality = JPH::EMotionQuality::Discrete;
        JPH::ObjectLayer layer = vke_physics::DefaultObjectLayers::NON_MOVING;

        // Call before constructing from JSON; asset checks happen in LoadAssets where applicable.
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            auto result = Object(json).Require({"shape", "layer"}).Unsigneds({"shape"}).Booleans({"isStatic"}).Unsigneds({"motionQuality"}, 1).Unsigneds({"layer"}, UINT32_MAX).Result();
            if (!result)
                return result;
            return {};
        }

        SensorData() = default;
        SensorData(const nlohmann::json &json)
            : shape(json["shape"].get<vke_common::AssetHandle>()),
              isStatic(json.value("isStatic", true)),
              motionQuality(json.value("motionQuality", JPH::EMotionQuality::Discrete)),
              layer(json["layer"]) {}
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
            if (!isStatic && shape.Get()->shapeRef->MustBeStatic())
                return std::unexpected("shape requires a static sensor");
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
            return {{"type", vke_common::component_info::Sensor.jsonName},
                    {"isStatic", isStatic},
                    {"motionQuality", motionQuality},
                    {"layer", (int)layer},
                    {"shape", shape.Handle()}};
        }
    };

    class Sensor
    {
    public:
        JPH::BodyID bodyID;
        std::shared_ptr<vke_physics::PhyscisShape> shapeAsset;

        Sensor(const Sensor &) = delete;
        Sensor &operator=(const Sensor &) = delete;

        Sensor(Sensor &&other) noexcept
            : bodyID(std::exchange(other.bodyID, JPH::BodyID{})), shapeAsset(std::move(other.shapeAsset)) {}

        Sensor &operator=(Sensor &&other) noexcept
        {
            if (this != &other)
            {
                Unload();
                bodyID = std::exchange(other.bodyID, JPH::BodyID{});
                shapeAsset = std::move(other.shapeAsset);
            }
            return *this;
        }

        Sensor(entt::entity entity, const vke_common::Transform &transform,
               const SensorData &data)
        {
            shapeAsset = data.shape.Get();
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            JPH::BodyCreationSettings settings(shapeAsset->shapeRef,
                                               JPH::RVec3(position.x, position.y, position.z),
                                               JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w),
                                               data.isStatic ? JPH::EMotionType::Static : JPH::EMotionType::Kinematic, data.layer);
            settings.mUserData = static_cast<uint64_t>(entity);
            settings.mIsSensor = true;
            settings.mAllowDynamicOrKinematic = true;
            // Sensors do not use mass for simulation; some shapes have no volume.
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
            settings.mMassPropertiesOverride.SetMassAndInertiaOfSolidBox(JPH::Vec3::sReplicate(1.0f), 1.0f);
            settings.mMotionQuality = data.motionQuality;
            bodyID = vke_physics::PhysicsManager::GetBodyInterface().CreateAndAddBody(settings, JPH::EActivation::Activate);
        }

        JPH::BodyCreationSettings GetSettings() const
        {
            JPH::BodyLockRead lock(vke_physics::PhysicsManager::GetPhysicsSystem().GetBodyLockInterface(), bodyID);
            VKE_FATAL_IF(!lock.Succeeded(), "Sensor is not loaded")
            return lock.GetBody().GetBodyCreationSettings();
        }

        void FillData(SensorData &data) const
        {
            const auto settings = GetSettings();
            data.isStatic = settings.mMotionType == JPH::EMotionType::Static;
            data.motionQuality = settings.mMotionQuality;
            data.layer = settings.mObjectLayer;
            data.shape.SetAsset(shapeAsset);
        }

        void SetShape(const JPH::ShapeRefC &shape)
        {
            vke_physics::PhysicsManager::GetBodyInterface().SetShape(bodyID, shape.GetPtr(), false, JPH::EActivation::Activate);
        }

        void SetShapeAsset(std::shared_ptr<vke_physics::PhyscisShape> shape)
        {
            SetShape(shape->shapeRef);
            shapeAsset = std::move(shape);
        }

        void Unload()
        {
            if (bodyID.IsInvalid())
                return;
            auto &interface = vke_physics::PhysicsManager::GetBodyInterface();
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
            auto &interface = vke_physics::PhysicsManager::GetBodyInterface();
            if (interface.IsAdded(bodyID))
                interface.SetPositionAndRotationWhenChanged(bodyID,
                                                            JPH::RVec3(position.x, position.y, position.z),
                                                            JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w), JPH::EActivation::Activate);
        }
    };
}

#endif
