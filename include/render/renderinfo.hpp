#ifndef RENDER_INFO_H
#define RENDER_INFO_H

#include <render/material.hpp>
#include <render/mesh.hpp>
#include <render/frustum.hpp>
#include <render/camera.hpp>
#include <render/pipeline.hpp>
#include <ds/id_allocator.hpp>
#include <optional>

namespace vke_render
{
    struct RenderUnit
    {
        std::shared_ptr<const Mesh> mesh;
        std::vector<PushConstantInfo> pushConstantInfos;
        uint32_t perPrimitiveStart;
        VkDescriptorSet perUnitDescriptorSet;
        bool ownsDescriptorSet = true;
        glm::mat4 modelMatrix{1.0f};
        glm::mat4 previousModelMatrix{1.0f};
        bool motionHistoryValid = false;
        uint32_t selectedLod = 0;
        const RenderUnit *lodSource = nullptr;

        RenderUnit() : perPrimitiveStart(0), perUnitDescriptorSet(nullptr) {}

        RenderUnit(std::shared_ptr<const Mesh> &msh, const glm::mat4 &model, VkDescriptorSet descriptorSet = nullptr, bool ownsDescriptorSet = true)
            : mesh(msh), perPrimitiveStart(0), perUnitDescriptorSet(descriptorSet), ownsDescriptorSet(ownsDescriptorSet), modelMatrix(model) {}

        // GBuffer material and primitive constants start at GBUFFER_MATERIAL_CONSTANT_OFFSET.
        RenderUnit(std::shared_ptr<const Mesh> &msh, const glm::mat4 &model, std::vector<PushConstantInfo> &&cInfos, uint32_t perPrimitiveStart, VkDescriptorSet descriptorSet = nullptr, bool ownsDescriptorSet = true)
            : mesh(msh), pushConstantInfos(std::move(cInfos)), perPrimitiveStart(std::min(perPrimitiveStart, (uint32_t)pushConstantInfos.size())),
              perUnitDescriptorSet(descriptorSet), ownsDescriptorSet(ownsDescriptorSet), modelMatrix(model) {}

        RenderUnit(const RenderUnit &) = delete;
        RenderUnit &operator=(const RenderUnit &) = delete;

        ~RenderUnit()
        {
            if (ownsDescriptorSet)
                VulkanResourceManager::FreeDescriptorSet(perUnitDescriptorSet);
        }

        bool IsVisible(const Frustum &frustum) const
        {
            return !mesh->joints.empty() || frustum.Intersects(mesh->bounds, modelMatrix);
        }

        void UpdateLod(const CameraInfo &camera)
        {
            uint32_t next = 0;
            if (lodSource)
                next = lodSource->selectedLod;
            else if (!mesh->lods.empty())
            {
                const glm::mat4 mvp = camera.projection * camera.view * modelMatrix;
                float minY = std::numeric_limits<float>::infinity();
                float maxY = -std::numeric_limits<float>::infinity();
                bool intersectsNear = false;
                for (uint32_t corner = 0; corner < 8; ++corner)
                {
                    const glm::vec3 point((corner & 1) ? mesh->bounds.max.x : mesh->bounds.min.x,
                                          (corner & 2) ? mesh->bounds.max.y : mesh->bounds.min.y,
                                          (corner & 4) ? mesh->bounds.max.z : mesh->bounds.min.z);
                    const glm::vec4 clip = mvp * glm::vec4(point, 1.0f);
                    if (clip.w <= 0.0f || clip.z <= 0.0f)
                    {
                        intersectsNear = true;
                        break;
                    }
                    const float y = clip.y / clip.w;
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y);
                }
                if (!intersectsNear)
                {
                    const float screenHeightRatio = (maxY - minY) * 0.5f;
                    next = selectedLod;
                    while (next > 0 && screenHeightRatio > mesh->lods[next - 1].lodSwitchThreshold * 1.1f)
                        --next;
                    while (next < mesh->lods.size() && screenHeightRatio < mesh->lods[next].lodSwitchThreshold * 0.9f)
                        ++next;
                }
            }
            if (next != selectedLod)
            {
                selectedLod = next;
                motionHistoryValid = false;
            }
        }

        void Render(VkCommandBuffer &commandBuffer, VkPipelineLayout &pipelineLayout, int descriptorSetOffset)
        {
            if (mesh->infos.size() == 0)
                return;

            vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_ALL, 0, sizeof(modelMatrix), &modelMatrix);

