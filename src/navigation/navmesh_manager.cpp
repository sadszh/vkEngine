#include <navigation/navmesh_manager.hpp>
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <cmath>
#include <DetourAlloc.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cstring>
#include <array>
#include <logger.hpp>

namespace vke_navmesh
{
    using vke_common::Result;

    NavMeshManager *NavMeshManager::instance = nullptr;

    namespace
    {
        constexpr int MaxPath = 4096;
        bool finite(const glm::vec3 &v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
        glm::vec3 obstacleQueryExtents(const NavObstacle &obstacle)
        {
            if (obstacle.shape != ObstacleShape::OrientedBox)
                return obstacle.halfExtents;
            const float radius = 1.41f * std::max(obstacle.halfExtents.x, obstacle.halfExtents.z);
            return {radius, obstacle.halfExtents.y, radius};
        }
        Result<dtPolyRef> nearest(dtNavMeshQuery &query, const glm::vec3 &p, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter)
        {
            dtPolyRef ref = 0;
            if (dtStatusFailed(query.findNearestPoly(glm::value_ptr(p), glm::value_ptr(extent), &filter, &ref, glm::value_ptr(projected))) || !ref)
                return std::unexpected("no navigable polygon within query extent");
            return ref;
        }
    }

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
                    if (!entry.tileCache->Init(settings, header->walkableHeight, header->walkableRadius,
                                               header->walkableClimb, 4096))
                    {
                        rollback();
                        return fail("cannot initialize navigation tile cache");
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
            entry.detachObstacles();
            rollback();
            if (auto restored = entry.attachObstacles(); !restored)
                VKE_LOG_ERROR("Cannot restore navigation obstacles: {}", restored.error());
            return fail(refreshed.error().c_str());
        }
        entry.resources.emplace(resource, std::move(registration));
        return {};
    }

    void NavMeshState::removeTiles(const Registration &registration)
    {
        for (const auto &tile : registration.tiles)
        {
            if (auto found = linksByTile.find({tile.x, tile.y, tile.layer}); found != linksByTile.end())
            {
                for (const auto &link : found->second)
                    links.erase(link.id);
                linksByTile.erase(found);
            }
            if (auto ref = mesh->getTileRefAt(tile.x, tile.y, tile.layer))
                mesh->removeTile(ref, nullptr, nullptr);
            if (tile.cacheRef)
            {
                tileCache->cache->removeTile(tile.cacheRef, nullptr, nullptr);
                tileCache->process.surfaceInfosByTile.erase({tile.x, tile.y, tile.layer});
            }
        }
    }

    void NavMeshManager::Unregister(uint32_t id, vke_common::AssetHandle resource)
    {
        auto it = meshes.find(id);
        if (it == meshes.end())
            return;
        auto found = it->second.resources.find(resource);
        if (found == it->second.resources.end() || --found->second.users != 0)
            return;
        if (auto detached = it->second.detachObstacles(); !detached)
            VKE_LOG_ERROR("Cannot detach navigation obstacles: {}", detached.error());
        it->second.removeTiles(found->second);
        it->second.resources.erase(found);
        if (it->second.resources.empty())
        {
            if (it->second.obstacles.empty())
                meshes.erase(it);
            else
            {
                it->second.tileCache.reset();
                it->second.query.reset();
                it->second.mesh.reset();
            }
        }
        else if (auto attached = it->second.attachObstacles(); !attached)
            VKE_LOG_ERROR("Cannot attach navigation obstacles: {}", attached.error());
    }

    Result<void> NavMeshState::flushObstacles()
    {
        bool done = false;
        bool failed = false;
        do
        {
            failed |= dtStatusFailed(tileCache->cache->update(0, mesh.get(), &done));
        } while (!done);
        if (failed)
            return std::unexpected("cannot rebuild obstacle tiles");
        return {};
    }

