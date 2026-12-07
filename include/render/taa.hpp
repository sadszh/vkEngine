#ifndef TAA_H
#define TAA_H

#include <render/gbuffer.hpp>
#include <render/camera.hpp>
#include <render/subpass.hpp>
#include <render/pipeline.hpp>
#include <render/hdr_color.hpp>
#include <render/render_config.hpp>

namespace vke_render
{
    class TAAPass : public RenderPassBase
    {
    public:
        TAAPass(RenderContext *ctx, VkDescriptorSet *sets, HDRColorManager *hdr,
                const TAAConfig &config);
        ~TAAPass() override;

        void Init(int subpassID, FrameGraph &frameGraph,
                  std::map<std::string, vke_ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override;
        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer,
                    uint32_t currentFrame, uint32_t imageIndex) override;
        void OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx) override;
        void Reset() override;
        CameraInfo PrepareCamera(const CameraInfo &camera);

    private:
        HDRColorManager *hdrColorManager;
        TAAConfig config;
        std::shared_ptr<ShaderModuleSet> shader;
        std::unique_ptr<GraphicsPipeline> pipeline;
        VkDescriptorSet descriptorSets[MAX_FRAMES_IN_FLIGHT]{};
        VkImage historyImage = VK_NULL_HANDLE;
        VmaAllocation historyAllocation = VK_NULL_HANDLE;
        VkImageView historyView = VK_NULL_HANDLE;
        VkSampler pointSampler;
        vke_ds::id32_t historyResourceID;
        uint32_t inputImageIndex, outputImageIndex;
        uint32_t sampleIndex = 0;
        bool historyValid = false;
        bool historyInitialized = false;
        bool resolveHistoryValid = false;
        glm::vec2 jitterUV{0.0f};
        glm::mat4 previousViewProjection{1.0f};
        glm::mat4 previousProjection{1.0f};
        glm::mat4 previousInvView{1.0f};

        void createHistory();
        void cleanupImages();
        void createPipeline();
        void storeHistory(FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame);
        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, vke_ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
        void onTransientResourcesReady(FrameGraph &frameGraph, uint32_t currentFrame);
    };
}

#endif
