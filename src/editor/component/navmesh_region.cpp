#include <editor/editor.hpp>
#include <navigation/navmesh_io.hpp>
#include <component/navmesh_region.hpp>
#include <navigation/navmesh_bake.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <unordered_set>

namespace vke_editor
{
    namespace
    {
        constexpr const char *NavMeshDirectory = "Assets/NavMesh";

        bool IsReservedFileName(const std::string &stem)
        {
            static const char *const reserved[] = {
                "CON", "PRN", "AUX", "NUL",
                "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
                "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
            std::string upper = stem;
            std::transform(upper.begin(), upper.end(), upper.begin(),
                           [](unsigned char character)
                           { return static_cast<char>(std::toupper(character)); });
            for (const char *name : reserved)
                if (upper == name)
                    return true;
            return false;
        }

        std::string SanitizeAssetStem(const std::string &name)
        {
            std::string stem = name;
            for (char &character : stem)
            {
                const unsigned char value = static_cast<unsigned char>(character);
                if (value < 0x20 || std::string("<>:\"/\\|?*").find(character) != std::string::npos)
                    character = '_';
            }
            while (!stem.empty() && (stem.back() == ' ' || stem.back() == '.'))
                stem.pop_back();
            if (IsReservedFileName(stem))
                stem.insert(stem.begin(), '_');
            return stem;
        }

        vke_common::Result<std::filesystem::path> MakeUniqueNavMeshPath(const std::string &entityName)
        {
            std::unordered_set<std::string> usedPaths;
            if (auto listed = vke_common::AssetManager::IterateNavMeshTilesAsset(
                    [&usedPaths](const vke_common::NavMeshTilesAsset &asset)
                    { usedPaths.insert(vke_common::PathToUTF8(asset.path)); });
                !listed)
                return std::unexpected("cannot list navmesh assets: " + listed.error());

            std::string stem = SanitizeAssetStem(entityName);
            if (stem.empty())
                stem = "NavMesh";

            const std::filesystem::path directory = vke_common::PathFromUTF8(NavMeshDirectory);
            std::filesystem::path relative = directory / vke_common::PathFromUTF8(stem + ".navmesh");
            for (int suffix = 2;; ++suffix)
            {
                std::error_code error;
                if (!usedPaths.contains(vke_common::PathToUTF8(relative)))
                {
                    const bool exists = std::filesystem::exists(vke_common::Paths::Project(relative), error);
                    if (error)
                        return std::unexpected(vke_common::PathToUTF8(relative) + ": cannot check navmesh path: " + error.message());
                    if (!exists)
                        return relative;
                }
                relative = directory / vke_common::PathFromUTF8(stem + " " + std::to_string(suffix) + ".navmesh");
            }
        }

        vke_common::Result<vke_common::AssetHandle> CreateNavMeshTilesAsset(
            const std::string &entityName, const vke_navmesh::NavMeshBakeResult &baked)
        {
            auto uniquePath = MakeUniqueNavMeshPath(entityName);
            if (!uniquePath)
                return std::unexpected(uniquePath.error());
            const std::filesystem::path relativePath = *uniquePath;
            const std::filesystem::path fullPath = vke_common::Paths::Project(relativePath);
            std::error_code error;
            std::filesystem::create_directories(fullPath.parent_path(), error);
            if (error)
                return std::unexpected("cannot create navmesh directory: " + error.message());
            if (auto written = vke_navmesh::WriteNavMeshFile(fullPath, baked.tiles); !written)
                return std::unexpected(written.error());

            vke_common::NavMeshTilesAsset asset;
            asset.name = vke_common::PathToUTF8(relativePath.stem());
            asset.path = relativePath;
            asset.navMeshId = baked.navMeshId;
            asset.agentConfig = baked.agentConfig;
            asset.settings = baked.settings;

            vke_common::AssetDBBase *database = vke_common::AssetManager::GetAssetDB();
            const vke_common::AssetHandle id = database->CreateNavMeshTilesAsset(std::move(asset));
            if (auto synced = database->SyncAll(); !synced)
            {
                database->RemoveNavMeshTilesAsset(id);
                std::error_code removeError;
                std::filesystem::remove(fullPath, removeError);
                std::string message = synced.error();
                if (removeError)
                    message += "; remove navmesh file " + vke_common::PathToUTF8(fullPath) + ": " + removeError.message();
                return std::unexpected(std::move(message));
            }
            return id;
        }
    }

