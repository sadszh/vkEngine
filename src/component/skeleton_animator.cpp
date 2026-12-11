#include <component/skeleton_animator.hpp>
#include <algorithm>
#include <cmath>
#include <utility>
#include <ozz/animation/runtime/blending_job.h>
#include <ozz/animation/runtime/ik_aim_job.h>
#include <ozz/animation/runtime/ik_two_bone_job.h>
#include <ozz/animation/runtime/local_to_model_job.h>
#include <ozz/animation/runtime/skeleton_utils.h>
#include <ozz/animation/runtime/track_sampling_job.h>
#include <ozz/base/maths/quaternion.h>
#include <ozz/base/maths/simd_quaternion.h>
#include <ozz/base/maths/vec_float.h>
#include <cstring>
#include <iostream>

namespace vke_component
{
    static ozz::math::SimdFloat4 toSimd(glm::vec3 value)
    {
        return ozz::math::simd_float4::Load(value.x, value.y, value.z, 0);
    }

    static void applyCorrection(ozz::vector<ozz::math::SoaTransform> &locals, int joint,
                                const ozz::math::SimdQuaternion &correction)
    {
        auto &rotation = locals[joint / 4].rotation;
        ozz::math::SimdFloat4 unpacked[4];
        ozz::math::Transpose4x4(&rotation.x, unpacked);
        const auto corrected = ozz::math::Normalize(ozz::math::SimdQuaternion{unpacked[joint % 4]} * correction);
        unpacked[joint % 4] = corrected.xyzw;
        ozz::math::Transpose4x4(unpacked, &rotation.x);
    }

    static float normalizeTimeRatio(float ratio, bool loop)
    {
        if (!loop)
            return glm::clamp(ratio, 0.0f, 1.0f);
        const float wrapped = ratio - glm::floor(ratio);
        return wrapped == 1.0f ? 0.0f : wrapped;
    }

    static bool validJointWeight(float weight)
    {
        return std::isfinite(weight) && weight >= 0.0f && weight <= 1.0f;
    }

    static void setPackedWeight(ozz::vector<ozz::math::SimdFloat4> &weights, size_t joint, float weight)
    {
        weights[joint / 4] = ozz::math::SetI(weights[joint / 4], ozz::math::simd_float4::Load1(weight), static_cast<int>(joint % 4));
    }

    static float getPackedWeight(const ozz::vector<ozz::math::SimdFloat4> &weights, size_t joint)
    {
        if (weights.empty())
            return 1.0f;
        float lanes[4];
        ozz::math::StorePtrU(weights[joint / 4], lanes);
        return lanes[joint % 4];
    }

    static ozz::vector<ozz::math::SimdFloat4> packJointWeights(std::span<const float> weights)
    {
        ozz::vector<ozz::math::SimdFloat4> packed((weights.size() + 3) / 4, ozz::math::simd_float4::one());
        for (size_t i = 0; i < weights.size(); ++i)
            setPackedWeight(packed, i, weights[i]);
        return packed;
    }

    vke_common::Result<void> SkeletonAnimationData::ValidateJSON(const nlohmann::json &json)
    {
        using namespace vke_common::json_validation;
        auto result = Object(json).Require({"animation"}).Unsigneds({"animation"}).Numbers({"weight", "speed", "timeRatio"}).Booleans({"playing", "loop", "eventsEnabled"}).Result();
        if (result && json.contains("events"))
            result = vke_anim::AnimationEventTrack::ValidateJSON(json["events"]);
        if (!result || !json.contains("jointMask"))
            return result;
        const auto &mask = json["jointMask"];
        auto validWeight = [](const nlohmann::json &value)
        { return Number(value) && validJointWeight(value.get<float>()); };
        if (mask.is_array())
        {
            if (!std::all_of(mask.begin(), mask.end(), validWeight))
                return std::unexpected("jointMask weights must be finite and between 0 and 1");
            return {};
        }
        if (auto valid = Object(mask).Numbers({"defaultWeight"}).Result(); !valid)
            return std::unexpected("jointMask: " + valid.error());
        if (mask.contains("defaultWeight") && !validWeight(mask["defaultWeight"]))
            return std::unexpected("jointMask.defaultWeight must be between 0 and 1");
        if (mask.contains("joints"))
        {
            if (!mask["joints"].is_object())
                return std::unexpected("jointMask.joints must be an object");
            for (const auto &[name, weight] : mask["joints"].items())
                if (!validWeight(weight))
                    return std::unexpected("jointMask.joints[" + name + "] must be finite and between 0 and 1");
        }
        return {};
    }

