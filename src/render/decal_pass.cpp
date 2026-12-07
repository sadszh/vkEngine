#include <render/decal_pass.hpp>
#include <asset/asset_manager.hpp>

namespace vke_render
{
    DecalPass::MaterialState::~MaterialState()
    {
        VulkanResourceManager::FreeDescriptorSet(textures);
    }

    DecalPass::~DecalPass()
    {
        for (auto set : depthDescriptorSets)
            VulkanResourceManager::FreeDescriptorSet(set);
    }

    vke_common::Result<void> DecalPass::ValidateMaterial(const Material &material)
    {
        const auto &shader = *material.shader;
        const auto constants = shader.pushConstantRangeMap.begin();
        if (shader.pushConstantRangeMap.size() != 1 || constants->second.offset != 0 || constants->second.size != 96)
            return std::unexpected("decal material requires a 96-byte decal push constant block");
        if (shader.bindingInfoMap.size() != 3)
            return std::unexpected("decal shader requires camera, depth and material descriptor sets");
        for (uint32_t set = 0; set < 3; ++set)
        {
            const auto it = shader.bindingInfoMap.find(set);
            const uint32_t count = set == 2 ? 2 : 1;
            if (it == shader.bindingInfoMap.end() || it->second.size() != count)
                return std::unexpected("invalid decal descriptor set");
            for (uint32_t binding = 0; binding < count; ++binding)
            {
                const auto &info = it->second[binding];
                if (info.binding != binding || info.descriptorCount != 1 ||
                    info.descriptorType != (set == 0 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER))
                    return std::unexpected("invalid decal descriptor binding");
            }
        }
        if (material.textures.size() != 2 || !material.textureBindingInfos || material.textureBindingInfos->size() != 2)
            return std::unexpected("decal material requires base color and metallic/roughness textures");
        for (uint32_t i = 0; i < 2; ++i)
        {
            const auto &binding = (*material.textureBindingInfos)[i];
            if (binding.binding != i || binding.offset != 0 || binding.cnt != 1)
                return std::unexpected("decal textures must bind individually at bindings 0 and 1");
        }
        if (material.pushConstantInfos)
            for (const auto &info : *material.pushConstantInfos)
                if (info.size == 0 || (info.offset % 4) != 0 || (info.size % 4) != 0 ||
                    info.offset < 64 || info.offset > 96 || info.size > 96 - info.offset)
                    return std::unexpected("decal material constants must lie within bytes 64..95");
        return {};
    }