    void Editor::drawNavMeshLinkComponent()
    {
        auto *component = sceneManager->registry.try_get<vke_component::NavMeshLink>(selectedEntity);
        if (!component || !ImGui::CollapsingHeader("NavMeshLink"))
            return;
        auto &data = component->data;
        auto &link = data.link;
        ImGui::InputScalar("Link NavMesh ID", ImGuiDataType_U32, &data.navMeshId);
        ImGui::InputScalar("Link ID", ImGuiDataType_U32, &link.id);
        ImGui::DragFloat3("Link start", &link.start.x, 0.1f);
        ImGui::DragFloat3("Link end", &link.end.x, 0.1f);
        ImGui::DragFloat("Attachment radius", &link.radius, 0.05f, 0.01f, 100.0f);
        ImGui::Checkbox("Bidirectional", &link.bidirectional);
        ImGui::Checkbox("Initially enabled", &link.enabled);
        int area = link.surface.area, flags = link.surface.flags;
        if (ImGui::InputInt("Link area", &area))
            link.surface.area = static_cast<uint8_t>(std::clamp(area, 0, 63));
        if (ImGui::InputInt("Link flags", &flags))
            link.surface.flags = static_cast<uint16_t>(std::clamp(flags, 0, 65535));
        ImGui::TextWrapped("Endpoints are local; radius is in world units. Use a unique nonzero ID within the NavMesh. Rebuild after editing.");
    }

    void Editor::drawNavMeshSurfaceComponent()
    {
        auto *surface = sceneManager->registry.try_get<vke_component::NavMeshSurface>(selectedEntity);
        if (!surface || !ImGui::CollapsingHeader("NavMeshSurface"))
            return;
        int area = surface->area;
        int flags = surface->flags;
        if (ImGui::InputInt("Area", &area))
            surface->area = static_cast<uint8_t>(std::clamp(area, 0, 63));
        if (ImGui::InputInt("Flags", &flags))
            surface->flags = static_cast<uint16_t>(std::clamp(flags, 0, 65535));
        ImGui::TextWrapped("Applies to this entity and descendants. Nested surfaces override both values. Rebuild affected navmeshes after editing.");
    }

