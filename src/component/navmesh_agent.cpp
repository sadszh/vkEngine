#include <component/navmesh_agent.hpp>
#include <DetourCrowd.h>
#include <DetourCommon.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <array>

namespace vke_component
{
    namespace
    {
        constexpr float PositionEpsilon = 0.001f;

        glm::vec3 limitLength(glm::vec3 v, float limit)
        {
            const float length = glm::length(v);
            return length > limit ? v * (limit / length) : v;
        }

        bool validCorridor(const dtPathCorridor &corridor, const dtNavMeshQuery &query, const dtQueryFilter &filter)
        {
            const auto *path = corridor.getPath();
            const auto *mesh = query.getAttachedNavMesh();
            for (int i = 0; i < corridor.getPathCount(); ++i)
            {
                if (!query.isValidPolyRef(path[i], &filter))
                    return false;
                if (i + 1 == corridor.getPathCount())
                    break;
                const dtMeshTile *tile;
                const dtPoly *poly;
                mesh->getTileAndPolyByRefUnsafe(path[i], &tile, &poly);
                auto link = poly->firstLink;
                while (link != DT_NULL_LINK && tile->links[link].ref != path[i + 1])
                    link = tile->links[link].next;
                if (link == DT_NULL_LINK)
                    return false;
            }
            return true;
        }
    }

    struct NavMeshAgent::Route
    {
        dtPathCorridor corridor;
        dtLocalBoundary walls;
    };

    NavMeshAgent::NavMeshAgent(entt::entity entity, const vke_common::Transform &transform, const NavMeshAgentData &data)
        : maxSpeed(data.maxSpeed), maxAcceleration(data.maxAcceleration),
          stoppingDistance(data.stoppingDistance), avoidanceEnabled(data.avoidanceEnabled),
          agentConfig(data.agentConfig.Get()), navMeshId(data.navMeshId),
          position(transform.GetGlobalPosition()), previous(position)
    {
        vke_navmesh::NavMeshManager::GetInstance()->RegisterAgent(navMeshId, entity);
    }

    NavMeshAgent::~NavMeshAgent() = default;
    NavMeshAgent::NavMeshAgent(NavMeshAgent &&) noexcept = default;
    NavMeshAgent &NavMeshAgent::operator=(NavMeshAgent &&) noexcept = default;

    void NavMeshAgent::Unload(entt::entity entity)
    {
        vke_navmesh::NavMeshManager::GetInstance()->UnregisterAgent(navMeshId, entity);
    }

    const vke_navmesh::NavMeshState *NavMeshAgent::getMesh() const
    {
        return vke_navmesh::NavMeshManager::GetInstance()->GetAgentMesh(navMeshId, agentConfig->handle);
    }

    vke_common::Result<bool> NavMeshAgent::SetDestination(const glm::vec3 &goal, const glm::vec3 &halfExtents, const dtQueryFilter &queryFilter)
    {
        const auto *mesh = getMesh();
        if (!mesh)
            return std::unexpected("Navigation mesh is unavailable");
        if (!vke_navmesh::NavMeshState::ValidQueryBounds(goal, halfExtents))
            return std::unexpected("Invalid navigation query bounds");
        glm::vec3 projected;
        auto sampled = mesh->SamplePosition(goal, halfExtents, projected, queryFilter);
        if (!sampled || !*sampled)
            return sampled;
        destination = goal;
        extent = halfExtents;
        filter = queryFilter;
        crossing = 0;
        state = NavAgentMoveState::Planning;
        return true;
    }

    void NavMeshAgent::Stop()
    {
        state = NavAgentMoveState::Idle;
        route.reset();
        crossing = 0;
    }

    bool NavMeshAgent::GetPositionSuggestion(bool pathCorner, glm::vec3 &out) const
    {
        if (state != NavAgentMoveState::Following)
            return false;
        const auto *mesh = getMesh();
        if (!mesh || mesh->Generation() != generation || mesh->Revision() != revision)
            return false;
        out = pathCorner ? corner : suggestion;
        return true;
    }

    vke_common::Result<bool> NavMeshAgent::plan(const vke_navmesh::NavMeshState &mesh)
    {
        glm::vec3 from, to;
        std::array<dtPolyRef, vke_navmesh::MaxNavPathPolys> path;
        auto result = mesh.FindCorridor(position, destination, extent, filter, path, from, to);
        if (!result)
            return std::unexpected(result.error());
        if (!result->count)
            return false;
        partial = result->partial;
        if (!route)
        {
            auto fresh = std::make_unique<Route>();
            if (!fresh->corridor.init(vke_navmesh::MaxNavPathPolys))
                return std::unexpected("cannot initialize navigation path corridor");
            route = std::move(fresh);
        }
        route->walls.reset();
        route->corridor.reset(path[0], glm::value_ptr(from));
        route->corridor.setCorridor(glm::value_ptr(to), path.data(), result->count);
        return true;
    }