            if (perUnitDescriptorSet != nullptr)
                vkCmdBindDescriptorSets(
                    commandBuffer,
                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                    pipelineLayout,
                    descriptorSetOffset,
                    1,
                    &perUnitDescriptorSet,
                    0, nullptr);

            for (int i = 0; i < perPrimitiveStart; i++)
            {
                auto &info = pushConstantInfos[i];
                vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_ALL, info.offset, info.size, info.pValues);
            }

            if (mesh->infos.size() == 1)
            {
                for (int i = perPrimitiveStart; i < pushConstantInfos.size(); i++)
                {
                    auto &info = pushConstantInfos[i];
                    vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_ALL, info.offset, info.size, info.pValues);
                }
                mesh->Render(commandBuffer, selectedLod);
                return;
            }

            VkIndexType prevIndexType = VK_INDEX_TYPE_MAX_ENUM;
            size_t innerOffset = 0;
            for (int i = 0; i < mesh->infos.size(); i++)
            {
                for (int j = perPrimitiveStart; j < pushConstantInfos.size(); j++)
                {
                    auto &info = pushConstantInfos[j];
                    vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_ALL, info.offset, info.size,
                                       ((char *)info.pValues) + i * info.size);
                }
                mesh->RenderPrimitive(commandBuffer, i, prevIndexType, selectedLod);
            }
        }
    };

    class RenderInfo
    {
    public:
        std::shared_ptr<Material> material;
        std::unique_ptr<GraphicsPipeline> renderPipeline;
        VkDescriptorSet commonDescriptorSet;
        std::map<vke_ds::id64_t, RenderUnit *> units;

        RenderInfo(std::shared_ptr<Material> &mat)
            : material(mat),
              commonDescriptorSet(nullptr)
        {
            if (material->textures.size() > 0)
            {
                commonDescriptorSet = material->shader->CreateDescriptorSet(1);
                material->UpdateDescriptorSet(commonDescriptorSet);
            }
        }

        ~RenderInfo()
        {
            VulkanResourceManager::FreeDescriptorSet(commonDescriptorSet);
        }

        void CreatePipeline(const std::vector<uint32_t> &vertexAttributeSizes,
                            VkVertexInputRate vertexInputRate,
                            VkGraphicsPipelineCreateInfo &pipelineInfo)
        {
            renderPipeline = std::make_unique<GraphicsPipeline>(
                material->shader, vertexAttributeSizes, vertexInputRate, pipelineInfo);
        }

        vke_ds::id64_t AddUnit(RenderUnit *unit)
        {
            vke_ds::id64_t id = allocator.Alloc();
            units[id] = unit;
            return id;
        }

        RenderUnit *GetUnit(vke_ds::id64_t id)
        {
            const auto &kv = units.find(id);
            if (kv == units.end())
                return nullptr;
            return kv->second;
        }

        void RemoveUnit(vke_ds::id64_t id)
        {
            units.erase(id);
        }

        void Render(VkCommandBuffer &commandBuffer, VkDescriptorSet globalDescriptorSet, const Frustum *frustum = nullptr, std::optional<uint32_t> previousModelIndex = std::nullopt)
        {
            int setcnt = 0;
            if (globalDescriptorSet != nullptr)
                vkCmdBindDescriptorSets(
                    commandBuffer,
                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                    renderPipeline->pipelineLayout,
                    setcnt++,
                    1,
                    &globalDescriptorSet,
                    0, nullptr);

            if (commonDescriptorSet != nullptr)
                vkCmdBindDescriptorSets(
                    commandBuffer,
                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                    renderPipeline->pipelineLayout,
                    setcnt++,
                    1,
                    &commonDescriptorSet,
                    0, nullptr);

            material->SetPushConstants(commandBuffer, renderPipeline->pipelineLayout);
            for (auto &unit : units)
            {
                if (frustum == nullptr || unit.second->IsVisible(*frustum))
                {
                    if (previousModelIndex)
                        vkCmdPushConstants(commandBuffer, renderPipeline->pipelineLayout, VK_SHADER_STAGE_ALL,
                                           GBUFFER_PREVIOUS_MODEL_INDEX_OFFSET, sizeof(uint32_t), &*previousModelIndex);
                    unit.second->Render(commandBuffer, renderPipeline->pipelineLayout, setcnt);
                }
                if (previousModelIndex)
                    ++*previousModelIndex;
            }
        }

    private:
        vke_ds::NaiveIDAllocator<vke_ds::id64_t> allocator;
    };
}

#endif
