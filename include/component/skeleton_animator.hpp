#ifndef SKELETON_ANIMATOR_H
#define SKELETON_ANIMATOR_H

#include <component.hpp>
#include <ds/id_allocator.hpp>
#include <json_validation.hpp>
#include <utility>
#include <span>
#include <map>
#include <optional>
#include <component/transform.hpp>
#include <animation/animation.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <render/render.hpp>
#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/base/maths/soa_transform.h>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/containers/vector.h>

namespace vke_component
{

    const uint32_t MAX_BONE_PER_SKELETON = 256;

    struct SkeletonJointMaskData
    {
        float defaultWeight = 1.0f;
        std::map<std::string, float> joints;
    };

    struct SkeletonAnimationData
    {
        vke_common::AssetRef<vke_anim::Animation> animation;
        float weight = 0.0f;
        float playbackSpeed = 1.0f;
        float timeRatio = 0.0f;
        bool playing = true;
        bool loop = true;
        bool eventsEnabled = true;
        std::optional<vke_anim::AnimationEventTrack> events;
        std::optional<SkeletonJointMaskData> jointMask;
        std::vector<float> jointWeights;

        // Call before constructing from JSON; asset checks happen in ValidateAssets.
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json);

        SkeletonAnimationData() = default;
        SkeletonAnimationData(const nlohmann::json &json)
            : animation(json["animation"].get<vke_common::AssetHandle>()),
              weight(json.value("weight", 0.0f)), playbackSpeed(json.value("speed", 1.0f)),
              timeRatio(json.value("timeRatio", 0.0f)), playing(json.value("playing", true)),
              loop(json.value("loop", true)), eventsEnabled(json.value("eventsEnabled", true))
        {
            if (json.contains("events"))
                events.emplace(json["events"]);
            if (json.contains("jointMask"))
            {
                const auto &mask = json["jointMask"];
                if (mask.is_array())
                    jointWeights = mask.get<std::vector<float>>();
                else
                    jointMask = SkeletonJointMaskData{mask.value("defaultWeight", 1.0f),
                                                      mask.value("joints", std::map<std::string, float>{})};
            }
        }

        vke_common::Result<void> ResolveJointWeights(const vke_anim::Skeleton &skeleton);
        void ConstructAssetLoadBatch(vke_common::LoadBatch &batch) const
        {
            if (!animation.Get())
                batch[vke_common::ASSET_ANIMATION].insert(animation.Handle());
        }

        vke_common::Result<void> ValidateAssets() const
        {
            using vke_common::AssetManager;
            if (!std::isfinite(weight) || !std::isfinite(playbackSpeed) || !std::isfinite(timeRatio))
                return std::unexpected("animation weight, speed and time ratio must be finite");
            if (!animation.Get())
                if (auto result = AssetManager::ValidateAnimation(animation.Handle()); !result)
                    return std::unexpected("animation: " + result.error());
            return {};
        }

        // Requires successful ValidateAssets() before loading.
        vke_common::Result<void> LoadAssets()
        {
            using vke_common::AssetManager;
            if (!animation.Get())
            {
                auto loaded = AssetManager::LoadAnimation(animation.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                animation.Resolve(std::move(*loaded));
            }
            return {};
        }

        void ResolveAssets(const vke_common::BatchResult &loaded)
        {
            if (!animation.Get())
                animation.Resolve(*loaded.animations.at(animation.Handle()));
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json json = {{"animation", animation.Handle()}, {"weight", weight}, {"speed", playbackSpeed}, {"timeRatio", timeRatio}, {"loop", loop}, {"playing", playing}};
            json["eventsEnabled"] = eventsEnabled;
            if (events)
                json["events"] = events->ToJSON();
            if (jointMask)
                json["jointMask"] = {{"defaultWeight", jointMask->defaultWeight}, {"joints", jointMask->joints}};
            else if (!jointWeights.empty())
                json["jointMask"] = jointWeights;
            return json;
        }
    };

    struct SkeletonAnimatorData
    {
        vke_common::AssetRef<vke_render::Material> material;
        vke_common::AssetRef<const vke_render::Mesh> mesh;
        vke_common::AssetRef<vke_anim::Skeleton> skeleton;
        std::vector<SkeletonAnimationData> animations;
        bool castsShadow = true;

