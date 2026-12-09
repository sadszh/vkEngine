#include <scene.hpp>
#include <algorithm>

namespace vke_common
{
    Result<SceneData> AssetManager::LoadSceneFile(const std::filesystem::path &path)
    {
        auto json = LoadJSON(path);
        if (!json)
            return std::unexpected(json.error());
        auto result = SceneData::FromJSON(*json);
        if (!result)
            return std::unexpected(PathToUTF8(path) + ": " + result.error());
        return result;
    }

    Result<std::shared_ptr<const SceneData>> AssetManager::LoadSceneData(AssetHandle handle)
    {
        if (!instance)
            return std::unexpected("AssetManager is not initialized");
        std::vector<AssetHandle> stack;
        return instance->loadSceneData(handle, stack);
    }

    Result<std::shared_ptr<const SceneData>> AssetManager::loadSceneData(
        AssetHandle handle, std::vector<AssetHandle> &stack)
    {
        const std::string context = "prefab " + std::to_string(handle) + ": ";
        if (std::find(stack.begin(), stack.end(), handle) != stack.end())
            return std::unexpected(context + "cyclic prefab reference");
        if (stack.size() >= 128)
            return std::unexpected(context + "prefab nesting limit exceeded");
        auto loaded = getSceneAsset(handle);
        if (!loaded)
            return std::unexpected(context + loaded.error());
        auto *asset = *loaded;
        if (!asset || handle == 0)
            return std::unexpected(context + "asset not found");
        if (asset->val)
            return asset->val;
        auto parsed = LoadSceneFile(resolveAssetPath(handle, asset->path));
        if (!parsed)
            return std::unexpected(context + parsed.error());
        if (auto valid = parsed->ValidatePrefab(); !valid)
            return std::unexpected(context + valid.error());
        std::unordered_set<AssetHandle> dependencies;
        for (auto entity : parsed->registry.view<PrefabReference>())
            dependencies.insert(parsed->registry.get<PrefabReference>(entity).scene.Handle());
        stack.push_back(handle);
        auto expanded = expandSceneData(*parsed, stack);
        stack.pop_back();
        if (!expanded)
            return std::unexpected(context + expanded.error());
        // Publish only complete snapshots and their dependency edges.
        for (auto dependency : sceneDependencies[handle])
            sceneDependents[dependency].erase(handle);
        sceneDependencies[handle] = std::move(dependencies);
        for (auto dependency : sceneDependencies[handle])
            sceneDependents[dependency].insert(handle);
        asset->val = std::make_shared<SceneData>(std::move(*parsed));
        return asset->val;
    }

    Result<void> AssetManager::InvalidateSceneData(AssetHandle handle)
    {
        if (!instance)
            return std::unexpected("AssetManager is not initialized");
        std::unordered_set<AssetHandle> affected;
        std::vector<AssetHandle> pending{handle};
        while (!pending.empty())
        {
            auto current = pending.back();
            pending.pop_back();
            if (!affected.insert(current).second)
                continue;
            if (auto it = instance->sceneDependents.find(current); it != instance->sceneDependents.end())
                pending.insert(pending.end(), it->second.begin(), it->second.end());
        }
        std::vector<SceneAsset *> assets;
        assets.reserve(affected.size());
        for (auto current : affected)
        {
            auto asset = getSceneAsset(current);
            if (!asset)
                return std::unexpected(asset.error());
            if (*asset)
                assets.push_back(*asset);
        }
        for (auto *asset : assets)
            asset->val.reset();
        for (auto current : affected)
        {
            if (auto it = instance->sceneDependencies.find(current); it != instance->sceneDependencies.end())
            {
                for (auto dependency : it->second)
                    instance->sceneDependents[dependency].erase(current);
                instance->sceneDependencies.erase(it);
            }
        }
        for (auto current : affected)
            instance->sceneDependents.erase(current);
        return {};
    }

    Result<std::shared_ptr<const SceneData>> AssetManager::ReloadSceneData(AssetHandle handle)
    {
        if (auto result = InvalidateSceneData(handle); !result)
            return std::unexpected(result.error());
        return LoadSceneData(handle);
    }

