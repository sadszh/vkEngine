#include <render/gbuffer_pass.hpp>
#include <algorithm>
#include <array>

namespace vke_render
{
    GBuffer *GBuffer::instance = nullptr;

    void GBufferPass::constructFrameGraph(FrameGraph &frameGraph,
                                          std::map<std::string, vke_ds::id32_t> &blackboard,
                                          ResourceNodeIDMap &currentResourceNodeID)
    {
        gbuffer->RegisterFrameGraphResources(frameGraph);

        vke_ds::id32_t depthAttachmentResourceID = blackboard["depthAttachment"];

        vke_ds::id32_t depthAfterGBufferResourceNodeID = frameGraph.AllocResourceNode("depthAfterGBuffer", depthAttachmentResourceID);
        gbufferTaskNodeID = frameGraph.AllocTaskNode("gbuffer pass", RENDER_TASK,
                                                     std::bind(&GBufferPass::Render, this,
                                                               std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));
        frameGraph.AddTransientReadyCallback(std::bind(&GBufferPass::onTransientResourcesReady, this, std::placeholders::_1, std::placeholders::_2));
        hdrColorImageIndex = hdrColorManager->GetLatestImageIndex();
        auto hdrColorNodeID = frameGraph.AllocResourceNode("gbufferEmissiveHDRColor", hdrColorManager->GetResourceID(hdrColorImageIndex));
        frameGraph.AddTaskNodeResourceRef(gbufferTaskNodeID, 0, hdrColorNodeID,
                                          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        hdrColorManager->UpdateResourceNode(hdrColorImageIndex, hdrColorNodeID);
        for (int i = 0; i < GBUFFER_CNT; i++)
            frameGraph.AddTaskNodeResourceRef(gbufferTaskNodeID, 0, gbuffer->GetResourceNodeID(i),
                                              VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                              VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                              VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

        frameGraph.AddTaskNodeResourceRef(gbufferTaskNodeID, currentResourceNodeID[depthAttachmentResourceID], depthAfterGBufferResourceNodeID,
                                          VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        currentResourceNodeID[depthAttachmentResourceID] = depthAfterGBufferResourceNodeID;
        for (uint32_t i = 0; i < GBUFFER_CNT; ++i)
            currentResourceNodeID[gbuffer->GetResourceID(i)] = gbuffer->GetResourceNodeID(i);
    }

    static const std::vector<uint32_t> noskinVertexAttributeSizes = {sizeof(vke_render::Vertex::pos), sizeof(vke_render::Vertex::normal),
                                                                     sizeof(vke_render::Vertex::tangent), sizeof(vke_render::Vertex::texCoord)};
    static const std::vector<uint32_t> skinVertexAttributeSizes = {
        sizeof(vke_render::SkinVertex::pos),
        sizeof(vke_render::SkinVertex::normal),
        sizeof(vke_render::SkinVertex::tangent),
        sizeof(vke_render::SkinVertex::texCoord),
        sizeof(vke_render::SkinVertex::weights),
        sizeof(vke_render::SkinVertex::jointIDs),
    };

    void GBufferPass::createGraphicsPipeline(RenderInfo &renderInfo, bool isSkin)
    {
        VkPipelineRenderingCreateInfo pipelineRenderingCreateInfo{};
        pipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        pipelineRenderingCreateInfo.pNext = nullptr;
        std::array<VkFormat, GBUFFER_CNT + 1> colorFormats;
        std::copy_n(gbufferFormats, GBUFFER_CNT, colorFormats.begin());
        colorFormats[GBUFFER_CNT] = HDRColorManager::HDR_COLOR_FORMAT;
        pipelineRenderingCreateInfo.colorAttachmentCount = static_cast<uint32_t>(colorFormats.size());
        pipelineRenderingCreateInfo.pColorAttachmentFormats = colorFormats.data();
        pipelineRenderingCreateInfo.depthAttachmentFormat = context->depthFormat;

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = VK_TRUE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
        depthStencil.depthBoundsTestEnable = VK_FALSE;
        depthStencil.minDepthBounds = 0.0f; // Optional
        depthStencil.maxDepthBounds = 1.0f; // Optional
        depthStencil.stencilTestEnable = VK_FALSE;
        depthStencil.front = {}; // Optional
        depthStencil.back = {};  // Optional

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.pNext = &pipelineRenderingCreateInfo;
        pipelineInfo.pDepthStencilState = &depthStencil;

        renderInfo.CreatePipeline(isSkin ? skinVertexAttributeSizes : noskinVertexAttributeSizes, VK_VERTEX_INPUT_RATE_VERTEX, pipelineInfo);
    }

    void GBufferPass::Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex)
    {
        preparePreviousModelBuffer(currentFrame);
        VkRenderingAttachmentInfo colorAttachmentInfos[GBUFFER_CNT + 1] = {};

        for (int i = 0; i < GBUFFER_CNT; ++i)
        {
            VkRenderingAttachmentInfo &colorAttachmentInfo = colorAttachmentInfos[i];
            colorAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            colorAttachmentInfo.pNext = nullptr;
            colorAttachmentInfo.imageView = gbuffer->imageViews[i][currentFrame];
            colorAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            colorAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            colorAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            colorAttachmentInfo.clearValue.color = {{0.0f, 0.0f, 0.0f, i == GBUFFER_MOTION ? 0.0f : 1.0f}};
            colorAttachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;
        }

        auto &hdrAttachment = colorAttachmentInfos[GBUFFER_CNT];
        hdrAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        hdrAttachment.imageView = hdrColorManager->GetImageView(hdrColorImageIndex, currentFrame);
        hdrAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        hdrAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        hdrAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        hdrAttachment.clearValue.color = {{0.0f, 0.0f, 0.0f, 1.0f}};

        VkRenderingAttachmentInfo depthAttachmentInfo{};
        depthAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depthAttachmentInfo.pNext = nullptr;
        depthAttachmentInfo.imageView = context->depthImageViews[currentFrame];
        depthAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        depthAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        depthAttachmentInfo.clearValue.depthStencil = {1.0f, 0};
        depthAttachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.pNext = nullptr;
        renderingInfo.renderArea = {{0, 0}, {context->width, context->height}};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = GBUFFER_CNT + 1;
        renderingInfo.pColorAttachments = colorAttachmentInfos;
        renderingInfo.pDepthAttachment = &depthAttachmentInfo;

        vkCmdBeginRendering(commandBuffer, &renderingInfo);

        const Frustum frustum(cameraInfo->projection * cameraInfo->view);
        uint32_t previousModelIndex = 0;
        for (auto &kv : renderInfoMap)
        {
            std::unique_ptr<RenderInfo> &renderInfo = kv.second;
            vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, renderInfo->renderPipeline->pipeline);
            VkViewport viewport{};
            viewport.x = 0.0f;
            viewport.y = 0.0f;
            viewport.width = static_cast<float>(context->width);
            viewport.height = static_cast<float>(context->height);
            viewport.minDepth = 0.0f;
            viewport.maxDepth = 1.0f;
            vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

            VkRect2D scissor{};
            scissor.offset = {0, 0};
            scissor.extent = {context->width, context->height};
            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

            std::optional<uint32_t> motionIndex;
            if (renderInfo->material->shader->descriptorSetInfoMap.contains(3))
            {
                motionIndex = previousModelIndex;
                vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, renderInfo->renderPipeline->pipelineLayout,
                                        3, 1, &previousModelDescriptorSets[currentFrame], 0, nullptr);
            }
            renderInfo->Render(commandBuffer, globalDescriptorSets[currentFrame], &frustum, motionIndex);
            previousModelIndex += static_cast<uint32_t>(renderInfo->units.size());
        }

        vkCmdEndRendering(commandBuffer);
    }