        // Call before constructing from JSON; asset checks happen in ValidateAssets.
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            auto result = Object(json).Require({"material", "mesh", "skeleton"}).Unsigneds({"material", "mesh", "skeleton", "animation"}).Booleans({"castsShadow"}).Result();
            if (!result)
                return result;
            if (json.contains("animations"))
            {
                if (!json["animations"].is_array())
                    return std::unexpected("invalid animations");
                size_t index = 0;
                for (const auto &state : json["animations"])
                {
                    if (auto valid = SkeletonAnimationData::ValidateJSON(state); !valid)
                        return std::unexpected("animations[" + std::to_string(index) + "]: " + valid.error());
                    ++index;
                }
            }
            return {};
        }

        SkeletonAnimatorData() = default;
        SkeletonAnimatorData(const nlohmann::json &json)
            : material(json["material"].get<vke_common::AssetHandle>()),
              mesh(json["mesh"].get<vke_common::AssetHandle>()),
              skeleton(json["skeleton"].get<vke_common::AssetHandle>()),
              castsShadow(json.value("castsShadow", true))
        {
            if (json.contains("animations") && json["animations"].is_array())
                for (const nlohmann::json &state : json["animations"])
                    if (state.contains("animation"))
                    {
                        animations.emplace_back(state);
                        if (animations.size() == 1 && !state.contains("weight"))
                            animations.back().weight = 1.0f;
                    }
            if (!json.contains("animations") && json.value("animation", vke_common::AssetHandle{0}) != 0)
            {
                SkeletonAnimationData state;
                state.animation.SetHandle(json["animation"].get<vke_common::AssetHandle>());
                state.weight = 1.0f;
                animations.push_back(std::move(state));
            }
        }
        void ConstructAssetLoadBatch(vke_common::LoadBatch &batch) const
        {
            if (!material.Get())
                batch[vke_common::ASSET_MATERIAL].insert(material.Handle());
            if (!mesh.Get())
                batch[vke_common::ASSET_MESH].insert(mesh.Handle());
            if (!skeleton.Get())
                batch[vke_common::ASSET_SKELETON].insert(skeleton.Handle());
            for (const auto &state : animations)
                state.ConstructAssetLoadBatch(batch);
        }

        vke_common::Result<void> ValidateAssets() const
        {
            using vke_common::AssetManager;
            if (!material.Get())
                if (auto result = AssetManager::ValidateMaterial(material.Handle()); !result)
                    return std::unexpected("material: " + result.error());
            if (!mesh.Get())
                if (auto result = AssetManager::ValidateMesh(mesh.Handle()); !result)
                    return std::unexpected("mesh: " + result.error());
            if (!skeleton.Get())
                if (auto result = AssetManager::ValidateSkeleton(skeleton.Handle()); !result)
                    return std::unexpected("skeleton: " + result.error());
            for (const auto &state : animations)
                if (auto result = state.ValidateAssets(); !result)
                    return result;
            return {};
        }

