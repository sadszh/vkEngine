#include <render/taa.hpp>
#include <asset/asset_manager.hpp>

namespace vke_render
{
    TAAPass::TAAPass(RenderContext *ctx, VkDescriptorSet *sets, HDRColorManager *hdr,
                     const TAAConfig &config)
        : RenderPassBase(TAA_PASS, ctx, sets), hdrColorManager(hdr), config(config)
    {
        pointSampler = VulkanResourceManager::GetSampler(VK_FILTER_NEAREST, VK_FILTER_NEAREST,
                                                         VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, false, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.0f);
    }

    TAAPass::~TAAPass()
    {
        cleanupImages();
        for (uint32_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; ++frame)
            VulkanResourceManager::FreeDescriptorSet(descriptorSets[frame]);
    }

    void TAAPass::Init(int subpassID, FrameGraph &frameGraph,
                       std::map<std::string, vke_ds::id32_t> &blackboard,
                       ResourceNodeIDMap &currentResourceNodeID)
    {
        RenderPassBase::Init(subpassID, frameGraph, blackboard, currentResourceNodeID);
        auto shaderResult = vke_common::AssetManager::LoadVertFragShaderUnique(vke_common::BUILTIN_VFSHADER_TAA_ID);
        VKE_FATAL_IF(!shaderResult, "{}", shaderResult.error())
        shader = std::move(*shaderResult);
        for (uint32_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; ++frame)
            descriptorSets[frame] = shader->CreateDescriptorSet(1);
        createHistory();
        constructFrameGraph(frameGraph, blackboard, currentResourceNodeID);
        createPipeline();
    }

    void TAAPass::createHistory()
    {
        VulkanResourceManager::CreateImage(context->width, context->height, HDRColorManager::HDR_COLOR_FORMAT,
                                           VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, 1,
                                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &historyImage, &historyAllocation, nullptr);
        historyView = VulkanResourceManager::CreateImageView(historyImage, HDRColorManager::HDR_COLOR_FORMAT, VK_IMAGE_ASPECT_COLOR_BIT);
        historyInitialized = false;
        Reset();
    }

    void TAAPass::cleanupImages()
    {
        if (historyView != VK_NULL_HANDLE)
            vkDestroyImageView(globalLogicalDevice, historyView, nullptr);
        if (historyImage != VK_NULL_HANDLE)
            vmaDestroyImage(RenderEnvironment::GetInstance()->vmaAllocator, historyImage, historyAllocation);
        historyView = VK_NULL_HANDLE;
        historyImage = VK_NULL_HANDLE;
    }

    void TAAPass::Reset()
    {
        historyValid = false;
        sampleIndex = 0;
    }

    CameraInfo TAAPass::PrepareCamera(const CameraInfo &camera)
    {
        if (historyValid && (camera.projection != previousProjection ||
                             glm::length(glm::vec3(camera.invView[3] - previousInvView[3])) > 5.0f ||
                             glm::dot(glm::vec3(camera.invView[2]), glm::vec3(previousInvView[2])) < 0.5f))
            Reset();

        // Centered Halton(2, 3), in pixel units. CPU picking/culling keeps the original camera.
        static const glm::vec2 samples[] = {
            {0.0f, -1.0f / 6.0f}, {-0.25f, 1.0f / 6.0f}, {0.25f, -7.0f / 18.0f}, {-0.375f, -1.0f / 18.0f}, {0.125f, 5.0f / 18.0f}, {-0.125f, -5.0f / 18.0f}, {0.375f, 1.0f / 18.0f}, {-0.4375f, 7.0f / 18.0f}};
        const glm::vec2 jitter = samples[sampleIndex++ % std::size(samples)] * 2.0f /
                                 glm::vec2(context->width, context->height);
        jitterUV = jitter * 0.5f;
        glm::mat4 offset(1.0f);
        offset[3][0] = jitter.x;
        offset[3][1] = jitter.y;
        CameraInfo renderCamera = camera;
        renderCamera.projection = offset * camera.projection;
        renderCamera.invProjection = glm::inverse(renderCamera.projection);
        resolveHistoryValid = historyValid;
        // History is resolved on the unjittered pixel grid.
        const glm::mat4 viewProjection = camera.projection * camera.view;
        renderCamera.previousViewProjection = historyValid ? previousViewProjection : viewProjection;
        previousViewProjection = viewProjection;
        previousProjection = camera.projection;
        previousInvView = camera.invView;
        return renderCamera;
    }

