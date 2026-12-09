#include <editor/editor.hpp>
#include <component/skeleton_animator.hpp>

namespace vke_editor
{
    void Editor::drawSocketAttachmentComponent()
    {
        auto *attachment = sceneManager->registry.try_get<vke_component::SocketAttachment>(selectedEntity);
        if (!attachment || !ImGui::TreeNodeEx("SocketAttachment", ImGuiTreeNodeFlags_DefaultOpen))
            return;
        auto apply = [&](const vke_component::SocketAttachmentData &data)
        {
            if (auto result = attachment->BindSocket(sceneManager->registry, selectedEntity, data); !result)
                VKE_LOG_ERROR("Cannot bind socket attachment: {}", result.error())
        };
        const auto parent = sceneManager->registry.get<vke_common::Transform>(selectedEntity).parent;
        const auto *object = sceneManager->registry.try_get<vke_common::GameObject>(parent);
        ImGui::Text("Parent: %s", object ? object->name.c_str() : "None");
        if (const auto *animator = sceneManager->registry.try_get<vke_component::SkeletonAnimator>(parent))
        {
            const auto &name = attachment->GetData().socketName;
            ImGui::BeginDisabled(sceneManager->IsPendingDestroy(selectedEntity));
            if (ImGui::BeginCombo("Socket", name.empty() ? "None" : name.c_str()))
            {
                if (ImGui::Selectable("None", name.empty()))
                    apply({});
                for (const auto &socket : animator->skeleton->sockets)
                    if (ImGui::Selectable(socket.name.c_str(), socket.name == name))
                    {
                        vke_component::SocketAttachmentData data;
                        data.socketName = socket.name;
                        apply(data);
                    }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
        }
        else
            ImGui::TextUnformatted("Parent requires SkeletonAnimator to bind a socket.");
        ImGui::TextUnformatted("Follows the socket position, rotation and scale.");
        ImGui::TreePop();
    }

    static std::string AssetDisplayName(vke_common::AssetHandle handle, const char *name)
    {
        if (handle == 0)
            return "0  <none>";
        return std::to_string(handle) + "  " + (name ? name : "<missing>");
    }

    static void DrawReadOnlyAsset(const char *label, const std::string &displayName)
    {
        std::vector<char> value(displayName.begin(), displayName.end());
        value.push_back('\0');

        ImGui::BeginDisabled();
        ImGui::InputText(label, value.data(), value.size(), ImGuiInputTextFlags_ReadOnly);
        ImGui::EndDisabled();
    }

    void Editor::drawSkeletonAnimatorComponent()
    {
        if (selectedEntity == entt::null ||
            !sceneManager->registry.all_of<vke_component::SkeletonAnimator>(selectedEntity))
            return;

        if (!ImGui::TreeNodeEx("SkeletonAnimator", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        const vke_component::SkeletonAnimator &animator =
            sceneManager->registry.get<vke_component::SkeletonAnimator>(selectedEntity);
        const vke_common::AssetHandle materialHandle =
            animator.material == nullptr ? 0 : animator.material->handle;
        const vke_common::AssetHandle meshHandle =
            animator.renderUnit == nullptr || animator.renderUnit->mesh == nullptr
                ? 0
                : animator.renderUnit->mesh->handle;
        const vke_common::AssetHandle skeletonHandle =
            animator.skeleton == nullptr ? 0 : animator.skeleton->handle;

        {
            auto *mat = ShowAssetReadResult(vke_common::AssetManager::GetMaterialAssetReadOnly(materialHandle));
            DrawReadOnlyAsset("Material", AssetDisplayName(materialHandle, mat ? mat->name.c_str() : nullptr));
        }
        {
            auto *meshAsset = ShowAssetReadResult(vke_common::AssetManager::GetMeshAssetReadOnly(meshHandle));
            DrawReadOnlyAsset("Mesh", AssetDisplayName(meshHandle, meshAsset ? meshAsset->name.c_str() : nullptr));
        }
        {
            auto *skel = ShowAssetReadResult(vke_common::AssetManager::GetSkeletonAssetReadOnly(skeletonHandle));
            DrawReadOnlyAsset("Skeleton", AssetDisplayName(skeletonHandle, skel ? skel->name.c_str() : nullptr));
        }
        if (ImGui::TreeNodeEx("Animations", ImGuiTreeNodeFlags_DefaultOpen))
        {
            for (size_t i = 0; i < animator.animations.size(); ++i)
            {
                const vke_component::SkeletonAnimator::AnimationState &state = animator.animations[i];
                const vke_common::AssetHandle animationHandle =
                    state.animation == nullptr ? 0 : state.animation->handle;
                ImGui::PushID(static_cast<int>(i));
                {
                    auto *anim = ShowAssetReadResult(vke_common::AssetManager::GetAnimationAssetReadOnly(animationHandle));
                    DrawReadOnlyAsset("Animation", AssetDisplayName(animationHandle, anim ? anim->name.c_str() : nullptr));
                }
                ImGui::Text("Weight: %.3f  Speed: %.3f  Time: %.3f  Loop: %s",
                            state.weight,
                            state.playbackSpeed,
                            state.timeRatio,
                            state.loop ? "true" : "false");
                ImGui::Separator();
                ImGui::PopID();
            }
            ImGui::TreePop();
        }

        ImGui::TreePop();
    }
}