    Result<void> NavMeshState::attachObstacle(Obstacle &obstacle)
    {
        if (!tileCache)
            return {};
        auto &cache = *tileCache->cache;
        const auto *params = cache.getParams();
        auto data = obstacle.data;
        data.halfExtents.x += params->walkableRadius;
        data.halfExtents.z += params->walkableRadius;
        data.center.y -= params->walkableHeight * 0.5f;
        data.halfExtents.y += params->walkableHeight * 0.5f;
        const auto queryExtents = obstacleQueryExtents(data);
        const glm::vec3 lo = data.center - queryExtents;
        const glm::vec3 hi = data.center + queryExtents;
        if (!finite(lo) || !finite(hi) ||
            (data.shape == ObstacleShape::Cylinder && !std::isfinite(data.halfExtents.y * 2)))
            return std::unexpected("agent-expanded obstacle bounds exceed the supported range");
        const double width = settings.cellSize * settings.tileSize;
        for (int axis : {0, 2})
        {
            const double a = std::floor(double(lo[axis]) / width);
            const double b = std::floor(double(hi[axis]) / width);
            if (a < INT_MIN || b >= INT_MAX || b - a >= DT_MAX_TOUCHED_TILES)
                return std::unexpected("obstacle exceeds tile cache coordinate or span limit");
        }
        dtCompressedTileRef touched[DT_MAX_TOUCHED_TILES + 1];
        int count = 0;
        cache.queryTiles(glm::value_ptr(lo), glm::value_ptr(hi), touched, &count, DT_MAX_TOUCHED_TILES + 1);
        if (count > DT_MAX_TOUCHED_TILES)
            return std::unexpected("obstacle overlaps more than eight tile cache layers");
        if (!count)
            return {};
        dtStatus status;
        if (data.shape == ObstacleShape::Box)
            status = cache.addBoxObstacle(glm::value_ptr(lo), glm::value_ptr(hi), &obstacle.ref);
        else if (data.shape == ObstacleShape::OrientedBox)
            status = cache.addBoxObstacle(glm::value_ptr(data.center), glm::value_ptr(data.halfExtents), data.yRadians, &obstacle.ref);
        else
        {
            glm::vec3 base(data.center.x, lo.y, data.center.z);
            status = cache.addObstacle(glm::value_ptr(base), data.halfExtents.x, data.halfExtents.y * 2, &obstacle.ref);
        }
        if (dtStatusFailed(status))
            return std::unexpected("cannot allocate tile cache obstacle");
        return flushObstacles();
    }

    Result<void> NavMeshState::detachObstacles()
    {
        Result<void> result;
        for (auto &[handle, obstacle] : obstacles)
        {
            if (!obstacle.ref)
                continue;
            if (dtStatusFailed(tileCache->cache->removeObstacle(obstacle.ref)))
                return std::unexpected("cannot remove tile cache obstacle");
            obstacle.ref = 0;
            if (auto flushed = flushObstacles(); !flushed)
                result = std::unexpected(flushed.error());
        }
        return result;
    }

    Result<void> NavMeshState::attachObstacles()
    {
        for (auto &[handle, obstacle] : obstacles)
            if (auto result = attachObstacle(obstacle); !result)
                return result;
        return {};
    }