    void DecalPass::Init(int subpassID, FrameGraph &graph,
                         std::map<std::string, vke_ds::id32_t> &blackboard, ResourceNodeIDMap &current)
    {
        RenderPassBase::Init(subpassID, graph, blackboard, current);
        gbuffer = GBuffer::GetInstance();
        auto shader = vke_common::AssetManager::LoadVertFragShader(vke_common::BUILTIN_VFSHADER_DECAL_ID);
        VKE_FATAL_IF(!shader, "{}", shader.error())
        for (auto &set : depthDescriptorSets)
            set = (*shader)->CreateDescriptorSet(1);
        const auto task = graph.AllocTaskNode("decal", RENDER_TASK,
                                              std::bind(&DecalPass::Render, this, std::placeholders::_1, std::placeholders::_2,
                                                        std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));
        for (uint32_t index : {0u, 2u})
        {
            const auto resource = gbuffer->GetResourceID(index);
            const auto output = graph.AllocResourceNode("decalGBuffer" + std::to_string(index), resource);
            graph.AddTaskNodeResourceRef(task, current.at(resource), output,
                                         VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                         VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                         VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_STORE, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            current[resource] = output;
        }
        graph.AddTaskNodeResourceRef(task, current.at(gbuffer->GetResourceID(3)), 0,
                                     VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                     VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        graph.AddTransientReadyCallback(std::bind(&DecalPass::onTransientResourcesReady, this,
                                                  std::placeholders::_1, std::placeholders::_2));
    }

    void DecalPass::Reset()
    {
        units.clear();
        materials.clear();
        allocator = vke_ds::NaiveIDAllocator<vke_ds::id64_t>(1);
    }

    void DecalPass::RegisterMaterial(const std::shared_ptr<Material> &material)
    {
        if (materials.contains(material.get()))
            return;
        auto state = std::make_unique<MaterialState>();
        state->material = material;
        state->textures = material->shader->CreateDescriptorSet(2);
        material->UpdateDescriptorSet(state->textures);
        const VkFormat formats[] = {gbufferFormats[0], gbufferFormats[2]};
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 2;
        rendering.pColorAttachmentFormats = formats;
        VkPipelineColorBlendAttachmentState attachments[2]{};
        for (auto &attachment : attachments)
        {
            attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
            attachment.blendEnable = VK_TRUE;
            attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            attachment.colorBlendOp = VK_BLEND_OP_ADD;
            attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            attachment.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blend.attachmentCount = 2;
        blend.pAttachments = attachments;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.cullMode = VK_CULL_MODE_NONE;
        VkGraphicsPipelineCreateInfo pipeline{};
        pipeline.pNext = &rendering;
        pipeline.pColorBlendState = &blend;
        pipeline.pRasterizationState = &raster;
        state->pipeline = std::make_unique<GraphicsPipeline>(material->shader, std::vector<uint32_t>{}, VK_VERTEX_INPUT_RATE_VERTEX, pipeline);
        materials.emplace(material.get(), std::move(state));
    }

    vke_ds::id64_t DecalPass::AddUnit(DecalUnit *unit)
    {
        if (unit->material)
            RegisterMaterial(unit->material);
        const auto id = allocator.Alloc();
        units.emplace(id, unit);
        return id;
    }

    void DecalPass::updateDepthDescriptor(uint32_t frame)
    {
        // GBuffer image views are populated by their resource-ready callback.
        if (gbuffer->imageViews[3][frame] == VK_NULL_HANDLE)
            return;
        VkDescriptorImageInfo image{gbuffer->sampler, gbuffer->imageViews[3][frame], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{};
        ConstructDescriptorSetWrite(write, depthDescriptorSets[frame], 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &image);
        vkUpdateDescriptorSets(globalLogicalDevice, 1, &write, 0, nullptr);
    }

    void DecalPass::onTransientResourcesReady(FrameGraph &, uint32_t frame)
    {
        updateDepthDescriptor(frame);
    }

    VkRect2D DecalPass::projectionScissor(const glm::mat4 &matrix) const
    {
        glm::vec2 minimum(1.0f), maximum(-1.0f);
        for (uint32_t corner = 0; corner < 8; ++corner)
        {
            const glm::vec4 clip = matrix * glm::vec4(
                                                (corner & 1) ? 0.5f : -0.5f, (corner & 2) ? 0.5f : -0.5f,
                                                (corner & 4) ? 0.5f : -0.5f, 1.0f);
            if (clip.w <= 0.0f || clip.z <= 0.0f)
                return {{0, 0}, {context->width, context->height}};
            minimum = glm::min(minimum, glm::vec2(clip) / clip.w);
            maximum = glm::max(maximum, glm::vec2(clip) / clip.w);
        }
        const glm::vec2 extent(context->width, context->height);
        const glm::ivec2 lo = glm::floor((glm::clamp(minimum, -1.0f, 1.0f) * 0.5f + 0.5f) * extent);
        const glm::ivec2 hi = glm::ceil((glm::clamp(maximum, -1.0f, 1.0f) * 0.5f + 0.5f) * extent);
        return {{lo.x, lo.y}, {static_cast<uint32_t>(hi.x - lo.x), static_cast<uint32_t>(hi.y - lo.y)}};
    }

    void DecalPass::Render(TaskNode &, FrameGraph &, VkCommandBuffer commandBuffer, uint32_t frame, uint32_t)
    {
        if (units.empty())
            return;
        VkRenderingAttachmentInfo attachments[2]{};
        for (uint32_t i = 0; i < 2; ++i)
        {
            attachments[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            attachments[i].imageView = gbuffer->imageViews[i * 2][frame];
            attachments[i].imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachments[i].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            attachments[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        }
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {context->width, context->height}};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 2;
        rendering.pColorAttachments = attachments;
        vkCmdBeginRendering(commandBuffer, &rendering);
        const VkViewport viewport{0, 0, static_cast<float>(context->width), static_cast<float>(context->height), 0, 1};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        const glm::mat4 viewProjection = cameraInfo->projection * cameraInfo->view;
        const Frustum frustum(viewProjection);
        const AABB bounds{glm::vec3(-0.5f), glm::vec3(0.5f)};
        for (auto &[id, unit] : units)
        {
            if (!unit->material || !unit->visible || !frustum.Intersects(bounds, unit->model))
                continue;
            const VkRect2D scissor = projectionScissor(viewProjection * unit->model);
            if (scissor.extent.width == 0 || scissor.extent.height == 0)
                continue;
            auto &state = *materials.at(unit->material.get());
            state.pipeline->Bind(commandBuffer);
            const VkDescriptorSet sets[] = {globalDescriptorSets[frame], depthDescriptorSets[frame], state.textures};
            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, state.pipeline->pipelineLayout, 0, 3, sets, 0, nullptr);
            struct Constants
            {
                glm::mat4 worldToDecal;
                glm::vec4 tint;
                glm::vec4 surface;
            } constants{unit->worldToDecal, glm::vec4(1.0f), glm::vec4(0, 1, 0, 0)};
            vkCmdPushConstants(commandBuffer, state.pipeline->pipelineLayout, VK_SHADER_STAGE_ALL, 0, sizeof(constants), &constants);
            state.material->SetPushConstants(commandBuffer, state.pipeline->pipelineLayout);
            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
            vkCmdDraw(commandBuffer, 3, 1, 0, 0);
        }
        vkCmdEndRendering(commandBuffer);
    }
}