    vke_common::Result<void> SkeletonAnimationData::ResolveJointWeights(const vke_anim::Skeleton &skeleton)
    {
        const size_t count = skeleton.skeleton.num_joints();
        if (jointMask)
        {
            if (!jointWeights.empty())
                return std::unexpected("specify either named or indexed weights");
            if (!validJointWeight(jointMask->defaultWeight))
                return std::unexpected("defaultWeight must be finite and between 0 and 1");
            std::vector<float> resolved(count, jointMask->defaultWeight);
            for (const auto &[name, weight] : jointMask->joints)
            {
                if (!validJointWeight(weight))
                    return std::unexpected("weight must be finite and between 0 and 1: " + name);
                const int joint = skeleton.FindJoint(name);
                if (joint < 0)
                    return std::unexpected(std::string(joint == -2 ? "ambiguous joint: " : "unknown joint: ") + name);
                resolved[joint] = weight;
            }
            jointWeights = std::move(resolved);
            jointMask.reset();
        }
        else
        {
            if (!jointWeights.empty() && jointWeights.size() != count)
                return std::unexpected("weight count must match skeleton joint count");
            if (!std::all_of(jointWeights.begin(), jointWeights.end(), validJointWeight))
                return std::unexpected("weights must be finite and between 0 and 1");
        }
        return {};
    }

    SkeletonAnimator::AnimationState::AnimationState()
        : context(std::make_unique<ozz::animation::SamplingJob::Context>()) {}

    SkeletonAnimator::SkeletonAnimator(SkeletonAnimator &&other) noexcept
        : material(std::move(other.material)),
          skeleton(std::move(other.skeleton)),
          animations(std::move(other.animations)),
          renderUnit(std::move(other.renderUnit)),
          shadowRenderUnit(std::move(other.shadowRenderUnit)),
          castsShadow(other.castsShadow),
          rootMotionDeltaPosition(other.rootMotionDeltaPosition),
          rootMotionDeltaRotation(other.rootMotionDeltaRotation),
          notifications(std::move(other.notifications)),
          renderID(other.renderID),
          shadowRenderID(std::exchange(other.shadowRenderID, 0)),
          ikIDAllocator(other.ikIDAllocator),
          ikStates(std::move(other.ikStates)),
          solvedLocals(std::move(other.solvedLocals)),
          blendedLocals(std::move(other.blendedLocals)),
          models(std::move(other.models)),
          skinningMatrices(std::move(other.skinningMatrices)),
          descriptorSets(std::exchange(other.descriptorSets, {})),
          skeletonBuffers(std::move(other.skeletonBuffers))
    {
        bindRenderUpdateCallback();
    }

    SkeletonAnimator &SkeletonAnimator::operator=(SkeletonAnimator &&other) noexcept
    {
        if (this != &other)
        {
            if (renderUnit)
            {
                vke_render::Renderer::WaitIdle();
                Unload();
            }
            releaseDescriptorSets();
            material = std::move(other.material);
            skeleton = std::move(other.skeleton);
            animations = std::move(other.animations);
            renderUnit = std::move(other.renderUnit);
            shadowRenderUnit = std::move(other.shadowRenderUnit);
            castsShadow = other.castsShadow;
            notifications = std::move(other.notifications);
            renderID = other.renderID;
            shadowRenderID = std::exchange(other.shadowRenderID, 0);
            rootMotionDeltaPosition = other.rootMotionDeltaPosition;
            rootMotionDeltaRotation = other.rootMotionDeltaRotation;
            ikIDAllocator = other.ikIDAllocator;
            ikStates = std::move(other.ikStates);
            solvedLocals = std::move(other.solvedLocals);
            blendedLocals = std::move(other.blendedLocals);
            models = std::move(other.models);
            skinningMatrices = std::move(other.skinningMatrices);
            descriptorSets = std::exchange(other.descriptorSets, {});
            skeletonBuffers = std::move(other.skeletonBuffers);
            bindRenderUpdateCallback();
        }
        return *this;
    }