    void Editor::drawNavMeshRegionComponent()
    {
        if (selectedEntity == entt::null ||
            !sceneManager->registry.all_of<vke_component::NavMeshRegion>(selectedEntity))
            return;
        if (!ImGui::TreeNodeEx("NavMeshRegion", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        vke_component::NavMeshRegion &region =
            sceneManager->registry.get<vke_component::NavMeshRegion>(selectedEntity);
        ImGui::InputScalar("NavMesh ID", ImGuiDataType_U32, &region.navMeshId);
        ImGui::Checkbox("Collect Subtree Only", &region.collectSubtreeOnly);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Collect intersecting static geometry from this object and its descendants. Disable to collect from the entire scene.");
        ImGui::Checkbox("Updatable Tiles", &region.updatable);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Bake heightfield layers for Tile Cache rebuilding. Runtime obstacle updates are not implemented yet.");
        ImGui::InputFloat3("Center", glm::value_ptr(region.center));
        glm::vec3 halfExtent = region.halfExtent;
        if (ImGui::InputFloat3("Half Extent", glm::value_ptr(halfExtent)))
            region.halfExtent = glm::max(halfExtent, glm::vec3(0.0f));

        if (ImGui::Button("Bake NavMesh"))
            ImGui::OpenPopup("NavMeshAgentConfig");

        vke_common::AssetHandle agentConfigToBake = 0;
        if (ImGui::BeginPopup("NavMeshAgentConfig"))
        {
            ImGui::TextUnformatted("Select Agent Config");
            ImGui::Separator();
            bool hasConfigs = false;
            ShowAssetIterationResult(vke_common::AssetManager::IterateNavAgentConfigAsset(
                [&](const vke_common::NavAgentConfigAsset &asset)
                {
                    hasConfigs = true;
                    const std::string label = std::to_string(asset.id) + "  " + asset.name;
                    if (ImGui::Selectable(label.c_str()))
                        agentConfigToBake = asset.id;
                }));
            if (!hasConfigs)
                ImGui::TextDisabled("Create a Nav Agent Config in the Asset menu first.");
            ImGui::EndPopup();
        }

        if (agentConfigToBake != 0)
        {
            auto baked = vke_navmesh::BakeNavMeshRegion(selectedEntity, agentConfigToBake);
            if (!baked)
            {
                VKE_LOG_ERROR("NavMesh bake failed: {}", baked.error())
            }
            else
            {
                const std::string &entityName =
                    sceneManager->registry.get<vke_common::GameObject>(selectedEntity).name;
                auto created = CreateNavMeshTilesAsset(entityName, *baked);
                if (!created)
                {
                    VKE_LOG_ERROR("NavMesh bake failed: {}", created.error())
                }
                else
                {
                    VKE_LOG_INFO("Baked navmesh asset {} with {} tiles", *created, baked->tiles.size());
                    assetDirectoryTree = {};
                    selectAsset(vke_common::ASSET_NAV_MESH_TILES, *created);
                }
            }
        }

        ImGui::TreePop();
    }

    void Editor::drawNavMeshTileComponent()
    {
        using namespace vke_component;
        using namespace vke_common;
        auto &registry = sceneManager->registry;
        if (auto *tile = registry.try_get<NavMeshTile>(selectedEntity))
        {
            NavMeshTileData data;
            tile->FillData(data);
            ImGui::Text("NavMeshTile resource: %llu", static_cast<unsigned long long>(data.tiles.Handle()));
        }
        else if (ImGui::BeginCombo("Add NavMeshTile", "Select tiles resource"))
        {
            AssetHandle selected = 0;
            ShowAssetIterationResult(AssetManager::IterateNavMeshTilesAsset([&](const NavMeshTilesAsset &asset)
                                                                            {
                const std::string label = std::to_string(asset.id) + " " + asset.name + " (mesh " + std::to_string(asset.navMeshId) + ")";
                if (ImGui::Selectable(label.c_str())) selected = asset.id; }));
            ImGui::EndCombo();
            if (selected)
            {
                NavMeshTileData data;
                data.tiles.SetHandle(selected);
                if (auto added = sceneManager->AddComponent(selectedEntity, data); !added)
                    VKE_LOG_ERROR("Cannot add NavMeshTile: {}", added.error());
            }
        }
    }

    void Editor::drawNavMeshAgentComponent()
    {
        using namespace vke_component;
        using namespace vke_common;
        auto &registry = sceneManager->registry;
        if (auto *agent = registry.try_get<NavMeshAgent>(selectedEntity))
        {
            NavMeshAgentData data;
            agent->FillData(data);
            ImGui::Text("NavMeshAgent: mesh %u, config %llu", data.navMeshId, static_cast<unsigned long long>(data.agentConfig.Handle()));
        }
        else
        {
            static uint32_t meshId = 1;
            ImGui::InputScalar("Agent NavMesh ID", ImGuiDataType_U32, &meshId);
            if (ImGui::BeginCombo("Add NavMeshAgent", "Select agent config"))
            {
                AssetHandle selected = 0;
                ShowAssetIterationResult(AssetManager::IterateNavAgentConfigAsset([&](const NavAgentConfigAsset &asset)
                                                                                  {
                    const std::string label = std::to_string(asset.id) + " " + asset.name;
                    if (ImGui::Selectable(label.c_str())) selected = asset.id; }));
                ImGui::EndCombo();
                if (selected)
                {
                    NavMeshAgentData data;
                    data.navMeshId = meshId;
                    data.agentConfig.SetHandle(selected);
                    if (auto added = sceneManager->AddComponent(selectedEntity, data); !added)
                        VKE_LOG_ERROR("Cannot add NavMeshAgent: {}", added.error());
                }
            }
        }
    }

    void Editor::drawNavMeshObstacleComponent()
    {
        using namespace vke_component;
        auto *obstacle = sceneManager->registry.try_get<NavMeshObstacle>(selectedEntity);
        if (!obstacle || !ImGui::CollapsingHeader("NavMeshObstacle"))
            return;
        NavMeshObstacleData data;
        obstacle->FillData(data);
        bool changed = ImGui::Checkbox("Obstacle enabled", &data.enabled);
        changed |= ImGui::InputScalar("Obstacle NavMesh ID", ImGuiDataType_U32, &data.navMeshId);
        int shape = static_cast<int>(data.shape);
        changed |= ImGui::Combo("Obstacle shape", &shape, "Box\0Cylinder\0");
        data.shape = static_cast<vke_navmesh::ObstacleShape>(shape);
        if (data.shape == vke_navmesh::ObstacleShape::Box)
            changed |= ImGui::Checkbox("Use oriented box (OBB)", &data.useOrientedBox);
        changed |= ImGui::DragFloat3("Obstacle center", &data.center.x, 0.1f);
        changed |= ImGui::DragFloat3("Obstacle half extents", &data.halfExtents.x, 0.1f, 0.01f, 1000.0f);
        if (data.shape == vke_navmesh::ObstacleShape::Cylinder)
            data.halfExtents.z = data.halfExtents.x;
        if (changed && NavMeshObstacleData::ValidateJSON(data.ToJSON()))
        {
            sceneManager->RemoveComponent(selectedEntity, vke_common::ComponentType::NavMeshObstacle);
            if (auto added = sceneManager->AddComponent(selectedEntity, data); !added)
                VKE_LOG_ERROR("Cannot update NavMeshObstacle: {}", added.error());
        }
    }

    void Editor::createNavAgentConfig()
    {
        std::unordered_set<std::string> names;
        if (auto listed = vke_common::AssetManager::IterateNavAgentConfigAsset(
                [&names](const vke_common::NavAgentConfigAsset &asset)
                { names.insert(asset.name); });
            !listed)
        {
            VKE_LOG_ERROR("Cannot list nav agent configs: {}", listed.error());
            return;
        }

        std::string name = "Nav Agent Config";
        for (int suffix = 2; names.contains(name); ++suffix)
            name = "Nav Agent Config " + std::to_string(suffix);

        vke_common::AssetDBBase *database = vke_common::AssetManager::GetAssetDB();
        vke_common::NavAgentConfigAsset asset;
        asset.name = name;
        const vke_common::AssetHandle id = database->CreateNavAgentConfigAsset(std::move(asset));
        if (auto synced = database->SyncAll(); !synced)
        {
            database->RemoveNavAgentConfigAsset(id);
            VKE_LOG_ERROR("Cannot create nav agent config: {}", synced.error());
            return;
        }
        assetDirectoryTree = {};
        selectAsset(vke_common::ASSET_NAV_AGENT, id);
    }
}
