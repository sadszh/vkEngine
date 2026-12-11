#include <navigation/navmesh_manager.hpp>
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <DetourCommon.h>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <DetourAlloc.h>
#include <cstring>
#include <logger.hpp>

namespace vke_navmesh
{
    using vke_common::Result;

    NavMeshManager *NavMeshManager::instance = nullptr;

    Result<void> NavMeshManager::Register(const NavMeshTilesData &data)
    {
        const auto id = data.navMeshId;
        const auto resource = data.handle;
        const auto agent = data.agentConfig;
        const auto &settings = data.settings;
        auto [it, created] = meshes.try_emplace(id);
        auto &entry = it->second;
        auto fail = [&](const char *message) -> Result<void>
        {
            if (created)
                meshes.erase(it);
            else if (entry.resources.empty())
            {
                entry.tileCache.reset();
                entry.query.reset();
                entry.mesh.reset();
            }
            return std::unexpected(message);
        };
        if (auto found = entry.resources.find(resource); found != entry.resources.end())
        {
            ++found->second.users;
            return {};
        }
        if (!entry.mesh)
        {
            entry.generation = nextGeneration++;
            entry.agent = agent;
            entry.settings = settings;
            entry.mesh.reset(dtAllocNavMesh());
            entry.query.reset(dtAllocNavMeshQuery());
            dtNavMeshParams params{};
            params.tileWidth = params.tileHeight = settings.cellSize * settings.tileSize;
            // 32-bit Detour refs leave ten salt bits with these capacities.
            params.maxTiles = 4096;
            params.maxPolys = 1024;
            if (!entry.mesh || !entry.query || dtStatusFailed(entry.mesh->init(&params)) ||
                dtStatusFailed(entry.query->init(entry.mesh.get(), 16384)))
                return fail("cannot initialize navigation mesh");
        }
        else
        {
            auto expected = entry.settings;
            expected.boundsMin.x = settings.boundsMin.x;
            expected.boundsMin.z = settings.boundsMin.z;
            expected.boundsMax.x = settings.boundsMax.x;
            expected.boundsMax.z = settings.boundsMax.z;
            if (entry.agent != agent || expected != settings)
                return fail("navmesh resources require matching agent, build settings and vertical bounds");
        }
        for (const auto &tile : data.tiles)
            for (const auto &link : tile.links)
                if (entry.links.contains(link.id))
                    return fail("off-mesh link ID is already registered");
        NavMeshState::Registration registration;
        const bool hadCache = bool(entry.tileCache);
        auto rollback = [&]()
        {
            entry.removeTiles(registration);
            if (!hadCache)
                entry.tileCache.reset();
        };
        for (const auto &tile : data.tiles)
        {
            if (entry.mesh->getTileAt(tile.x, tile.y, tile.layer) ||
                (entry.tileCache && entry.tileCache->cache->getTileAt(tile.x, tile.y, tile.layer)))
            {
                rollback();
                return fail("navmesh tile coordinate is already registered");
            }
            const auto *header = reinterpret_cast<const dtMeshHeader *>(tile.data.data());
            if (header->polyCount > 1024)
            {
                rollback();
                return fail("Detour tile exceeds 1024 polygons");
            }
            auto *bytes = static_cast<unsigned char *>(dtAlloc(tile.data.size(), DT_ALLOC_PERM));
            if (!bytes)
            {
                rollback();
                return fail("cannot allocate navigation tile");
            }
            std::memcpy(bytes, tile.data.data(), tile.data.size());
            if (dtStatusFailed(entry.mesh->addTile(bytes, static_cast<int>(tile.data.size()), DT_TILE_FREE_DATA, 0, nullptr)))
            {
                dtFree(bytes);
                rollback();
                return fail("cannot register navigation tile");
            }
            ++entry.revision;
            registration.tiles.push_back({tile.x, tile.y, tile.layer});
            if (!tile.links.empty())
            {
                const NavTileKey key{tile.x, tile.y, tile.layer};
                entry.linksByTile.emplace(key, tile.links);
                for (size_t i = 0; i < tile.links.size(); ++i)
                    entry.links.emplace(tile.links[i].id, NavMeshState::LinkLocation{key, i});
            }
            if (!tile.cacheData.empty())
            {
                const auto *layer = reinterpret_cast<const dtTileCacheLayerHeader *>(tile.cacheData.data());
                if (layer->width != settings.tileSize || layer->height != settings.tileSize)
                {
                    rollback();
                    return fail("tile cache dimensions differ from build settings");
                }
                if (!entry.tileCache)
                {
                    entry.tileCache = std::make_unique<NavMeshTileCache>();
                    entry.tileCache->process.linksByTile = &entry.linksByTile;
                    if (auto initialized = entry.tileCache->Init(settings, header->walkableHeight, header->walkableRadius,
                                                                 header->walkableClimb, 4096);
                        !initialized)
                    {
                        rollback();
                        return fail(initialized.error().c_str());
                    }
                }
                else
                {
                    const auto *params = entry.tileCache->cache->getParams();
                    if (params->walkableHeight != header->walkableHeight ||
                        params->walkableRadius != header->walkableRadius || params->walkableClimb != header->walkableClimb)
                    {
                        rollback();
                        return fail("tile cache resources require matching baked agent parameters");
                    }
                }
                auto *cacheBytes = static_cast<unsigned char *>(dtAlloc(tile.cacheData.size(), DT_ALLOC_PERM));
                if (!cacheBytes)
                {
                    rollback();
                    return fail("cannot allocate tile cache layer");
                }
                std::memcpy(cacheBytes, tile.cacheData.data(), tile.cacheData.size());
                if (dtStatusFailed(entry.tileCache->cache->addTile(cacheBytes, static_cast<int>(tile.cacheData.size()),
                                                                   DT_COMPRESSEDTILE_FREE_DATA, &registration.tiles.back().cacheRef)))
                {
                    dtFree(cacheBytes);
                    rollback();
                    return fail("cannot register tile cache layer");
                }
                entry.tileCache->process.surfaceInfosByTile[{tile.x, tile.y, tile.layer}] = tile.cacheSurfaceInfos;
            }
        }

        auto refreshed = entry.detachObstacles();
        if (refreshed)
            refreshed = entry.attachObstacles();
        if (!refreshed)
        {
            auto detached = entry.detachObstacles();
            VKE_FATAL_IF(!detached, "Cannot roll back navigation registration ({}): {}", refreshed.error(), detached.error())
            rollback();
            auto restored = entry.attachObstacles();
            VKE_FATAL_IF(!restored, "Cannot restore navigation obstacles ({}): {}", refreshed.error(), restored.error())
            return fail(refreshed.error().c_str());
        }
        entry.resources.emplace(resource, std::move(registration));
        return {};
    }