    Result<void> AssetManager::expandSceneData(SceneData &data, std::vector<AssetHandle> &stack)
    {
        if (data.stage == SceneDataStage::Expanded || data.stage == SceneDataStage::Ready)
            return {};
        // Parsed data has already passed ingestion checks.
        // Build separately so errors leave the caller's data and stage unchanged.
        SceneData result = data.Clone();
        std::vector<std::pair<vke_ds::id32_t, entt::entity>> references;
        for (const auto &[id, entity] : result.idToEntity)
            if (result.registry.all_of<PrefabReference>(entity))
                references.emplace_back(id, entity);
        std::sort(references.begin(), references.end());
        for (const auto &[id, targetRoot] : references)
        {
            auto reference = result.registry.get<PrefabReference>(targetRoot);
            auto loaded = loadSceneData(reference.scene.Handle(), stack);
            if (!loaded)
                return std::unexpected("entity " + std::to_string(id) + ": " + loaded.error());
            reference.scene.Resolve(*loaded);
            const SceneData &source = *reference.scene.Get();
            std::unordered_map<entt::entity, entt::entity> mapping{{source.prefabRoot, targetRoot}};
            std::vector<vke_ds::id32_t> ids;
            for (const auto &[sourceID, entity] : source.idToEntity)
                ids.push_back(sourceID);
            std::sort(ids.begin(), ids.end());
            for (auto sourceID : ids)
            {
                const auto entity = source.idToEntity.at(sourceID);
                if (entity == source.prefabRoot)
                    continue;
                if (result.maxID == UINT32_MAX)
                    return std::unexpected("expanded entity ID space exhausted");
                auto destination = result.registry.create();
                mapping[entity] = destination;
                result.idToEntity[result.maxID++] = destination;
                const auto &object = source.registry.get<GameObject>(entity);
                auto name = object.name;
                result.registry.emplace<GameObject>(destination, name, object.isStatic);
                source.CopyComponents(entity, result, destination);
            }
            for (const auto &[entity, destination] : mapping)
                if (entity != source.prefabRoot)
                    result.parents[destination] = mapping.at(source.parents.at(entity));

            const auto &defaults = source.registry.get<GameObject>(source.prefabRoot);
            auto &object = result.registry.get<GameObject>(targetRoot);
            if (!reference.overrideName)
                object.name = defaults.name;
            if (!reference.overrideStatic)
                object.isStatic = defaults.isStatic;
            if (!reference.overrideTransform)
                result.registry.replace<TransformData>(targetRoot, source.registry.get<TransformData>(source.prefabRoot));

            // The cloned root already holds the instance overrides, including remapped references.
            ForEachNonJointComponent([&]<typename Component>()
                                     {
                using Data = typename SceneComponentTraits<Component>::Data;
                if (const auto *inherited = source.registry.try_get<Data>(source.prefabRoot);
                    inherited && !result.registry.all_of<Data>(targetRoot))
                    result.registry.emplace<Data>(targetRoot, *inherited); });
            ForEachJointType([&]<typename Joint>()
                             {
                using Data = typename Joint::Data;
                for (const auto entity : source.registry.view<const Data>())
                {
                    const auto destination = mapping.at(entity);
                    if (entity == source.prefabRoot)
                    {
                        if (result.registry.all_of<Data>(targetRoot))
                            continue;
                        result.registry.emplace<Data>(targetRoot, source.registry.get<Data>(entity));
                    }
                    result.registry.get<Data>(destination).VisitReferences([&](entt::entity &ref)
                    {
                        if (ref != entt::null)
                            ref = mapping.at(ref);
                    });
                } });
            if (const auto *inherited = source.registry.try_get<SceneData::ScriptDataList>(source.prefabRoot))
            {
                auto scripts = *inherited;
                if (const auto *overrides = result.registry.try_get<SceneData::ScriptDataList>(targetRoot))
                    for (const auto &script : *overrides)
                    {
                        auto found = std::find_if(scripts.begin(), scripts.end(),
                                                  [&](const auto &s)
                                                  { return s.className == script.className; });
                        if (found == scripts.end())
                            scripts.push_back(script);
                        else
                            *found = script;
                    }
                result.registry.emplace_or_replace<SceneData::ScriptDataList>(targetRoot, std::move(scripts));
            }
            result.registry.remove<PrefabReference>(targetRoot);
        }
        // Remapping a validated prefab onto one existing node preserves the
        // hierarchy; only the expansion postcondition needs checking here.
        if (auto valid = result.ValidateExpanded(); !valid)
            return valid;
        result.stage = SceneDataStage::Expanded;
        data = std::move(result);
        return {};
    }

