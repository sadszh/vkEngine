#include <editor/editor.hpp>
#include <component/renderable_object.hpp>
#include <binary_io.hpp>
#include <cstring>
#include <fstream>
#include <limits>

namespace vke_editor
{
    static std::string AssetDisplayName(vke_common::AssetHandle handle, const char *name)
    {
        if (handle == 0)
            return "0  <none>";
        return std::to_string(handle) + "  " + (name ? name : "<missing>");
    }

    static vke_common::Result<void> CreateShapeFromMesh(const vke_render::Mesh &mesh, bool convex)
    {
        using namespace vke_common;
        std::vector<char> vertexBytes, indexBytes;
        mesh.ReadData(vertexBytes, indexBytes);
        std::vector<float> positions;
        std::vector<uint32_t> indices;
        for (const auto &info : mesh.infos)
        {
            if (!info.vertexCnt || !info.indexCnt || info.vertexSize % info.vertexCnt || info.indexSize % info.indexCnt ||
                info.vertexOffset > vertexBytes.size() || info.vertexSize > vertexBytes.size() - info.vertexOffset ||
                info.indexOffset > indexBytes.size() || info.indexSize > indexBytes.size() - info.indexOffset ||
                info.vertexSize / info.vertexCnt < sizeof(float) * 3 ||
                (info.indexSize / info.indexCnt != 2 && info.indexSize / info.indexCnt != 4) ||
                info.vertexCnt > UINT32_MAX - positions.size() / 3 || info.indexCnt > UINT32_MAX - indices.size())
                return std::unexpected("invalid mesh geometry");
            const uint32_t base = static_cast<uint32_t>(positions.size() / 3);
            for (uint64_t i = 0; i < info.vertexCnt; ++i)
            {
                float position[3];
                std::memcpy(position, vertexBytes.data() + info.vertexOffset + i * (info.vertexSize / info.vertexCnt), sizeof(position));
                positions.insert(positions.end(), position, position + 3);
            }
            if (!convex)
            {
                for (uint64_t i = 0; i < info.indexCnt; ++i)
                {
                    uint32_t index = 0;
                    const auto stride = info.indexSize / info.indexCnt;
                    std::memcpy(&index, indexBytes.data() + info.indexOffset + i * stride, stride);
                    if (index >= info.vertexCnt)
                        return std::unexpected("mesh index out of range");
                    indices.push_back(base + index);
                }
            }
        }
        const auto directory = Paths::Project("Assets/PhysicsShapes");
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec)
            return std::unexpected("cannot create shape directory: " + ec.message());
        std::filesystem::path relative;
        for (uint32_t i = 1;; ++i)
        {
            relative = std::filesystem::path("Assets/PhysicsShapes") / ("shape_" + std::to_string(i) + ".shapegeom");
            const bool exists = std::filesystem::exists(Paths::Project(relative), ec);
            if (ec)
                return std::unexpected(ec.message());
            if (!exists)
                break;
        }
        const auto full = Paths::Project(relative);
        std::ofstream output(full, std::ios::binary | std::ios::noreplace);
        if (!output)
            return std::unexpected("cannot create shape geometry");
        const uint32_t vertexCount = static_cast<uint32_t>(positions.size() / 3);
        const uint32_t indexCount = static_cast<uint32_t>(indices.size());
        WriteBytes(output, &vertexCount, sizeof(vertexCount));
        WriteBytes(output, positions.data(), positions.size() * sizeof(float));
        if (!convex)
        {
            WriteBytes(output, &indexCount, sizeof(indexCount));
            WriteBytes(output, indices.data(), indices.size() * sizeof(uint32_t));
        }
        output.close();
        if (!output)
        {
            std::filesystem::remove(full, ec);
            return std::unexpected("cannot write shape geometry");
        }
        PhysicsShapeAsset asset;
        asset.name = PathToUTF8(relative.stem());
        asset.path = relative;
        asset.shape.type = convex ? vke_physics::PHYSICS_SHAPE_CONVEX : vke_physics::PHYSICS_SHAPE_MESH;
        asset.shape.geometryPath = relative;
        auto *db = AssetManager::GetAssetDB();
        const auto id = db->CreatePhysicsShapeAsset(std::move(asset));
        auto loaded = AssetManager::LoadPhysicsShape(id);
        if (!loaded)
        {
            db->RemovePhysicsShapeAsset(id);
            std::filesystem::remove(full, ec);
            return std::unexpected(loaded.error());
        }
        if (auto result = db->SyncAll(); !result)
        {
            db->RemovePhysicsShapeAsset(id);
            std::filesystem::remove(full, ec);
            return result;
        }
        return {};
    }

    void Editor::drawRenderableObjectComponent()
    {
        if (selectedEntity == entt::null ||
            !sceneManager->registry.all_of<vke_component::RenderableObject>(selectedEntity))
            return;

        if (!ImGui::TreeNodeEx("RenderableObject", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        vke_component::RenderableObject &renderable =
            sceneManager->registry.get<vke_component::RenderableObject>(selectedEntity);
        const vke_common::AssetHandle materialHandle =
            renderable.material == nullptr ? 0 : renderable.material->handle;
        const vke_common::AssetHandle meshHandle =
            renderable.renderUnit == nullptr || renderable.renderUnit->mesh == nullptr
                ? 0
                : renderable.renderUnit->mesh->handle;

        {
            auto *mat = ShowAssetReadResult(vke_common::AssetManager::GetMaterialAssetReadOnly(materialHandle));
            const std::string selectedMaterial = AssetDisplayName(materialHandle, mat ? mat->name.c_str() : nullptr);
            if (ImGui::BeginCombo("Material", selectedMaterial.c_str()))
            {
                ShowAssetIterationResult(vke_common::AssetManager::IterateMaterialAsset([&](const vke_common::MaterialAsset &asset)
                                                                                        {
                    const vke_common::AssetHandle assetHandle = asset.id;
                    const bool selected = assetHandle == materialHandle;
                    const std::string materialLabel = std::to_string(assetHandle) + "  " + asset.name;
                    if (ImGui::Selectable(materialLabel.c_str(), selected))
                    {
                        auto material = vke_common::AssetManager::LoadMaterial(assetHandle);
                        if (material)
                            renderable.SetMaterial(*material);
                        else
                            VKE_LOG_ERROR("Cannot set material: {}", material.error())
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus(); }));
                ImGui::EndCombo();
            }
        }

        bool castsShadow = renderable.castsShadow;
        if (ImGui::Checkbox("Cast Shadow", &castsShadow))
            renderable.SetCastShadow(castsShadow);

        {
            auto *meshAsset = ShowAssetReadResult(vke_common::AssetManager::GetMeshAssetReadOnly(meshHandle));
            const std::string selectedMesh = AssetDisplayName(meshHandle, meshAsset ? meshAsset->name.c_str() : nullptr);
            if (ImGui::BeginCombo("Mesh", selectedMesh.c_str()))
            {
                ShowAssetIterationResult(vke_common::AssetManager::IterateMeshAsset([&](const vke_common::MeshAsset &asset)
                                                                                    {
                    const vke_common::AssetHandle assetHandle = asset.id;
                    const bool selected = assetHandle == meshHandle;
                    const std::string meshLabel = std::to_string(assetHandle) + "  " + asset.name;
                    if (ImGui::Selectable(meshLabel.c_str(), selected))
                    {
                        auto loaded = vke_common::AssetManager::LoadMesh(assetHandle);
                        if (loaded)
                        {
                            std::shared_ptr<const vke_render::Mesh> mesh = std::move(*loaded);
                            renderable.SetMesh(mesh);
                        }
                        else
                            VKE_LOG_ERROR("Cannot set mesh: {}", loaded.error())
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus(); }));
                ImGui::EndCombo();
            }
        }

        if (renderable.renderUnit && renderable.renderUnit->mesh)
        {
            if (ImGui::Button("Create Mesh Shape"))
            {
                if (auto result = CreateShapeFromMesh(*renderable.renderUnit->mesh, false); !result)
                    VKE_LOG_ERROR("Cannot create mesh shape: {}", result.error())
                else
                    assetDirectoryTree = {};
            }
            ImGui::SameLine();
            if (ImGui::Button("Create Convex Shape"))
            {
                if (auto result = CreateShapeFromMesh(*renderable.renderUnit->mesh, true); !result)
                    VKE_LOG_ERROR("Cannot create convex shape: {}", result.error())
                else
                    assetDirectoryTree = {};
            }
        }

        ImGui::TreePop();
    }
}