    void NavMeshManager::Unregister(uint32_t id, vke_common::AssetHandle resource)
    {
        auto it = meshes.find(id);
        if (it == meshes.end())
            return;
        auto found = it->second.resources.find(resource);
        if (found == it->second.resources.end() || --found->second.users != 0)
            return;
        auto detached = it->second.detachObstacles();
        VKE_FATAL_IF(!detached, "Cannot detach navigation obstacles during unregister: {}", detached.error())
        ++it->second.revision;
        it->second.removeTiles(found->second);
        it->second.resources.erase(found);
        if (it->second.resources.empty())
        {
            if (it->second.unused())
                meshes.erase(it);
            else
            {
                it->second.tileCache.reset();
                it->second.query.reset();
                it->second.mesh.reset();
            }
        }
        else
        {
            auto attached = it->second.attachObstacles();
            VKE_FATAL_IF(!attached, "Cannot attach navigation obstacles during unregister: {}", attached.error())
        }
    }

    void NavMeshManager::RegisterAgent(uint32_t id, entt::entity entity)
    {
        meshes[id].agentEntities.push(entity);
    }

    void NavMeshManager::UnregisterAgent(uint32_t id, entt::entity entity)
    {
        auto mesh = meshes.find(id);
        if (mesh == meshes.end() || !mesh->second.agentEntities.remove(entity))
            return;
        if (mesh->second.unused())
            meshes.erase(mesh);
    }

    void NavMeshManager::UpdateAgents(entt::registry &registry, float dt)
    {
        for (auto &[id, state] : meshes)
            state.updateAgents(registry, dt);
    }

