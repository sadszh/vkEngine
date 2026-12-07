#pragma once

#include <render/gbuffer.hpp>
#include <render/camera.hpp>
#include <render/material.hpp>
#include <render/pipeline.hpp>
#include <render/frustum.hpp>
#include <render/subpass.hpp>
#include <ds/id_allocator.hpp>

namespace vke_render
{
    struct DecalUnit
    {
        std::shared_ptr<Material> material;
        glm::mat4 model{1.0f};
        glm::mat4 worldToDecal{1.0f};
        bool visible = true;
    };

    class DecalPass : public RenderPassBase
    {
    public:
        DecalPass(RenderContext *ctx, VkDescriptorSet *sets, const CameraInfo *camera)
            : RenderPassBase(DECAL_PASS, ctx, sets), cameraInfo(camera) {}
        ~DecalPass() override;
        void Init(int subpassID, FrameGraph &frameGraph,
                  std::map<std::string, vke_ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override;
        void Reset() override;
        static vke_common::Result<void> ValidateMaterial(const Material &material);
        void RegisterMaterial(const std::shared_ptr<Material> &material);
        vke_ds::id64_t AddUnit(DecalUnit *unit);
        void RemoveUnit(vke_ds::id64_t id) { units.erase(id); }
        void Render(TaskNode &, FrameGraph &, VkCommandBuffer commandBuffer,
                    uint32_t currentFrame, uint32_t imageIndex) override;

    private:
        struct MaterialState
        {
            ~MaterialState();
            std::shared_ptr<Material> material;
            std::unique_ptr<GraphicsPipeline> pipeline;
            VkDescriptorSet textures = VK_NULL_HANDLE;
        };
        const CameraInfo *cameraInfo;
        GBuffer *gbuffer = nullptr;
        VkDescriptorSet depthDescriptorSets[MAX_FRAMES_IN_FLIGHT]{};
        std::map<Material *, std::unique_ptr<MaterialState>> materials;
        std::map<vke_ds::id64_t, DecalUnit *> units;
        vke_ds::NaiveIDAllocator<vke_ds::id64_t> allocator{1};
        void updateDepthDescriptor(uint32_t frame);
        void onTransientResourcesReady(FrameGraph &, uint32_t frame);
        VkRect2D projectionScissor(const glm::mat4 &modelViewProjection) const;
    };
}