    void TAAPass::constructFrameGraph(FrameGraph &frameGraph,
                                      std::map<std::string, vke_ds::id32_t> &blackboard,
                                      ResourceNodeIDMap &currentResourceNodeID)
    {
        inputImageIndex = hdrColorManager->GetLatestImageIndex();
        outputImageIndex = hdrColorManager->GetAlternateImageIndex();
        historyResourceID = frameGraph.AddPermanentImageResource("taaHistory", false, &historyImage,
                                                                 VK_IMAGE_ASPECT_COLOR_BIT, false, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                                                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, std::nullopt);
        auto historyIn = frameGraph.AllocResourceNode("taaHistoryIn", historyResourceID);
        auto historyOut = frameGraph.AllocResourceNode("taaHistoryOut", historyResourceID);
        auto colorOut = frameGraph.AllocResourceNode("taaColorOut", hdrColorManager->GetResourceID(outputImageIndex));
        auto resolveCallback = std::bind(&TAAPass::Render, this, std::placeholders::_1, std::placeholders::_2,
                                         std::placeholders::_3, std::placeholders::_4, std::placeholders::_5);
        auto resolveTask = frameGraph.AllocTaskNode("taa resolve", RENDER_TASK, resolveCallback);
        auto storeTask = frameGraph.AllocTaskNode("taa store history", RENDER_TASK,
                                                  std::bind(&TAAPass::storeHistory, this, std::placeholders::_2,
                                                            std::placeholders::_3, std::placeholders::_4));
        for (auto input : {hdrColorManager->GetResourceNodeID(inputImageIndex),
                           currentResourceNodeID.at(GBuffer::GetInstance()->GetResourceID(3)), currentResourceNodeID.at(GBuffer::GetInstance()->GetResourceID(GBUFFER_MOTION)), historyIn})
            frameGraph.AddTaskNodeResourceRef(resolveTask, input, 0, VK_ACCESS_SHADER_READ_BIT,
                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        frameGraph.AddTaskNodeResourceRef(resolveTask, 0, colorOut, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        frameGraph.AddTaskNodeResourceRef(storeTask, colorOut, 0, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        frameGraph.AddTaskNodeResourceRef(storeTask, historyIn, historyOut, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        frameGraph.AddTargetResource(historyResourceID);
        hdrColorManager->UpdateResourceNode(outputImageIndex, colorOut);
        frameGraph.AddTransientReadyCallback([this](FrameGraph &graph, uint32_t frame)
                                             { onTransientResourcesReady(graph, frame); });
    }

    void TAAPass::createPipeline()
    {
        const VkFormat format = HDRColorManager::HDR_COLOR_FORMAT;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.pDepthStencilState = &depth;
        pipeline = std::make_unique<GraphicsPipeline>(shader, std::vector<uint32_t>{}, VK_VERTEX_INPUT_RATE_VERTEX, info);
    }

    void TAAPass::onTransientResourcesReady(FrameGraph &frameGraph, uint32_t currentFrame)
    {
        VkDescriptorImageInfo images[] = {
            {hdrColorManager->sampler, hdrColorManager->GetImageView(inputImageIndex, currentFrame), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {pointSampler, GBuffer::GetInstance()->imageViews[3][currentFrame], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {pointSampler, GBuffer::GetInstance()->imageViews[GBUFFER_MOTION][currentFrame], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {pointSampler, historyView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        VkWriteDescriptorSet writes[4]{};
        for (uint32_t i = 0; i < 4; ++i)
            ConstructDescriptorSetWrite(writes[i], descriptorSets[currentFrame], i + 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &images[i]);
        vkUpdateDescriptorSets(globalLogicalDevice, 4, writes, 0, nullptr);
    }

    void TAAPass::storeHistory(FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame)
    {
        VkImageCopy copy{};
        copy.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.dstSubresource = copy.srcSubresource;
        copy.extent = {context->width, context->height, 1};
        vkCmdCopyImage(commandBuffer, frameGraph.GetImageResource(hdrColorManager->GetResourceID(outputImageIndex)).images[currentFrame],
                       VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, historyImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        historyInitialized = true;
        historyValid = true;
    }

    void TAAPass::Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex)
    {
        VulkanResourceManager::MakeLayoutTransition(commandBuffer,
                                                    historyInitialized ? VK_ACCESS_TRANSFER_WRITE_BIT : 0, VK_ACCESS_SHADER_READ_BIT,
                                                    historyInitialized ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
                                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, historyImage, VK_IMAGE_ASPECT_COLOR_BIT, 1,
                                                    historyInitialized ? VK_PIPELINE_STAGE_TRANSFER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

        VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        color.imageView = hdrColorManager->GetImageView(outputImageIndex, currentFrame);
        color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {context->width, context->height}};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &color;
        vkCmdBeginRendering(commandBuffer, &rendering);
        VkViewport viewport{0.0f, 0.0f, static_cast<float>(context->width), static_cast<float>(context->height), 0.0f, 1.0f};
        VkRect2D scissor{{0, 0}, {context->width, context->height}};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
        pipeline->Bind(commandBuffer);
        VkDescriptorSet sets[] = {globalDescriptorSets[currentFrame], descriptorSets[currentFrame]};
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->pipelineLayout, 0, 2, sets, 0, nullptr);
        struct Constants
        {
            float historyWeight;
            float depthThreshold;
            uint32_t historyValid;
            float padding;
            glm::vec2 jitterUV;
        } constants{config.historyWeight, config.depthThreshold, resolveHistoryValid ? 1u : 0u, 0.0f, jitterUV};
        vkCmdPushConstants(commandBuffer, pipeline->pipelineLayout, VK_SHADER_STAGE_ALL, 0, sizeof(constants), &constants);
        vkCmdDraw(commandBuffer, 3, 1, 0, 0);
        vkCmdEndRendering(commandBuffer);
    }

    void TAAPass::OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx)
    {
        context = ctx;
        cleanupImages();
        createHistory();
        frameGraph.GetImageResource(historyResourceID).images[0] = historyImage;
    }
}