    Result<ObstacleHandle> NavMeshManager::AddObstacle(uint32_t id, const NavObstacle &obstacle)
    {
        const auto &e = obstacle.halfExtents;
        const auto queryExtents = obstacle.QueryExtents();
        if ((obstacle.shape != ObstacleShape::Box && obstacle.shape != ObstacleShape::Cylinder && obstacle.shape != ObstacleShape::OrientedBox) ||
            !dtVisfinite(glm::value_ptr(obstacle.center)) || !dtVisfinite(glm::value_ptr(e)) || e.x <= 0 || e.y <= 0 || e.z <= 0 ||
            !std::isfinite(obstacle.yRadians) ||
            !dtVisfinite(glm::value_ptr(obstacle.center - queryExtents)) || !dtVisfinite(glm::value_ptr(obstacle.center + queryExtents)) ||
            (obstacle.shape == ObstacleShape::Cylinder && (e.x != e.z || !std::isfinite(e.y * 2))))
            return std::unexpected("obstacle requires finite bounds and positive dimensions; cylinder X/Z radii must match");
        auto &entry = meshes[id];
        if (entry.obstacles.size() >= 128 || nextObstacle == 0)
            return std::unexpected("navigation obstacle capacity exhausted");
        const auto handle = nextObstacle++;
        auto &record = entry.obstacles.emplace(handle, NavMeshState::Obstacle{obstacle}).first->second;
        if (auto attached = entry.attachObstacle(record); !attached)
        {
            auto removed = RemoveObstacle(id, handle);
            VKE_FATAL_IF(!removed, "Cannot roll back navigation obstacle ({}): {}", attached.error(), removed.error())
            return std::unexpected(attached.error());
        }
        return handle;
    }

    Result<void> NavMeshManager::RemoveObstacle(uint32_t id, ObstacleHandle handle)
    {
        auto mesh = meshes.find(id);
        if (mesh == meshes.end())
            return std::unexpected("unknown obstacle handle");
        auto &entry = mesh->second;
        auto found = entry.obstacles.find(handle);
        if (found == entry.obstacles.end())
            return std::unexpected("unknown obstacle handle");
        if (found->second.ref)
        {
            if (dtStatusFailed(entry.tileCache->cache->removeObstacle(found->second.ref)))
                return std::unexpected("cannot remove tile cache obstacle");
            // Detour has consumed the removal; failed rebuilding cannot preserve the old mesh.
            auto rebuilt = entry.flushObstacles();
            VKE_FATAL_IF(!rebuilt, "Cannot rebuild navigation after obstacle removal: {}", rebuilt.error())
        }
        entry.obstacles.erase(found);
        if (entry.unused())
            meshes.erase(mesh);
        return {};
    }

    Result<void> NavMeshManager::SetLinkEnabled(uint32_t id, uint32_t linkId, bool enabled)
    {
        auto found = meshes.find(id);
        if (found == meshes.end())
            return std::unexpected("navigation mesh is unavailable");
        auto &state = found->second;
        auto location = state.links.find(linkId);
        if (location == state.links.end())
            return std::unexpected("unknown off-mesh link ID");
        auto &link = state.linksByTile.at(location->second.tile)[location->second.index];
        if (link.enabled == enabled)
            return {};
        ++state.revision;
        link.enabled = enabled;
        const auto &key = location->second.tile;
        if (const auto *tile = state.mesh->getTileAt(key.X(), key.Y(), key.Layer()))
            for (int i = 0; i < tile->header->offMeshConCount; ++i)
                if (tile->offMeshCons[i].userId == linkId)
                {
                    state.mesh->setPolyFlags(state.mesh->getPolyRefBase(tile) | tile->offMeshCons[i].poly,
                                             enabled ? link.surface.flags : 0);
                    break;
                }
        return {};
    }

    const NavMeshState *NavMeshManager::GetAgentMesh(uint32_t id, vke_common::AssetHandle agent) const
    {
        auto it = meshes.find(id);
        return it != meshes.end() && it->second.mesh && it->second.agent == agent ? &it->second : nullptr;
    }

    Result<const NavMeshState *> NavMeshManager::getMeshForQuery(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent) const
    {
        if (!NavMeshState::ValidQueryBounds(position, extent))
            return std::unexpected("query requires finite coordinates and positive extents");
        auto it = meshes.find(id);
        if (it == meshes.end() || !it->second.query)
            return std::unexpected("navigation mesh is unavailable");
        return &it->second;
    }

    Result<bool> NavMeshManager::SamplePosition(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter)
    {
        auto state = getMeshForQuery(id, position, extent);
        if (!state)
            return std::unexpected(state.error());
        return (*state)->SamplePosition(position, extent, projected, filter);
    }

    Result<NavPath> NavMeshManager::FindPath(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter)
    {
        auto state = getMeshForQuery(id, start, extent);
        if (!state)
            return std::unexpected(state.error());
        if (!dtVisfinite(glm::value_ptr(end)))
            return std::unexpected("non-finite destination");
        return (*state)->FindPath(start, end, extent, filter);
    }

    Result<bool> NavMeshManager::Raycast(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, NavRaycast &hit, const dtQueryFilter &filter)
    {
        auto state = getMeshForQuery(id, start, extent);
        if (!state)
            return std::unexpected(state.error());
        if (!dtVisfinite(glm::value_ptr(end)))
            return std::unexpected("non-finite destination");
        return (*state)->Raycast(start, end, extent, hit, filter);
    }
}