    void NavMeshAgent::prepare(const vke_navmesh::NavMeshState &mesh, float dt)
    {
        desired = {};
        if (state == NavAgentMoveState::Idle || state == NavAgentMoveState::Arrived)
            return;
        auto &query = mesh.Query();
        const bool replaced = generation != mesh.Generation();
        const bool changed = replaced || revision != mesh.Revision();
        generation = mesh.Generation();
        revision = mesh.Revision();
        if (state == NavAgentMoveState::Unreachable && !changed && position == previous)
            return;

        bool replan = state != NavAgentMoveState::Following || replaced;
        if (!replan && changed)
        {
            route->walls.reset();
            replan = partial || !validCorridor(route->corridor, query, filter) ||
                     (crossing && !query.isValidPolyRef(crossing, &filter));
        }

        if (!replan && crossing)
        {
            const glm::vec3 segment = linkEnd - linkStart;
            const float t = glm::clamp(glm::dot(position - linkStart, segment) /
                                           std::max(glm::dot(segment, segment), 1e-8f),
                                       0.0f, 1.0f);
            if (glm::distance(position, linkEnd) <= PositionEpsilon)
                crossing = 0;
            else if (glm::distance(position, linkStart + t * segment) > agentConfig->radius)
                replan = true;
        }
        if (!replan && !crossing)
        {
            const bool moved = route->corridor.movePosition(glm::value_ptr(position), &query, &filter);
            const auto offset = glm::abs(position - glm::make_vec3(route->corridor.getPos()));
            replan = !moved || std::max(offset.x, offset.z) > PositionEpsilon || offset.y > extent.y;
        }
        if (replan)
        {
            crossing = 0;
            auto planned = plan(mesh);
            VKE_FATAL_IF(!planned, "NavMeshAgent on mesh {} failed to plan a route: {}", navMeshId, planned.error())
            if (!*planned)
            {
                state = NavAgentMoveState::Unreachable;
                return;
            }
        }

        state = NavAgentMoveState::Following;
        if (!crossing)
        {
            const auto floor = glm::make_vec3(route->corridor.getPos());
            const auto goal = glm::make_vec3(route->corridor.getTarget());
            if (route->corridor.getPathCount() == 1 &&
                glm::distance(position, goal) <= std::max(PositionEpsilon, stoppingDistance))
            {
                state = partial ? NavAgentMoveState::Unreachable : NavAgentMoveState::Arrived;
                return;
            }
            float points[DT_CROWDAGENT_MAX_CORNERS * 3];
            unsigned char flags[DT_CROWDAGENT_MAX_CORNERS];
            dtPolyRef refs[DT_CROWDAGENT_MAX_CORNERS];
            int count = route->corridor.findCorners(points, flags, refs, DT_CROWDAGENT_MAX_CORNERS, &query, &filter);
            corner = count ? glm::make_vec3(points) : goal;
            if (count && (flags[0] & DT_STRAIGHTPATH_OFFMESH_CONNECTION) &&
                glm::distance(floor, corner) <= std::max(PositionEpsilon, agentConfig->radius * 0.25f))
            {
                dtPolyRef endpoints[2];
                if (route->corridor.moveOverOffmeshConnection(refs[0], endpoints, glm::value_ptr(linkStart), glm::value_ptr(linkEnd), &query))
                    crossing = refs[0];
            }
        }
        if (crossing)
            corner = linkEnd;
        auto delta = corner - position;
        if (!crossing)
            delta.y = 0;
        desired = limitLength(delta / dt, maxSpeed);
    }

    void NavMeshAgent::suggest(dtNavMeshQuery &query, dtObstacleAvoidanceQuery *avoidance, float dt)
    {
        constexpr dtObstacleAvoidanceParams sampling{0.4f, 2, 0.75f, 0.75f, 2.5f, 2.5f, 33, 7, 2, 5};
        const float radius = agentConfig->radius;
        const float range = radius * 8;
        auto nextVelocity = desired;
        if (avoidance)
        {
            auto &walls = route->walls;
            const float *floor = route->corridor.getPos();
            if (dtVdistSqr(floor, walls.getCenter()) > dtSqr(range * 0.25f))
                walls.update(route->corridor.getFirstPoly(), floor, range, &query, &filter);
            for (int i = 0; i < walls.getSegmentCount(); ++i)
            {
                const float *s = walls.getSegment(i);
                if (dtTriArea2D(glm::value_ptr(position), s, s + 3) >= 0)
                    avoidance->addSegment(s, s + 3);
            }
            if (avoidance->getObstacleCircleCount() || avoidance->getObstacleSegmentCount())
                avoidance->sampleVelocityAdaptive(glm::value_ptr(position), radius, maxSpeed,
                                                  glm::value_ptr(velocity), glm::value_ptr(desired), glm::value_ptr(nextVelocity), &sampling);
        }

        auto actual = velocity;
        if (!crossing)
            actual.y = 0;
        auto stepVelocity = limitLength(actual + limitLength(nextVelocity - actual, maxAcceleration * dt), maxSpeed);
        const glm::vec3 end = position + limitLength(stepVelocity * dt, glm::distance(position, corner));
        suggestion = end;
        if (!crossing)
        {
            dtPolyRef visited[16];
            int count = 0;
            if (dtStatusSucceed(query.moveAlongSurface(route->corridor.getFirstPoly(), route->corridor.getPos(), glm::value_ptr(end),
                                                       &filter, glm::value_ptr(suggestion), visited, &count, 16)) &&
                count)
                query.getPolyHeight(visited[count - 1], glm::value_ptr(suggestion), &suggestion.y);
            else
                suggestion = position;
        }
    }
}
