#include <render/deferred_lighting.hpp>

namespace vke_render
{
    struct DeferredLightingConstants
    {
        uint32_t directionalLightCnt;
        uint32_t useSSAO;
    };

    void DeferredLightingPass::constructFrameGraph(FrameGraph &frameGraph,
                                                   std::map<std::string, vke_ds::id32_t> &blackboard,
                                                   ResourceNodeIDMap &currentResourceNodeID)
    {
        vke_ds::id32_t irradianceResourceID = blackboard.at("skyIrradianceLUT");
        vke_ds::id32_t specularResourceID = blackboard.at("skySpecularLUT");
        vke_ds::id32_t irradianceOutResourceNodeID = currentResourceNodeID[irradianceResourceID];
        vke_ds::id32_t specularOutResourceNodeID = currentResourceNodeID[specularResourceID];

        hdrColorImageIndex = hdrColorManager->GetLatestImageIndex();
        vke_ds::id32_t hdrColorResourceID = hdrColorManager->GetResourceID(hdrColorImageIndex);
        vke_ds::id32_t lightingOutColorResourceNodeID = frameGraph.AllocResourceNode("deferredLightingOutHDRColor", hdrColorResourceID);

        lightingTaskNodeID = frameGraph.AllocTaskNode("deferred lighting", RENDER_TASK,
                                                      std::bind(&DeferredLightingPass::Render, this,
                                                                std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));
        frameGraph.AddTransientReadyCallback(std::bind(&DeferredLightingPass::onTransientResourcesReady, this, std::placeholders::_1, std::placeholders::_2));

        frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID[blackboard["pointLightClusterBuffer"]], 0,
                                          VK_ACCESS_SHADER_READ_BIT,
                                          VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE);
        frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID[blackboard["spotLightClusterBuffer"]], 0,
                                          VK_ACCESS_SHADER_READ_BIT,
                                          VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE);

        for (int i = 0; i < GBUFFER_SURFACE_CNT; i++)
            frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID.at(gbuffer->GetResourceID(i)), 0,
                                              VK_ACCESS_SHADER_READ_BIT,
                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                              VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                              VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL);

        frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID.at(blackboard.at("depthAttachment")), 0,
                                          VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto shadowMapIt = blackboard.find("directionalShadowMap0");
        if (shadowMapIt != blackboard.end())
            frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID[shadowMapIt->second], 0,
                                              VK_ACCESS_SHADER_READ_BIT,
                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                              VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto spotShadowMapIt = blackboard.find("spotShadowMap");
        if (spotShadowMapIt != blackboard.end())
            frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID[spotShadowMapIt->second], 0,
                                              VK_ACCESS_SHADER_READ_BIT,
                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                              VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto pointShadowMapIt = blackboard.find("pointShadowMap");
        if (pointShadowMapIt != blackboard.end())
            frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID[pointShadowMapIt->second], 0,
                                              VK_ACCESS_SHADER_READ_BIT,
                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                              VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, hdrColorManager->GetResourceNodeID(hdrColorImageIndex), lightingOutColorResourceNodeID,
                                          VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

        auto ssaoIt = blackboard.find("ssao");
        if (ssaoIt != blackboard.end())
            frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, currentResourceNodeID[ssaoIt->second], 0,
                                              VK_ACCESS_SHADER_READ_BIT,
                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                              VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, irradianceOutResourceNodeID, 0,
                                          VK_ACCESS_SHADER_READ_BIT,
                                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        frameGraph.AddTaskNodeResourceRef(lightingTaskNodeID, specularOutResourceNodeID, 0,
                                          VK_ACCESS_SHADER_READ_BIT,
                                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                          VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        hdrColorManager->UpdateResourceNode(hdrColorImageIndex, lightingOutColorResourceNodeID);
    }

    void DeferredLightingPass::allocateDescriptorSet()
    {
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
            lightingDescriptorSets[i] = lightingShader->CreateDescriptorSet(1);
    }

    void DeferredLightingPass::updateDescriptorSet(uint32_t currentFrame)
    {
        const uint32_t extraTextureCnt = 5;
        const uint32_t environmentBinding = GBUFFER_SURFACE_CNT + 1;
        VkWriteDescriptorSet descriptorWrites[GBUFFER_SURFACE_CNT + extraTextureCnt];
        VkDescriptorImageInfo imageInfos[GBUFFER_SURFACE_CNT + extraTextureCnt];

        for (int i = 0; i < GBUFFER_SURFACE_CNT; ++i)
        {
            imageInfos[i] = {gbuffer->sampler, gbuffer->imageViews[i][currentFrame], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            vke_render::ConstructDescriptorSetWrite(descriptorWrites[i], lightingDescriptorSets[currentFrame], i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &(imageInfos[i]));
        }

        imageInfos[GBUFFER_SURFACE_CNT] = getDepthDescriptor(currentFrame);
        ConstructDescriptorSetWrite(descriptorWrites[GBUFFER_SURFACE_CNT], lightingDescriptorSets[currentFrame],
                                    GBUFFER_SURFACE_CNT, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                    &imageInfos[GBUFFER_SURFACE_CNT]);

        CubeMap *skyIrradianceLUT = skyboxManager->GetSkyIrradianceLUT(currentFrame);
        CubeMap *skySpecularLUT = skyboxManager->GetSkySpecularLUT(currentFrame);

        imageInfos[environmentBinding] = {skyIrradianceLUT->sampler, skyIrradianceLUT->imageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        vke_render::ConstructDescriptorSetWrite(descriptorWrites[environmentBinding], lightingDescriptorSets[currentFrame], environmentBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &(imageInfos[environmentBinding]));

        imageInfos[environmentBinding + 1] = {skySpecularLUT->sampler, skySpecularLUT->imageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        vke_render::ConstructDescriptorSetWrite(descriptorWrites[environmentBinding + 1], lightingDescriptorSets[currentFrame], environmentBinding + 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &(imageInfos[environmentBinding + 1]));

        imageInfos[environmentBinding + 2] = {brdfLUT->textureSampler, brdfLUT->textureImageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        vke_render::ConstructDescriptorSetWrite(descriptorWrites[environmentBinding + 2], lightingDescriptorSets[currentFrame], environmentBinding + 2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &(imageInfos[environmentBinding + 2]));

        VkSampler ambientOcclusionSampler = ssaoSampler != VK_NULL_HANDLE ? ssaoSampler : defaultOcclusionTexture->textureSampler;
        VkImageView ambientOcclusionView = ssaoImageViewGetter ? ssaoImageViewGetter(currentFrame) : defaultOcclusionTexture->textureImageView;
        imageInfos[environmentBinding + 3] = {ambientOcclusionSampler, ambientOcclusionView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        vke_render::ConstructDescriptorSetWrite(descriptorWrites[environmentBinding + 3], lightingDescriptorSets[currentFrame], environmentBinding + 3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &(imageInfos[environmentBinding + 3]));

        vkUpdateDescriptorSets(globalLogicalDevice, GBUFFER_SURFACE_CNT + extraTextureCnt, descriptorWrites, 0, nullptr);
    }

    void DeferredLightingPass::createGraphicsPipeline()
    {
        VkPipelineRenderingCreateInfo pipelineRenderingCreateInfo{};
        pipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        pipelineRenderingCreateInfo.pNext = nullptr;
        pipelineRenderingCreateInfo.colorAttachmentCount = 1;
        static constexpr VkFormat hdrFormat = HDRColorManager::HDR_COLOR_FORMAT;
        pipelineRenderingCreateInfo.pColorAttachmentFormats = &hdrFormat;
        pipelineRenderingCreateInfo.depthAttachmentFormat = context->depthFormat;

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_FALSE;
        depthStencil.depthWriteEnable = VK_FALSE;
        depthStencil.depthBoundsTestEnable = VK_FALSE;
        depthStencil.stencilTestEnable = VK_FALSE;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.blendEnable = VK_TRUE;
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;

        VkPipelineColorBlendStateCreateInfo colorBlending{};
        colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &blendAttachment;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.pColorBlendState = &colorBlending;
        pipelineInfo.pNext = &pipelineRenderingCreateInfo;
        pipelineInfo.pDepthStencilState = &depthStencil;

        std::vector<uint32_t> vertexAttributeSizes;
        renderPipeline = std::make_unique<GraphicsPipeline>(lightingShader, vertexAttributeSizes, VK_VERTEX_INPUT_RATE_VERTEX, pipelineInfo);
    }

    void DeferredLightingPass::Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex)
    {
        VkRenderingAttachmentInfo colorAttachmentInfo{};
        colorAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        colorAttachmentInfo.pNext = nullptr;
        colorAttachmentInfo.imageView = hdrColorManager->GetImageView(hdrColorImageIndex, currentFrame);
        colorAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        colorAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAttachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.pNext = nullptr;
        renderingInfo.renderArea = {{0, 0}, {context->width, context->height}};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachments = &colorAttachmentInfo;
        renderingInfo.pDepthAttachment = nullptr; //&depthAttachmentInfo;

        vkCmdBeginRendering(commandBuffer, &renderingInfo);
        renderPipeline->Bind(commandBuffer);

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

        VkDescriptorSet descriptorSets[3] = {globalDescriptorSets[currentFrame], lightingDescriptorSets[currentFrame],
                                             shadowManager->GetDeferredLightingDescriptorSet(currentFrame)};

        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                renderPipeline->pipelineLayout, 0, 3, descriptorSets, 0, nullptr);

        DeferredLightingConstants constants{
            lightManager->GetLightCnt(LightType::DIRECTIONAL_LIGHT),
            ssaoImageViewGetter ? 1u : 0u};
        vkCmdPushConstants(commandBuffer, renderPipeline->pipelineLayout, VK_SHADER_STAGE_ALL, 0,
                           sizeof(DeferredLightingConstants), &constants);
        vkCmdDraw(commandBuffer, 3, 1, 0, 0);
        vkCmdEndRendering(commandBuffer);
    }

    void DeferredLightingPass::OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx)
    {
    }

    void DeferredLightingPass::onTransientResourcesReady(FrameGraph &, uint32_t currentFrame)
    {
        updateDescriptorSet(currentFrame);
    }
}
