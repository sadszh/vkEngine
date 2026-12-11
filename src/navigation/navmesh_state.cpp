#include <navigation/navmesh_state.hpp>
#include <DetourCommon.h>
#include <component/navmesh_agent.hpp>
#include <DetourCrowd.h>
#include <entt/entity/registry.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>

namespace vke_navmesh
{
    using vke_common::Result;
    using vke_component::NavAgentMoveState;
    using vke_component::NavMeshAgent;

    size_t NavMeshState::hashCell(const Cell &cell)
    {
        const auto x = std::hash<int64_t>{}(cell.first);
        const auto z = std::hash<int64_t>{}(cell.second);
        return x ^ (z + 0x9e3779b97f4a7c15ULL + (x << 6) + (x >> 2));
    }

    void NavMeshState::updateAgents(entt::registry &registry, float dt)
    {
        auto &agents = registry.storage<NavMeshAgent>();
        followers.clear();
        for (auto entity : agentEntities)
        {
            auto &member = agents.get(entity);
            if (mesh && agent == member.agentConfig->handle)
            {
                member.velocity = (member.position - member.previous) / dt;
                member.prepare(*this, dt);
                if (member.state == NavAgentMoveState::Following)
                {
                    if (member.avoidanceEnabled && member.maxSpeed > 0 && !member.crossing)
                        followers.push_back(&member);
                    else
                        member.suggest(*query, nullptr, dt);
                }
            }
            else if (member.state != NavAgentMoveState::Idle && member.state != NavAgentMoveState::Arrived)
            {
                member.state = NavAgentMoveState::Unreachable;
                member.generation = 0;
            }
            member.previous = member.position;
        }
        if (followers.empty())
        {
            buckets.clear();
            return;
        }

        if (!avoidance)
        {
            avoidance.reset(dtAllocObstacleAvoidanceQuery());
            VKE_FATAL_IF(!avoidance || !avoidance->init(DT_CROWDAGENT_MAX_NEIGHBOURS, 8),
                         "Cannot initialize navigation obstacle avoidance")
        }

        const float range = followers.front()->agentConfig->radius * 8;
        const auto cellAt = [range](const glm::vec3 &p) -> Cell
        {
            constexpr double limit = 0x1p62;
            return {static_cast<int64_t>(std::clamp(std::floor(double(p.x) / range), -limit, limit)),
                    static_cast<int64_t>(std::clamp(std::floor(double(p.z) / range), -limit, limit))};
        };

        for (auto &[cell, members] : buckets)
            members.clear();
        for (auto entity : agentEntities)
        {
            auto &member = agents.get(entity);
            if (member.agentConfig->handle != agent)
                continue;
            buckets[cellAt(member.position)].push_back(&member);
        }
        std::erase_if(buckets, [](const auto &bucket)
                      { return bucket.second.empty(); });

        for (auto *member : followers)
        {
            constexpr int MaxNeighbours = DT_CROWDAGENT_MAX_NEIGHBOURS;
            std::array<std::pair<float, NavMeshAgent *>, MaxNeighbours> neighbours;
            int count = 0;
            const auto cell = cellAt(member->position);
            for (int z = -1; z <= 1; ++z)
                for (int x = -1; x <= 1; ++x)
                {
                    auto bucket = buckets.find({cell.first + x, cell.second + z});
                    if (bucket == buckets.end())
                        continue;
                    for (auto *other : bucket->second)
                    {
                        const auto delta = other->position - member->position;
                        const float d = delta.x * delta.x + delta.z * delta.z;
                        if (other == member || std::abs(delta.y) >= member->agentConfig->height || d > range * range)
                            continue;
                        int i = count;
                        while (i && neighbours[i - 1].first > d)
                            --i;
                        if (i == MaxNeighbours)
                            continue;
                        count = std::min(count + 1, MaxNeighbours);
                        std::move_backward(neighbours.begin() + i, neighbours.begin() + count - 1, neighbours.begin() + count);
                        neighbours[i] = {d, other};
                    }
                }
            avoidance->reset();
            for (int i = 0; i < count; ++i)
            {
                const auto &other = *neighbours[i].second;
                avoidance->addCircle(glm::value_ptr(other.position), other.agentConfig->radius, glm::value_ptr(other.velocity), glm::value_ptr(other.desired));
            }
            member->suggest(*query, avoidance.get(), dt);
        }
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

    Result<void> NavMeshState::flushObstacles()
    {
        ++revision;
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
        const auto queryExtents = data.QueryExtents();
        const glm::vec3 lo = data.center - queryExtents;
        const glm::vec3 hi = data.center + queryExtents;
        if (!dtVisfinite(glm::value_ptr(lo)) || !dtVisfinite(glm::value_ptr(hi)) ||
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

    bool NavMeshState::ValidQueryBounds(const glm::vec3 &position, const glm::vec3 &extent)
    {
        return dtVisfinite(glm::value_ptr(position)) && dtVisfinite(glm::value_ptr(extent)) && extent.x > 0 && extent.y > 0 && extent.z > 0;
    }

    Result<dtPolyRef> NavMeshState::nearestPoly(const glm::vec3 &position, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter) const
    {
        dtPolyRef ref = 0;
        const auto status = query->findNearestPoly(glm::value_ptr(position), glm::value_ptr(extent), &filter, &ref, glm::value_ptr(projected));
        if (dtStatusFailed(status))
            return std::unexpected("nearest polygon query failed: Detour status " + std::to_string(status));
        return ref;
    }

    Result<bool> NavMeshState::SamplePosition(const glm::vec3 &position, const glm::vec3 &extent, glm::vec3 &projected, const dtQueryFilter &filter) const
    {
        glm::vec3 result;
        auto ref = nearestPoly(position, extent, result, filter);
        if (!ref)
            return std::unexpected(ref.error());
        if (!*ref)
            return false;
        projected = result;
        return true;
    }

    Result<NavCorridorResult> NavMeshState::FindCorridor(const glm::vec3 &start, const glm::vec3 &end,
                                                         const glm::vec3 &extent, const dtQueryFilter &filter,
                                                         std::span<dtPolyRef> path, glm::vec3 &from, glm::vec3 &to) const
    {
        auto a = nearestPoly(start, extent, from, filter);
        auto b = nearestPoly(end, extent, to, filter);
        if (!a || !b)
            return std::unexpected(!a ? a.error() : b.error());
        if (!*a || !*b)
            return NavCorridorResult{0, false};
        int count = 0;
        const auto status = query->findPath(*a, *b, glm::value_ptr(from), glm::value_ptr(to), &filter,
                                            path.data(), &count, static_cast<int>(path.size()));
        if (dtStatusFailed(status))
            return std::unexpected("path search failed: Detour status " + std::to_string(status));
        if (mesh->getOffMeshConnectionByRef(path[count - 1]))
            --count;
        if (!count)
            return NavCorridorResult{0, false};
        const bool partial = path[count - 1] != *b || dtStatusDetail(status, DT_PARTIAL_RESULT | DT_BUFFER_TOO_SMALL | DT_OUT_OF_NODES);
        if (partial && dtStatusFailed(query->closestPointOnPoly(path[count - 1], glm::value_ptr(to), glm::value_ptr(to), nullptr)))
            return std::unexpected("cannot project partial path endpoint");
        return NavCorridorResult{count, partial};
    }

    Result<NavPath> NavMeshState::FindPath(const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, const dtQueryFilter &filter) const
    {
        glm::vec3 from, to;
        std::array<dtPolyRef, MaxNavPathPolys> corridor;
        auto route = FindCorridor(start, end, extent, filter, corridor, from, to);
        if (!route)
            return std::unexpected(route.error());
        const auto [count, partial] = *route;
        NavPath result;
        if (!count)
            return result;
        result.status = partial ? PathStatus::Partial : PathStatus::Complete;
        std::array<float, MaxNavPathPolys * 3> points;
        auto appendGround = [&](const glm::vec3 &startPoint, const glm::vec3 &endPoint, int first, int length) -> Result<bool>
        {
            const int capacity = MaxNavPathPolys - static_cast<int>(result.points.size());
            if (capacity < 2)
            {
                result.status = PathStatus::Partial;
                return false;
            }
            int pointCount = 0;
            const auto straight = query->findStraightPath(glm::value_ptr(startPoint), glm::value_ptr(endPoint),
                                                          corridor.data() + first, length, points.data(), nullptr, nullptr, &pointCount, capacity);
            if (dtStatusFailed(straight))
                return std::unexpected("cannot extract path points");
            for (int i = 0; i < pointCount; ++i)
            {
                glm::vec3 point(points[i * 3], points[i * 3 + 1], points[i * 3 + 2]);
                if (result.points.empty() || result.points.back() != point)
                    result.points.push_back(point);
            }
            if (dtStatusDetail(straight, DT_BUFFER_TOO_SMALL | DT_PARTIAL_RESULT))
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
            const auto *link = mesh->getOffMeshConnectionByRef(corridor[i]);
            if (!link)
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
            result.traversals.push_back({link->userId, entryIndex, entryIndex + 1});
            first = i + 1;
            segmentStart = exit;
        }
        auto appended = appendGround(segmentStart, to, first, count - first);
        if (!appended)
            return std::unexpected(appended.error());
        return result;
    }

    Result<bool> NavMeshState::Raycast(const glm::vec3 &start, const glm::vec3 &end, const glm::vec3 &extent, NavRaycast &hit, const dtQueryFilter &filter) const
    {
        glm::vec3 from;
        auto ref = nearestPoly(start, extent, from, filter);
        if (!ref)
            return std::unexpected(ref.error());
        if (!*ref)
            return false;
        float fraction;
        NavRaycast result;
        std::array<dtPolyRef, MaxNavPathPolys> visited;
        auto status = query->raycast(*ref, glm::value_ptr(from), glm::value_ptr(end), &filter, &fraction, glm::value_ptr(result.normal), visited.data(), nullptr, MaxNavPathPolys);
        if (dtStatusFailed(status) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL | DT_PARTIAL_RESULT))
            return std::unexpected("navigation raycast failed or incomplete: Detour status " + std::to_string(status));
        result.blocked = fraction < 1.0f;
        result.position = from + (end - from) * std::min(fraction, 1.0f);
        hit = result;
        return true;
    }
}