    SkeletonAnimator::SkeletonAnimator(vke_common::Transform &transform, const SkeletonAnimatorData &componentData)
        : material(componentData.material.Get()), skeleton(componentData.skeleton.Get()),
          castsShadow(componentData.castsShadow),
          shadowRenderID(0)
    {
        for (const SkeletonAnimationData &animation : componentData.animations)
        {
            addAnimation(animation.animation.Get(), animation.weight, animation.playbackSpeed,
                         animation.timeRatio, animation.loop, animation.playing, animation.jointWeights);
            animations.back().eventsEnabled = animation.eventsEnabled;
            if (animation.events)
                animations.back().events = *animation.events;
        }
        std::shared_ptr<const vke_render::Mesh> mesh = componentData.mesh.Get();
        int numSOAJoints = skeleton->skeleton.num_soa_joints();
        int numJoints = skeleton->skeleton.num_joints();
        blendedLocals.resize(numSOAJoints);
        models.resize(numJoints);
        skinningMatrices.resize(mesh->joints.size());

        for (int i = 0; i < vke_render::MAX_FRAMES_IN_FLIGHT; ++i)
            skeletonBuffers.emplace_back(sizeof(float) * 16 * MAX_BONE_PER_SKELETON * 2, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);

        VkDescriptorSetLayoutBinding layoutBinding{};
        layoutBinding.binding = 0;
        layoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        layoutBinding.descriptorCount = 1;
        layoutBinding.stageFlags = VK_SHADER_STAGE_ALL;

        vke_render::DescriptorSetInfo descriptorSetInfo;
        descriptorSetInfo.AddCnt(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1);

        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = 1;
        layoutInfo.pBindings = &layoutBinding;
        VKE_VK_CHECK(vkCreateDescriptorSetLayout(vke_render::globalLogicalDevice, &layoutInfo, nullptr, &descriptorSetInfo.layout),
                     "Failed to create skeleton descriptor set layout")

        descriptorSets.resize(vke_render::MAX_FRAMES_IN_FLIGHT);
        for (int i = 0; i < vke_render::MAX_FRAMES_IN_FLIGHT; ++i)
            descriptorSets[i] = vke_render::VulkanResourceManager::AllocateDescriptorSet(descriptorSetInfo);

        VkWriteDescriptorSet descriptorSetWrite{};
        for (int i = 0; i < vke_render::MAX_FRAMES_IN_FLIGHT; ++i)
        {
            VkDescriptorBufferInfo bufferInfo = skeletonBuffers[i].GetDescriptorBufferInfo();
            vke_render::ConstructDescriptorSetWrite(descriptorSetWrite, descriptorSets[i], 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, &bufferInfo);
            vkUpdateDescriptorSets(vke_render::globalLogicalDevice, 1, &descriptorSetWrite, 0, nullptr);
        }

        renderUnit = std::make_unique<vke_render::RenderUnit>(mesh, transform.model, descriptorSets[0], false);
        shadowRenderUnit = std::make_unique<vke_render::RenderUnit>(mesh, transform.model, descriptorSets[0], false);

        const auto &names = skeleton->skeleton.joint_names();
        for (auto &n : names)
        {
            std::cout << std::string(n) << "\n";
        }

        vke_render::Renderer *renderer = vke_render::Renderer::GetInstance();
        renderID = renderer->GetGBufferPass()->AddUnit(material, renderUnit.get(), true);
        if (castsShadow)
        {
            vke_render::ShadowPass *shadowPass = renderer->GetShadowPass();
            if (shadowPass != nullptr)
                shadowRenderID = shadowPass->AddUnit(shadowRenderUnit.get(), true);
        }
        updatePose(0.0f);
        PrepareIK();
        SolveIK();
        bindRenderUpdateCallback();
    }

    SkeletonAnimator::~SkeletonAnimator()
    {
        releaseDescriptorSets();
    }

    void SkeletonAnimator::OnTransformed(const vke_common::Transform &transform)
    {
        renderUnit->modelMatrix = transform.model;
        shadowRenderUnit->modelMatrix = transform.model;
    }

    void SkeletonAnimator::FillData(SkeletonAnimatorData &data) const
    {
        data.material.SetAsset(material);
        data.mesh.SetAsset(renderUnit->mesh);
        data.skeleton.SetAsset(skeleton);
        data.castsShadow = castsShadow;
        data.animations.clear();
        data.animations.reserve(animations.size());
        for (const AnimationState &state : animations)
        {
            SkeletonAnimationData animationData;
            animationData.animation.SetAsset(state.animation);
            animationData.weight = state.weight;
            animationData.playbackSpeed = state.playbackSpeed;
            animationData.timeRatio = state.timeRatio;
            animationData.playing = state.playing;
            animationData.loop = state.loop;
            animationData.eventsEnabled = state.eventsEnabled;
            animationData.events = state.events;
            if (!state.jointWeights.empty())
            {
                animationData.jointWeights.resize(GetJointCount());
                for (size_t joint = 0; joint < animationData.jointWeights.size(); ++joint)
                    animationData.jointWeights[joint] = getPackedWeight(state.jointWeights, joint);
            }
            data.animations.push_back(std::move(animationData));
        }
    }

    void SkeletonAnimator::Unload()
    {
        vke_render::Renderer *renderer = vke_render::Renderer::GetInstance();
        renderer->GetGBufferPass()->RemoveUnit(material.get(), renderID);
        if (castsShadow && shadowRenderID != 0)
        {
            vke_render::ShadowPass *shadowPass = renderer->GetShadowPass();
            if (shadowPass != nullptr)
                shadowPass->RemoveUnit(shadowRenderID);
            shadowRenderID = 0;
        }
        renderer->RemoveRenderUpdateCallback(renderID);
    }

    glm::mat4 SkeletonAnimator::GetSocketTransform(size_t index) const
    {
        const auto &socket = skeleton->sockets[index];
        glm::mat4 model;
        for (int column = 0; column < 4; ++column)
            ozz::math::StorePtrU(models[socket.joint].cols[column], &model[column][0]);
        return model * socket.offset;
    }

    void SkeletonAnimator::Start()
    {
        updatePose(0.0f);
        PrepareIK();
        SolveIK();
    }

    void SkeletonAnimator::FixedUpdate(float deltaTime) { updatePose(deltaTime); }