    Result<void> AssetManager::resolveSceneAssets(SceneData &data)
    {
        if (data.stage != SceneDataStage::Expanded)
            return std::unexpected("expand SceneData before resolving assets");
        auto visitComponents = [&](auto operation) -> Result<void>
        {
            for (const auto &[id, entity] : data.idToEntity)
            {
                auto visitComponent = [&]<typename T>() -> Result<void>
                {
                    if (auto *component = data.registry.try_get<T>(entity))
                        return operation(*component);
                    return {};
                };
                Result<void> result;
                ForEachNonJointComponent([&]<typename Component>()
                                         {
                    using Data = typename SceneComponentTraits<Component>::Data;
                    if constexpr (requires(Data &data) { data.ValidateAssets(); })
                        if (result)
                            result = visitComponent.template operator()<Data>(); });
                if (!result)
                    return std::unexpected("entity " + std::to_string(id) + ": " + result.error());
            }
            return {};
        };
        // Validate every component dependency before any GPU/audio asset loading.
        if (auto result = visitComponents([](const auto &component)
                                          { return component.ValidateAssets(); });
            !result)
            return result;
        LoadBatch batch;
        visitComponents([&batch](const auto &component) -> Result<void>
                        {
            component.ConstructAssetLoadBatch(batch);
            return {}; });
        if (auto result = AsyncBatchLoad(batch); !result)
            return result;
        const auto loaded = WaitAsyncBatchLoad(batch);
        auto checkResults = [](const auto &results) -> Result<void>
        {
            for (const auto &[handle, result] : results)
                if (!result)
                    return std::unexpected("asset " + std::to_string(handle) + ": " + result.error());
            return {};
        };
        Result<void> result;
        if (!(result = checkResults(loaded.textures)) || !(result = checkResults(loaded.meshes)) ||
            !(result = checkResults(loaded.vertFragShaders)) || !(result = checkResults(loaded.computeShaders)) ||
            !(result = checkResults(loaded.materials)) || !(result = checkResults(loaded.skeletons)) ||
            !(result = checkResults(loaded.animations)) || !(result = checkResults(loaded.fonts)) ||
            !(result = checkResults(loaded.navMeshes)) ||
            !(result = checkResults(loaded.physicsShapes)) ||
            !(result = checkResults(loaded.navAgentConfigs)) ||
            !(result = checkResults(loaded.audioClips)))
            return result;
        if (auto result = visitComponents([&loaded](auto &component)
                                          { return component.ResolveAssets(loaded); });
            !result)
            return result;
        return {};
    }

    Result<void> AssetManager::PrepareSceneData(SceneData &data)
    {
        if (!instance)
            return std::unexpected("AssetManager is not initialized");
        if (data.stage == SceneDataStage::Ready)
            return {};
        std::vector<AssetHandle> stack;
        if (auto result = instance->expandSceneData(data, stack); !result)
            return result;
        if (auto result = instance->resolveSceneAssets(data); !result)
            return result;
        for (auto entity : data.registry.view<vke_component::SocketAttachmentData>())
        {
            const auto &attachment = data.registry.get<vke_component::SocketAttachmentData>(entity);
            const auto parent = data.parents.find(entity);
            if (auto result = attachment.Validate(data.registry, parent == data.parents.end() ? entt::entity{entt::null} : parent->second); !result)
                return result;
        }
        data.stage = SceneDataStage::Ready;
        return {};
    }
}