    Result<ObstacleHandle> NavMeshManager::AddObstacle(uint32_t id, const NavObstacle &obstacle)
    {
        const auto &e = obstacle.halfExtents;
        const auto queryExtents = obstacleQueryExtents(obstacle);
        if ((obstacle.shape != ObstacleShape::Box && obstacle.shape != ObstacleShape::Cylinder && obstacle.shape != ObstacleShape::OrientedBox) ||
            !finite(obstacle.center) || !finite(e) || e.x <= 0 || e.y <= 0 || e.z <= 0 ||
            !std::isfinite(obstacle.yRadians) || !finite(obstacle.center - queryExtents) || !finite(obstacle.center + queryExtents) ||
            (obstacle.shape == ObstacleShape::Cylinder && (e.x != e.z || !std::isfinite(e.y * 2))))
            return std::unexpected("obstacle requires finite bounds and positive dimensions; cylinder X/Z radii must match");
        auto &entry = meshes[id];
        if (entry.obstacles.size() >= 128 || nextObstacle == 0)
            return std::unexpected("navigation obstacle capacity exhausted");
        const auto handle = nextObstacle++;
        auto &record = entry.obstacles.emplace(handle, NavMeshState::Obstacle{obstacle}).first->second;
        if (auto attached = entry.attachObstacle(record); !attached)
        {
            RemoveObstacle(id, handle);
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
        Result<void> result;
        if (found->second.ref)
        {
            if (dtStatusFailed(entry.tileCache->cache->removeObstacle(found->second.ref)))
                return std::unexpected("cannot remove tile cache obstacle");
            result = entry.flushObstacles();
        }
        entry.obstacles.erase(found);
        if (entry.obstacles.empty() && entry.resources.empty())
            meshes.erase(mesh);
        return result;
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

    bool NavMeshManager::MatchesAgent(uint32_t id, vke_common::AssetHandle agent) const
    {
        auto it = meshes.find(id);
        return it != meshes.end() && it->second.mesh && it->second.agent == agent;
    }

    Result<dtNavMeshQuery *> NavMeshManager::getQuery(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent)
    {
        if (!finite(position) || !finite(extent) || extent.x <= 0 || extent.y <= 0 || extent.z <= 0)
            return std::unexpected("query requires finite coordinates and positive extents");
        auto it = meshes.find(id);
        if (it == meshes.end() || !it->second.query)
            return std::unexpected("navigation mesh is unavailable");
        return it->second.query.get();
    }

    Result<glm::vec3> NavMeshManager::SamplePosition(uint32_t id, const glm::vec3 &position, const glm::vec3 &extent, const dtQueryFilter &filter)
    {
        auto query = getQuery(id, position, extent);
        if (!query)
            return std::unexpected(query.error());
        glm::vec3 result;
        auto ref = nearest(**query, position, extent, result, filter);
        if (!ref)
            return std::unexpected(ref.error());
        return result;
    }

    Result<NavPath> NavMeshManager::FindPath(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter)
    {
        auto query = getQuery(id, start, extent);
        if (!query)
            return std::unexpected(query.error());
        if (!finite(end))
            return std::unexpected("non-finite destination");
        glm::vec3 from, to;
        auto a = nearest(**query, start, extent, from, filter), b = nearest(**query, end, extent, to, filter);
        if (!a)
            return std::unexpected(a.error());
        if (!b)
            return std::unexpected(b.error());
        std::array<dtPolyRef, MaxPath> corridor;
        int count = 0;
        auto status = (*query)->findPath(*a, *b, glm::value_ptr(from), glm::value_ptr(to), &filter, corridor.data(), &count, MaxPath);
        if (dtStatusFailed(status) || !count)
            return std::unexpected("path search failed");
        const auto *mesh = (*query)->getAttachedNavMesh();
        auto isLink = [&](dtPolyRef ref)
        {
            const dtMeshTile *tile;
            const dtPoly *poly;
            mesh->getTileAndPolyByRefUnsafe(ref, &tile, &poly);
            return poly->getType() == DT_POLYTYPE_OFFMESH_CONNECTION;
        };
        if (isLink(corridor[count - 1]))
            --count;
        bool partial = corridor[count - 1] != *b || dtStatusDetail(status, DT_PARTIAL_RESULT | DT_BUFFER_TOO_SMALL | DT_OUT_OF_NODES);
        if (partial && dtStatusFailed((*query)->closestPointOnPoly(corridor[count - 1], glm::value_ptr(to), glm::value_ptr(to), nullptr)))
            return std::unexpected("cannot project partial path endpoint");
        NavPath result;
        result.status = partial ? PathStatus::Partial : PathStatus::Complete;
        std::array<float, MaxPath * 3> points;
        auto appendGround = [&](const glm::vec3 &startPoint, const glm::vec3 &endPoint, int first, int length) -> Result<bool>
        {
            const int capacity = MaxPath - static_cast<int>(result.points.size());
            if (capacity < 2)
            {
                result.status = PathStatus::Partial;
                return false;
            }
            int pointCount = 0;
            const auto straight = (*query)->findStraightPath(glm::value_ptr(startPoint), glm::value_ptr(endPoint),
                                                             corridor.data() + first, length, points.data(), nullptr, nullptr, &pointCount, capacity);
            if (dtStatusFailed(straight))
                return std::unexpected("cannot extract path points");
            for (int i = 0; i < pointCount; ++i)
            {
                glm::vec3 point(points[i * 3], points[i * 3 + 1], points[i * 3 + 2]);
                if (result.points.empty() || result.points.back() != point)
                    result.points.push_back(point);
            }
            if (dtStatusDetail(straight, DT_BUFFER_TOO_SMALL))
            {
                result.status = PathStatus::Partial;
                return false;
            }
            return true;
        };
        int first = 0;
        glm::vec3 segmentStart = from;
        for (int i = 1; i < count; ++i)
        {
            if (!isLink(corridor[i]))
                continue;
            glm::vec3 entry, exit;
            if (dtStatusFailed(mesh->getOffMeshConnectionPolyEndPoints(corridor[i - 1], corridor[i],
                                                                       glm::value_ptr(entry), glm::value_ptr(exit))))
                return std::unexpected("cannot resolve off-mesh endpoints");
            auto appended = appendGround(segmentStart, entry, first, i - first);
            if (!appended)
                return std::unexpected(appended.error());
            if (!*appended)
                return result;
            const uint32_t entryIndex = static_cast<uint32_t>(result.points.size() - 1);
            result.points.push_back(exit);
            result.traversals.push_back({mesh->getOffMeshConnectionByRef(corridor[i])->userId, entryIndex, entryIndex + 1});
            first = i + 1;
            segmentStart = exit;
        }
        auto appended = appendGround(segmentStart, to, first, count - first);
        if (!appended)
            return std::unexpected(appended.error());
        return result;
    }

    Result<NavRaycast> NavMeshManager::Raycast(uint32_t id, const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter)
    {
        auto query = getQuery(id, start, extent);
        if (!query)
            return std::unexpected(query.error());
        if (!finite(end))
            return std::unexpected("non-finite destination");
        glm::vec3 from;
        auto ref = nearest(**query, start, extent, from, filter);
        if (!ref)
            return std::unexpected(ref.error());
        float fraction;
        NavRaycast result;
        std::array<dtPolyRef, MaxPath> visited;
        auto status = (*query)->raycast(*ref, glm::value_ptr(from), glm::value_ptr(end), &filter, &fraction, glm::value_ptr(result.normal), visited.data(), nullptr, MaxPath);
        if (dtStatusFailed(status) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL | DT_PARTIAL_RESULT))
            return std::unexpected("navigation raycast failed");
        result.blocked = fraction < 1.0f;
        result.position = from + (end - from) * std::min(fraction, 1.0f);
        return result;
    }
}