    std::span<const ozz::math::Float4x4> SkeletonAnimator::GetSkinningMatrices() const
    {
        return {skinningMatrices.data(), skinningMatrices.size()};
    }

    vke_common::Result<void> SkeletonAnimator::AddAnimation(
        std::shared_ptr<vke_anim::Animation> anim,
        float weight,
        float speed,
        float ratio,
        bool loop,
        bool playing)
    {
        if (!std::isfinite(weight) || !std::isfinite(speed) || !std::isfinite(ratio))
            return std::unexpected("animation weight, speed and time ratio must be finite");
        if (anim == nullptr)
            return std::unexpected("animation: asset is empty");
        if (auto result = anim->ValidateSkeleton(skeleton->skeleton); !result)
            return result;
        addAnimation(std::move(anim), weight, speed, ratio, loop, playing, {});
        return {};
    }

    uint32_t SkeletonAnimator::GetAnimationCount() const
    {
        return static_cast<uint32_t>(animations.size());
    }

    vke_common::Result<void> SkeletonAnimator::SetAnimationSpeed(size_t index, float speed)
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        if (!std::isfinite(speed))
            return std::unexpected("animation speed must be finite");
        animations[index].playbackSpeed = speed;
        return {};
    }

    vke_common::Result<float> SkeletonAnimator::GetAnimationSpeed(size_t index) const
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        return animations[index].playbackSpeed;
    }

    vke_common::Result<void> SkeletonAnimator::SetAnimationTimeRatio(size_t index, float ratio)
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        if (!std::isfinite(ratio))
            return std::unexpected("animation ratio must be finite");
        auto &state = animations[index];
        state.timeRatio = normalizeTimeRatio(ratio, state.loop);
        return {};
    }

    vke_common::Result<float> SkeletonAnimator::GetAnimationTimeRatio(size_t index) const
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        return animations[index].timeRatio;
    }

    vke_common::Result<void> SkeletonAnimator::SetAnimationLoop(size_t index, bool loop)
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        auto &state = animations[index];
        state.loop = loop;
        state.timeRatio = normalizeTimeRatio(state.timeRatio, loop);
        return {};
    }

    vke_common::Result<bool> SkeletonAnimator::GetAnimationLoop(size_t index) const
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        return animations[index].loop;
    }

    vke_common::Result<void> SkeletonAnimator::SetAnimationPlaying(size_t index, bool playing)
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        animations[index].playing = playing;
        return {};
    }

    vke_common::Result<bool> SkeletonAnimator::GetAnimationPlaying(size_t index) const
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        return animations[index].playing;
    }

    vke_common::Result<void> SkeletonAnimator::SetAnimationWeight(size_t index, float weight)
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        if (!std::isfinite(weight))
            return std::unexpected("animation weight must be finite");
        animations[index].weight = weight;
        return {};
    }

    vke_common::Result<float> SkeletonAnimator::GetAnimationWeight(size_t index) const
    {
        if (index >= animations.size())
            return std::unexpected("animation index out of range");
        return animations[index].weight;
    }

    vke_common::Result<void> SkeletonAnimator::SetBlendWeights(const float *weights, size_t count)
    {
        if (count > animations.size())
            return std::unexpected("weight count exceeds animation count");
        if (!weights && count != 0)
            return std::unexpected("animation weights are null");
        for (size_t i = 0; i < count; ++i)
            if (!std::isfinite(weights[i]))
                return std::unexpected("animation weights must be finite");
        for (size_t i = 0; i < count; ++i)
            animations[i].weight = weights[i];
        return {};
    }

    void SkeletonAnimator::addAnimation(std::shared_ptr<vke_anim::Animation> anim, float weight, float speed,
                                        float ratio, bool loop, bool playing, std::span<const float> jointWeights)
    {
        AnimationState state;
        state.animation = std::move(anim);
        state.events = state.animation->events;
        state.weight = weight;
        state.playbackSpeed = speed;
        state.loop = loop;
        state.timeRatio = normalizeTimeRatio(ratio, loop);
        state.playing = playing;
        state.jointWeights = packJointWeights(jointWeights);
        state.locals.resize(skeleton->skeleton.num_soa_joints());
        state.context->Resize(skeleton->skeleton.num_joints());
        animations.push_back(std::move(state));
    }

    uint32_t SkeletonAnimator::GetJointCount() const
    {
        return static_cast<uint32_t>(skeleton->skeleton.num_joints());
    }

    int SkeletonAnimator::FindJoint(std::string_view name) const
    {
        return skeleton->FindJoint(name);
    }

    vke_common::Result<void> SkeletonAnimator::SetJointWeight(size_t index, size_t joint, float weight)
    {
        if (index >= animations.size() || joint >= GetJointCount())
            return std::unexpected("animation or joint index is out of range");
        if (!validJointWeight(weight))
            return std::unexpected("joint weight must be finite and between 0 and 1");
        auto &weights = animations[index].jointWeights;
        if (weights.empty())
            weights.resize(skeleton->skeleton.num_soa_joints(), ozz::math::simd_float4::one());
        setPackedWeight(weights, joint, weight);
        return {};
    }

    vke_common::Result<void> SkeletonAnimator::SetSubtreeWeight(size_t index, size_t rootJoint, float weight)
    {
        if (auto result = SetJointWeight(index, rootJoint, weight); !result)
            return result;
        auto &weights = animations[index].jointWeights;
        ozz::animation::IterateJointsDF(skeleton->skeleton, [&](int joint, int)
                                        { setPackedWeight(weights, joint, weight); }, static_cast<int>(rootJoint));
        return {};
    }

    vke_common::Result<void> SkeletonAnimator::SetJointWeights(size_t index, std::span<const float> weights)
    {
        if (index >= animations.size())
            return std::unexpected("animation index is out of range");
        if (weights.size() != GetJointCount())
            return std::unexpected("weight count must match skeleton joint count");
        if (!std::all_of(weights.begin(), weights.end(), validJointWeight))
            return std::unexpected("joint weights must be finite and between 0 and 1");
        animations[index].jointWeights = packJointWeights(weights);
        return {};
    }

    vke_common::Result<void> SkeletonAnimator::ResetJointWeights(size_t index)
    {
        if (index >= animations.size())
            return std::unexpected("animation index is out of range");
        animations[index].jointWeights.clear();
        return {};
    }

    vke_common::Result<float> SkeletonAnimator::GetJointWeight(size_t index, size_t joint) const
    {
        if (index >= animations.size() || joint >= GetJointCount())
            return std::unexpected("animation or joint index is out of range");
        return getPackedWeight(animations[index].jointWeights, joint);
    }

    void SkeletonAnimator::bindRenderUpdateCallback()
    {
        vke_render::Renderer::AddRenderUpdateCallback(
            renderID, std::bind(&SkeletonAnimator::upload, this, std::placeholders::_1));
    }

    void SkeletonAnimator::releaseDescriptorSets()
    {
        for (auto set : descriptorSets)
            vke_render::VulkanResourceManager::FreeDescriptorSet(set);
        descriptorSets.clear();
    }

    glm::vec3 SkeletonAnimator::toGlm(const ozz::math::Float3 &value)
    {
        return glm::vec3(value.x, value.y, value.z);
    }

    glm::quat SkeletonAnimator::toGlm(const ozz::math::Quaternion &value)
    {
        return glm::normalize(glm::quat(value.w, value.x, value.y, value.z));
    }

    ozz::math::Float3 SkeletonAnimator::sampleRootMotionPosition(const vke_anim::Animation &animation, float ratio)
    {
        ozz::math::Float3 result(0.0f, 0.0f, 0.0f);
        ozz::animation::Float3TrackSamplingJob job;
        job.track = &animation.rootMotionPosition;
        job.ratio = ratio;
        job.result = &result;
        VKE_FATAL_IF(!job.Run(), "ROOT MOTION POSITION SAMPLING FAIL")
        return result;
    }

    ozz::math::Quaternion SkeletonAnimator::sampleRootMotionRotation(const vke_anim::Animation &animation, float ratio)
    {
        ozz::math::Quaternion result = ozz::math::Quaternion::identity();
        ozz::animation::QuaternionTrackSamplingJob job;
        job.track = &animation.rootMotionRotation;
        job.ratio = ratio;
        job.result = &result;
        VKE_FATAL_IF(!job.Run(), "ROOT MOTION ROTATION SAMPLING FAIL")
        return result;
    }

    SkeletonAnimator::RootMotionDelta SkeletonAnimator::calculateRootMotionDelta(
        const vke_anim::Animation &animation, float previousRatio, float currentRatio, double loops)
    {
        const glm::vec3 previousPosition = toGlm(sampleRootMotionPosition(animation, previousRatio));
        const glm::vec3 currentPosition = toGlm(sampleRootMotionPosition(animation, currentRatio));
        const glm::quat inversePreviousRotation = glm::inverse(toGlm(sampleRootMotionRotation(animation, previousRatio)));
        const glm::quat currentRotation = toGlm(sampleRootMotionRotation(animation, currentRatio));
        if (loops == 0.0)
            return {inversePreviousRotation * (currentPosition - previousPosition),
                    glm::normalize(inversePreviousRotation * currentRotation)};

        glm::dvec3 cyclePosition(animation.rootMotionCyclePosition);
        glm::dquat cycleRotation(animation.rootMotionCycleRotation);
        if (loops < 0.0)
        {
            cycleRotation = glm::inverse(cycleRotation);
            cyclePosition = -(cycleRotation * cyclePosition);
        }
        glm::dvec3 unwrappedPosition(currentPosition);
        glm::dquat unwrappedRotation(currentRotation);
        // Compose C^loops * M(current), rotating each cycle's translation too.
        for (double remaining = std::abs(loops); remaining >= 1.0; remaining = std::floor(remaining * 0.5))
        {
            if (std::fmod(remaining, 2.0) != 0.0)
            {
                unwrappedPosition = cyclePosition + cycleRotation * unwrappedPosition;
                unwrappedRotation = glm::normalize(cycleRotation * unwrappedRotation);
            }
            cyclePosition += cycleRotation * cyclePosition;
            cycleRotation = glm::normalize(cycleRotation * cycleRotation);
        }
        // The entity consumes a local increment: inverse(M(previous)) * C^loops * M(current).
        const glm::dquat inversePrevious(inversePreviousRotation);
        return {glm::vec3(inversePrevious * (unwrappedPosition - glm::dvec3(previousPosition))),
                glm::normalize(glm::quat(inversePrevious * unwrappedRotation))};
    }

    void SkeletonAnimator::updatePose(float deltaTime)
    {
        notifications.clear();
        rootMotionDeltaPosition = glm::vec3(0.0f);
        rootMotionDeltaRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        ozz::vector<ozz::animation::BlendingJob::Layer> layers;
        layers.reserve(animations.size());
        ozz::vector<ozz::animation::BlendingJob::Layer> additiveLayers;
        additiveLayers.reserve(animations.size());
        ozz::animation::BlendingJob blending_job;
        glm::vec3 blendedRootMotionPosition(0.0f);
        glm::vec4 blendedRootMotionRotation(0.0f);
        float blendWeightSum = 0.0f;

        for (uint32_t animationIndex = 0; animationIndex < animations.size(); ++animationIndex)
        {
            AnimationState &state = animations[animationIndex];
            if (state.animation == nullptr)
                continue;

            const float previousRatio = state.timeRatio;
            double loops = 0.0;
            if (state.playing)
            {
                const double newRatio = previousRatio + static_cast<double>(deltaTime) * state.playbackSpeed / state.animation->Duration();
                if (!std::isfinite(newRatio) || std::abs(newRatio) >= 0x1p52)
                {
                    VKE_LOG_ERROR("Animation time advance exceeds the supported finite cycle range")
                    continue;
                }
                if (state.loop)
                {
                    loops = std::floor(newRatio);
                    state.timeRatio = static_cast<float>(newRatio - loops);
                    // Rounding to float can reach the next cycle's endpoint.
                    if (state.timeRatio == 1.0f)
                    {
                        state.timeRatio = 0.0f;
                        loops += 1.0;
                    }
                }
                else
                    state.timeRatio = static_cast<float>(std::clamp(newRatio, 0.0, 1.0));

                const double eventTarget = state.loop ? loops + state.timeRatio : state.timeRatio;
                const int32_t direction = eventTarget > previousRatio ? 1 : -1;
                if (state.eventsEnabled && state.weight > 0.0f)
                    state.events.Collect(previousRatio, eventTarget, state.loop,
                                         [&](const vke_anim::AnimationEventMarker &marker, double stepRatio)
                                         {
                                             notifications.push_back({animationIndex, state.animation->handle, marker.id,
                                                                      marker.timeRatio, state.weight, direction, false,
                                                                      std::min(1.0, stepRatio * (eventTarget - previousRatio) / (newRatio - previousRatio)), marker.name});
                                         });
                if (vke_anim::AnimationEventTrack::ReachedEnd(previousRatio, eventTarget, state.loop))
                {
                    const float endpoint = direction > 0 ? 1.0f : 0.0f;
                    notifications.push_back({animationIndex, state.animation->handle, 0, endpoint, state.weight, direction, true, std::min(1.0, (endpoint - previousRatio) / (newRatio - previousRatio)), {}});
                }
            }
            const float currentRatio = state.timeRatio;

            if (state.weight == 0.0f || (!state.animation->isAdditive && state.weight < 0.0f))
                continue;

            {
                ozz::animation::SamplingJob sampling_job;
                sampling_job.animation = &(state.animation->animation);
                sampling_job.context = state.context.get();
                sampling_job.ratio = state.timeRatio;
                sampling_job.output = make_span(state.locals);
                VKE_FATAL_IF(!sampling_job.Run(), "Animation sampling job failed")
            }

            {
                ozz::animation::BlendingJob::Layer layer;
                layer.weight = state.weight;
                layer.transform = make_span(state.locals);
                layer.joint_weights = make_span(state.jointWeights);
                if (state.animation->isAdditive)
                {
                    additiveLayers.push_back(layer);
                    continue;
                }
                layers.push_back(layer);
            }

            glm::quat deltaRotation(1.0f, 0.0f, 0.0f, 0.0f);
            if (state.animation->hasRootMotion && state.playing)
            {
                const RootMotionDelta delta = calculateRootMotionDelta(*state.animation, previousRatio, currentRatio, loops);
                deltaRotation = delta.rotation;
                blendedRootMotionPosition += delta.position * state.weight;
            }
            // Ordinary pose inputs participate; additive inputs do not affect root motion.
            // Paused and in-place clips contribute identity motion.
            glm::vec4 deltaRotationVector(deltaRotation.x, deltaRotation.y, deltaRotation.z, deltaRotation.w);
            if (glm::dot(blendedRootMotionRotation, deltaRotationVector) < 0.0f)
                deltaRotationVector = -deltaRotationVector;
            blendedRootMotionRotation += deltaRotationVector * state.weight;
            blendWeightSum += state.weight;
        }

        std::stable_sort(notifications.begin(), notifications.end(), [](const auto &a, const auto &b)
                         { return a.stepRatio < b.stepRatio; });

        if (blendWeightSum > 0.0f)
        {
            // Match the pose blend's rest-pose contribution below its threshold.
            blendedRootMotionPosition /= std::max(blendWeightSum, blending_job.threshold);
            const float restWeight = std::max(0.0f, blending_job.threshold - blendWeightSum);
            blendedRootMotionRotation.w += blendedRootMotionRotation.w < 0.0f ? -restWeight : restWeight;
            glm::quat deltaRotation(
                blendedRootMotionRotation.w,
                blendedRootMotionRotation.x,
                blendedRootMotionRotation.y,
                blendedRootMotionRotation.z);
            rootMotionDeltaPosition = blendedRootMotionPosition;
            rootMotionDeltaRotation = glm::normalize(deltaRotation);
        }

        blending_job.layers = make_span(layers);
        blending_job.additive_layers = make_span(additiveLayers);
        blending_job.rest_pose = skeleton->skeleton.joint_rest_poses();
        blending_job.output = make_span(blendedLocals);
        VKE_FATAL_IF(!blending_job.Run(), "Animation blending job failed")

        ozz::animation::LocalToModelJob ltm_job;
        ltm_job.skeleton = &(skeleton->skeleton);
        ltm_job.input = make_span(blendedLocals);
        ltm_job.output = make_span(models);
        VKE_FATAL_IF(!ltm_job.Run(), "Animation local-to-model job failed")

        updateSkinningMatrices();
    }

    vke_common::Result<vke_ds::id32_t> SkeletonAnimator::AddIK(std::string_view name)
    {
        const auto binding = std::find_if(skeleton->ik.begin(), skeleton->ik.end(),
                                          [&](const auto &entry)
                                          { return entry.definition.name == name; });
        if (binding == skeleton->ik.end())
            return std::unexpected("IK definition not found: " + std::string(name));
        const auto bindingIndex = static_cast<size_t>(binding - skeleton->ik.begin());
        if (std::any_of(ikStates.begin(), ikStates.end(), [&](const auto &entry)
                        { return entry.second.binding == bindingIndex; }))
            return std::unexpected("IK constraint already added");
        const auto id = ikIDAllocator.Alloc();
        ikStates.emplace(id, IKState{{}, bindingIndex});
        return id;
    }

    vke_common::Result<void> SkeletonAnimator::RemoveIK(vke_ds::id32_t id)
    {
        if (ikStates.erase(id) == 0)
            return std::unexpected("unknown IK ID");
        return {};
    }

    const SkeletonAnimator::IKState *SkeletonAnimator::GetIK(vke_ds::id32_t id) const
    {
        const auto found = ikStates.find(id);
        return found != ikStates.end() ? &found->second : nullptr;
    }

    vke_common::Result<void> SkeletonAnimator::SetTwoBoneIK(vke_ds::id32_t id, glm::vec3 target, glm::vec3 poleDirection,
                                                            float weight, float soften, float twist)
    {
        return setIK(id, vke_anim::SkeletonIKType::TwoBone, target, poleDirection, weight, soften, twist);
    }

    vke_common::Result<void> SkeletonAnimator::SetAimIK(vke_ds::id32_t id, glm::vec3 target, glm::vec3 poleDirection,
                                                        float weight, float twist)
    {
        return setIK(id, vke_anim::SkeletonIKType::Aim, target, poleDirection, weight, 1.0f, twist);
    }

    vke_common::Result<void> SkeletonAnimator::setIK(vke_ds::id32_t id, vke_anim::SkeletonIKType type,
                                                     glm::vec3 target, glm::vec3 poleDirection, float weight, float soften, float twist)
    {
        const auto found = ikStates.find(id);
        if (found == ikStates.end())
            return std::unexpected("unknown IK ID");
        auto &state = found->second;
        if (skeleton->ik[state.binding].definition.type != type)
            return std::unexpected("IK constraint type does not match the setter");
        auto settings = state.settings;
        settings.target = target;
        settings.poleDirection = poleDirection;
        settings.weight = weight;
        settings.soften = soften;
        settings.twist = twist;
        if (!settings.Valid())
            return std::unexpected("invalid IK target, pole direction or parameters");
        state.settings = std::move(settings);
        return {};
    }

    vke_common::Result<glm::mat4> SkeletonAnimator::GetJointModelTransform(size_t joint) const
    {
        if (joint >= models.size())
            return std::unexpected("joint index out of range");
        glm::mat4 matrix;
        for (int i = 0; i < 4; ++i)
            ozz::math::StorePtrU(models[joint].cols[i], &matrix[i][0]);
        return matrix;
    }

    void SkeletonAnimator::updateIKModels(int from)
    {
        ozz::animation::LocalToModelJob job;
        job.skeleton = &skeleton->skeleton;
        job.input = make_span(solvedLocals);
        job.output = make_span(models);
        job.from = from;
        VKE_FATAL_IF(!job.Run(), "IK local-to-model job failed")
    }

    void SkeletonAnimator::PrepareIK()
    {
        ozz::animation::LocalToModelJob job;
        job.skeleton = &skeleton->skeleton;
        job.input = make_span(blendedLocals);
        job.output = make_span(models);
        VKE_FATAL_IF(!job.Run(), "IK local-to-model job failed")
    }

    void SkeletonAnimator::SolveIK()
    {
        if (!ikStates.empty())
            solvedLocals = blendedLocals;
        for (auto &[id, state] : ikStates)
        {
            state.reached = false;
            const auto &settings = state.settings;
            if (settings.weight == 0)
                continue;
            const auto &binding = skeleton->ik[state.binding];
            const auto &definition = binding.definition;
            float position[4];
            ozz::math::StorePtrU(models[binding.start].cols[3], position);
            const glm::vec3 direction = settings.target - glm::vec3(position[0], position[1], position[2]);
            const auto plane = glm::cross(direction, settings.poleDirection);
            // A collinear pole cannot define the bend/up plane. Preserve the input pose.
            if (glm::dot(direction, direction) < 1e-12f ||
                glm::dot(plane, plane) <= 1e-10f * glm::dot(direction, direction) * glm::dot(settings.poleDirection, settings.poleDirection))
                continue;

            ozz::math::SimdQuaternion startCorrection, middleCorrection;
            if (definition.type == vke_anim::SkeletonIKType::TwoBone)
            {
                ozz::animation::IKTwoBoneJob job;
                job.start_joint = &models[binding.start];
                job.mid_joint = &models[binding.middle];
                job.end_joint = &models[binding.end];
                job.target = toSimd(settings.target);
                job.pole_vector = toSimd(settings.poleDirection);
                job.mid_axis = toSimd(definition.axis);
                job.weight = settings.weight;
                job.soften = settings.soften;
                job.twist_angle = settings.twist;
                job.start_joint_correction = &startCorrection;
                job.mid_joint_correction = &middleCorrection;
                job.reached = &state.reached;
                VKE_FATAL_IF(!job.Run(), "IK solver job failed")
                applyCorrection(solvedLocals, binding.middle, middleCorrection);
            }
            else
            {
                ozz::animation::IKAimJob job;
                job.joint = &models[binding.start];
                job.target = toSimd(settings.target);
                job.pole_vector = toSimd(settings.poleDirection);
                job.forward = toSimd(definition.forward);
                job.up = toSimd(definition.up);
                job.offset = toSimd(definition.offset);
                job.weight = settings.weight;
                job.twist_angle = settings.twist;
                job.joint_correction = &startCorrection;
                job.reached = &state.reached;
                VKE_FATAL_IF(!job.Run(), "IK solver job failed")
            }
            applyCorrection(solvedLocals, binding.start, startCorrection);
            updateIKModels(binding.start);
        }
        updateSkinningMatrices();
    }

    void SkeletonAnimator::updateSkinningMatrices()
    {
        const vke_render::Mesh &mesh = *(renderUnit->mesh);
        for (int i = 0; i < skinningMatrices.size(); ++i)
        {
            int idx = mesh.joints[i];
            skinningMatrices[i] = mesh.invBindMatrices.empty()
                                      ? models[idx]
                                      : models[idx] * mesh.invBindMatrices[i];
        }
    }

    void SkeletonAnimator::upload(uint32_t currentFrame)
    {
        float *bufferp = (float *)(skeletonBuffers[currentFrame].data);
        const size_t paletteSize = skinningMatrices.size() * sizeof(float) * 16;
        float *previousPalette = bufferp + MAX_BONE_PER_SKELETON * 16;
        if (renderUnit->motionHistoryValid)
        {
            const uint32_t previousFrame = (currentFrame + vke_render::MAX_FRAMES_IN_FLIGHT - 1) % vke_render::MAX_FRAMES_IN_FLIGHT;
            std::memcpy(previousPalette, skeletonBuffers[previousFrame].data, paletteSize);
        }
        for (int i = 0; i < skinningMatrices.size(); ++i)
            for (int j = 0; j < 4; ++j)
                ozz::math::StorePtrU(skinningMatrices[i].cols[j], bufferp + (i << 4) + (j << 2));
        if (!renderUnit->motionHistoryValid)
            std::memcpy(previousPalette, bufferp, paletteSize);
        renderUnit->perUnitDescriptorSet = descriptorSets[currentFrame];
        shadowRenderUnit->perUnitDescriptorSet = descriptorSets[currentFrame];
    }
}