    void GBufferPass::initPreviousModelResources()
    {
        VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_ALL, nullptr};
        VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        info.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        info.bindingCount = 1;
        info.pBindings = &binding;
        VKE_VK_CHECK(vkCreateDescriptorSetLayout(globalLogicalDevice, &info, nullptr, &previousModelDescriptorInfo.layout),
                     "Failed to create GBuffer previous model descriptor layout!")
        previousModelDescriptorInfo.AddCnt(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1);
        for (auto &set : previousModelDescriptorSets)
            set = VulkanResourceManager::AllocateDescriptorSet(previousModelDescriptorInfo);
    }

    void GBufferPass::preparePreviousModelBuffer(uint32_t currentFrame)
    {
        size_t unitCount = 0;
        for (const auto &[material, info] : renderInfoMap)
            unitCount += info->units.size();
        const size_t requiredSize = std::max(unitCount, size_t(1)) * sizeof(glm::mat4);
        auto &buffer = previousModelBuffers[currentFrame];
        if (!buffer || buffer->bufferSize < requiredSize)
        {
            const size_t capacity = buffer ? std::max(requiredSize, buffer->bufferSize * 2) : requiredSize;
            buffer = std::make_unique<HostCoherentBuffer>(capacity, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            auto bufferInfo = buffer->GetDescriptorBufferInfo();
            VkWriteDescriptorSet write{};
            ConstructDescriptorSetWrite(write, previousModelDescriptorSets[currentFrame], 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &bufferInfo);
            vkUpdateDescriptorSets(globalLogicalDevice, 1, &write, 0, nullptr);
        }
        auto *models = static_cast<glm::mat4 *>(buffer->data);
        // Match RenderInfo's unit order, including culled units. Advance history once per frame.
        for (auto &[material, info] : renderInfoMap)
            for (auto &[id, unit] : info->units)
            {
                *models++ = unit->motionHistoryValid ? unit->previousModelMatrix : glm::mat4(0.0f);
                unit->previousModelMatrix = unit->modelMatrix;
                unit->motionHistoryValid = true;
            }
    }

    void GBufferPass::OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx)
    {
        gbuffer->Recreate(ctx->width, ctx->height);
        for (int i = 0; i < GBUFFER_CNT; ++i)
            frameGraph.SetTransientImageCreateInfo(gbuffer->GetResourceID(i), gbuffer->CreateImageInfo(i));
    }

    void GBufferPass::onTransientResourcesReady(FrameGraph &frameGraph, uint32_t currentFrame)
    {
        gbuffer->CreateImageViews(frameGraph, currentFrame);
    }
}