        // Requires successful ValidateAssets() before loading.
        vke_common::Result<void> LoadAssets()
        {
            using vke_common::AssetManager;
            if (!material.Get())
            {
                auto loaded = AssetManager::LoadMaterial(material.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                material.Resolve(std::move(*loaded));
            }
            if (!mesh.Get())
            {
                auto loaded = AssetManager::LoadMesh(mesh.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                mesh.Resolve(std::move(*loaded));
            }
            if (!skeleton.Get())
            {
                auto loaded = AssetManager::LoadSkeleton(skeleton.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                skeleton.Resolve(std::move(*loaded));
            }
            for (size_t i = 0; i < animations.size(); ++i)
                if (auto result = animations[i].LoadAssets(); !result)
                    return std::unexpected("animations[" + std::to_string(i) + "]: " + result.error());
            return validateResolvedAssets();
        }

        vke_common::Result<void> ResolveAssets(const vke_common::BatchResult &loaded)
        {
            if (!material.Get())
                material.Resolve(*loaded.materials.at(material.Handle()));
            if (!mesh.Get())
                mesh.Resolve(*loaded.meshes.at(mesh.Handle()));
            if (!skeleton.Get())
                skeleton.Resolve(*loaded.skeletons.at(skeleton.Handle()));
            for (auto &state : animations)
                state.ResolveAssets(loaded);
            return validateResolvedAssets();
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json animationArray = nlohmann::json::array();
            for (const SkeletonAnimationData &state : animations)
                if (state.animation.Handle() != 0)
                    animationArray.push_back(state.ToJSON());
            return {{"type", vke_common::component_info::SkeletonAnimator.jsonName},
                    {"material", material.Handle()},
                    {"mesh", mesh.Handle()},
                    {"skeleton", skeleton.Handle()},
                    {"animations", animationArray},
                    {"castsShadow", castsShadow}};
        }

    private:
        vke_common::Result<void> validateResolvedAssets()
        {
            const int jointCount = skeleton.Get()->skeleton.num_joints();
            if (jointCount == 0)
                return std::unexpected("skeleton: no joints");
            if (mesh.Get()->joints.empty() || mesh.Get()->joints.size() > MAX_BONE_PER_SKELETON)
                return std::unexpected("mesh: skin joint count must be between 1 and " + std::to_string(MAX_BONE_PER_SKELETON));
            for (int joint : mesh.Get()->joints)
                if (joint < 0 || joint >= jointCount)
                    return std::unexpected("mesh: skin joint index is outside the skeleton");
            if (!mesh.Get()->invBindMatrices.empty() && mesh.Get()->invBindMatrices.size() != mesh.Get()->joints.size())
                return std::unexpected("mesh: inverse bind matrix count must match skin joint count");
            for (size_t i = 0; i < animations.size(); ++i)
            {
                auto &state = animations[i];
                if (auto result = state.animation.Get()->ValidateSkeleton(skeleton.Get()->skeleton); !result)
                    return std::unexpected("animations[" + std::to_string(i) + "]: " + result.error());
                if (auto result = state.ResolveJointWeights(*skeleton.Get()); !result)
                    return std::unexpected("animations[" + std::to_string(i) + "].jointMask: " + result.error());
            }
            return {};
        }
    };

    class SkeletonAnimator
    {
    public:
        struct AnimationState
        {
            std::shared_ptr<vke_anim::Animation> animation;
            float weight = 0.0f;
            float playbackSpeed = 1.0f;
            float timeRatio = 0.0f;
            bool playing = true;
            bool loop = true;
            bool eventsEnabled = true;
            vke_anim::AnimationEventTrack events;
            std::unique_ptr<ozz::animation::SamplingJob::Context> context;
            ozz::vector<ozz::math::SoaTransform> locals;
            ozz::vector<ozz::math::SimdFloat4> jointWeights;

            AnimationState();
        };

        struct Notification
        {
            uint32_t animationIndex;
            vke_common::AssetHandle animation;
            uint64_t eventID;
            float timeRatio;
            float weight;
            int32_t direction;
            bool completed;
            double stepRatio;
            std::string name;
        };

        std::span<const Notification> GetNotifications() const { return notifications; }
        void ClearNotifications() { notifications.clear(); }

        std::shared_ptr<vke_render::Material> material;
        std::shared_ptr<vke_anim::Skeleton> skeleton;
        std::vector<AnimationState> animations;
        std::unique_ptr<vke_render::RenderUnit> renderUnit;
        std::unique_ptr<vke_render::RenderUnit> shadowRenderUnit;
        bool castsShadow;

        glm::vec3 rootMotionDeltaPosition{0.0f};
        glm::quat rootMotionDeltaRotation{1.0f, 0.0f, 0.0f, 0.0f};
        // The render update callback captures this. Keep EnTT storage addresses stable.
        static constexpr bool in_place_delete = true;

        SkeletonAnimator(const SkeletonAnimator &) = delete;
        SkeletonAnimator &operator=(const SkeletonAnimator &) = delete;

        SkeletonAnimator(SkeletonAnimator &&other) noexcept;

        SkeletonAnimator &operator=(SkeletonAnimator &&other) noexcept;

        SkeletonAnimator(vke_common::Transform &transform, const SkeletonAnimatorData &componentData);

        ~SkeletonAnimator();

        void OnTransformed(const vke_common::Transform &transform);

        void FillData(SkeletonAnimatorData &data) const;

        void Unload();

        void Start();

        void FixedUpdate(float deltaTime);

        // SceneManager prepares the base pose before script LateUpdate and solves after it.
        void PrepareIK();
        void SolveIK();

        vke_common::Result<vke_ds::id32_t> AddIK(std::string_view name);
        vke_common::Result<void> RemoveIK(vke_ds::id32_t id);
        void ClearIK() { ikStates.clear(); }
        vke_common::Result<void> SetTwoBoneIK(vke_ds::id32_t id, glm::vec3 target, glm::vec3 poleDirection,
                                              float weight, float soften = 1.0f, float twist = 0.0f);
        vke_common::Result<void> SetAimIK(vke_ds::id32_t id, glm::vec3 target, glm::vec3 poleDirection,
                                          float weight, float twist = 0.0f);
        vke_common::Result<glm::mat4> GetJointModelTransform(size_t joint) const;
        struct IKState
        {
            vke_anim::SkeletonIKSettings settings;
            size_t binding;
            bool reached = false;
        };

        const IKState *GetIK(vke_ds::id32_t id) const;
        const std::map<vke_ds::id32_t, IKState> &GetIKStates() const { return ikStates; }

        std::span<const ozz::math::Float4x4> GetSkinningMatrices() const;

        glm::mat4 GetSocketTransform(size_t index) const;

        vke_common::Result<void> AddAnimation(
            std::shared_ptr<vke_anim::Animation> anim,
            float weight = 0.0f,
            float speed = 1.0f,
            float ratio = 0.0f,
            bool loop = true,
            bool playing = true);

        uint32_t GetAnimationCount() const;

        vke_common::Result<void> SetAnimationSpeed(size_t index, float speed);

        vke_common::Result<float> GetAnimationSpeed(size_t index) const;

        vke_common::Result<void> SetAnimationTimeRatio(size_t index, float ratio);

        vke_common::Result<float> GetAnimationTimeRatio(size_t index) const;

        vke_common::Result<void> SetAnimationLoop(size_t index, bool loop);

        vke_common::Result<bool> GetAnimationLoop(size_t index) const;

        vke_common::Result<void> SetAnimationPlaying(size_t index, bool playing);

        vke_common::Result<bool> GetAnimationPlaying(size_t index) const;

        vke_common::Result<void> SetBlendWeights(const float *weights, size_t count);

        vke_common::Result<void> SetAnimationWeight(size_t index, float weight);

        vke_common::Result<float> GetAnimationWeight(size_t index) const;

        uint32_t GetJointCount() const;
        int FindJoint(std::string_view name) const;
        vke_common::Result<void> SetJointWeight(size_t index, size_t joint, float weight);
        vke_common::Result<void> SetSubtreeWeight(size_t index, size_t rootJoint, float weight);
        vke_common::Result<void> SetJointWeights(size_t index, std::span<const float> weights);
        vke_common::Result<void> ResetJointWeights(size_t index);
        vke_common::Result<float> GetJointWeight(size_t index, size_t joint) const;

    private:
        void addAnimation(std::shared_ptr<vke_anim::Animation> anim, float weight, float speed,
                          float ratio, bool loop, bool playing, std::span<const float> jointWeights);

        void bindRenderUpdateCallback();

        void releaseDescriptorSets();

        std::vector<Notification> notifications;
        vke_ds::id64_t renderID;
        vke_ds::id64_t shadowRenderID;

        static glm::vec3 toGlm(const ozz::math::Float3 &value);

        static glm::quat toGlm(const ozz::math::Quaternion &value);

        static ozz::math::Float3 sampleRootMotionPosition(const vke_anim::Animation &animation, float ratio);

        static ozz::math::Quaternion sampleRootMotionRotation(const vke_anim::Animation &animation, float ratio);

        struct RootMotionDelta
        {
            glm::vec3 position;
            glm::quat rotation;
        };

        static RootMotionDelta calculateRootMotionDelta(const vke_anim::Animation &animation, float previousRatio,
                                                        float currentRatio, double loops);

        void updatePose(float deltaTime);

        void upload(uint32_t currentFrame);
        void updateSkinningMatrices();
        void updateIKModels(int from = -1);
        vke_common::Result<void> setIK(vke_ds::id32_t id, vke_anim::SkeletonIKType type,
                                       glm::vec3 target, glm::vec3 poleDirection, float weight, float soften, float twist);
        vke_ds::NaiveIDAllocator<vke_ds::id32_t> ikIDAllocator{1};
        std::map<vke_ds::id32_t, IKState> ikStates;
        ozz::vector<ozz::math::SoaTransform> solvedLocals;

        ozz::vector<ozz::math::SoaTransform> blendedLocals;
        ozz::vector<ozz::math::Float4x4> models;
        ozz::vector<ozz::math::Float4x4> skinningMatrices;
        // Owns all frame sets; both render units borrow the current frame's handle.
        std::vector<VkDescriptorSet> descriptorSets;
        std::vector<vke_render::HostCoherentBuffer> skeletonBuffers;
    };
}

#endif
