#include <navigation/navmesh_bake.hpp>
#include <component/navmesh_obstacle.hpp>
#include <component/navmesh_region.hpp>
#include <component/navmesh_surface.hpp>
#include <component/navmesh_link.hpp>
#include <component/skeleton_animator.hpp>
#include <scene.hpp>
#include <asset/asset_manager.hpp>
#include <render/mesh.hpp>
#include <physics/physics.hpp>
#include <Jolt/Physics/Collision/TransformedShape.h>
#include <glm/matrix.hpp>
#include <cstring>
#include <unordered_map>
#include <utility>
#include <navigation/navmesh_link_build.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <logger.hpp>
#include <Recast.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>
#include <glm/gtc/type_ptr.hpp>
#include <unordered_set>
#include <algorithm>
#include <cmath>
#include <map>
#include <limits>
#include <memory>
#include <numeric>
#include <string>

namespace vke_navmesh
{
    using vke_common::Result;

    namespace
    {
        class BuildContext final : public rcContext
        {
        protected:
            void doLog(const rcLogCategory category, const char *msg, const int len) override
            {
                const std::string message(msg, static_cast<size_t>(len));
                if (category == RC_LOG_ERROR)
                    VKE_LOG_ERROR("[recast] {}", message)
                else if (category == RC_LOG_WARNING)
                    VKE_LOG_WARN("[recast] {}", message)
            }
        };

        template <typename T, void (*Free)(T *)>
        using RecastPtr = std::unique_ptr<T, decltype(Free)>;

        struct TileBuildInput
        {
            std::vector<float> vertices;
            std::vector<int> indices;
            std::vector<unsigned char> areas;
            std::vector<NavSurfaceInfo> surfaceInfoTable;
            int walkableRadius;
            int walkableHeight;
            int walkableClimb;
            int firstX;
            int firstY;
            int tileCountX;
            int tileCountY;
        };

        struct MeshGeometry
        {
            std::vector<char> vertices;
            std::vector<char> indices;
        };

        void appendMeshTriangles(const vke_render::Mesh &mesh, const MeshGeometry &geometry,
                                 const glm::mat4 &model, std::vector<glm::vec3> &triangles)
        {
            const bool mirrored = glm::determinant(model) < 0.0f;
            const uint64_t corners[3] = {0, mirrored ? 2u : 1u, mirrored ? 1u : 2u};
            const char *vertexData = geometry.vertices.data();
            const char *indexData = geometry.indices.data();
            for (const vke_render::MeshInfo &info : mesh.infos)
            {
                if (info.indexCnt < 3)
                    continue;

                const uint64_t vertexStride = info.getVertexUnitSize();
                const uint64_t indexStride = info.getIndexUnitSize();
                const char *primitiveVertices = vertexData + info.vertexOffset;
                const char *primitiveIndices = indexData + info.indexOffset;
                for (uint64_t indexOffset = 0; indexOffset + 2 < info.indexCnt; indexOffset += 3)
                {
                    for (const uint64_t corner : corners)
                    {
                        uint32_t index = 0;
                        std::memcpy(&index, primitiveIndices + (indexOffset + corner) * indexStride, indexStride);
                        glm::vec3 position;
                        std::memcpy(&position, primitiveVertices + index * vertexStride, sizeof(position));
                        triangles.push_back(glm::vec3(model * glm::vec4(position, 1.0f)));
                    }
                }
            }
        }

        void appendColliderTriangles(const JPH::TransformedShape &shape, std::vector<glm::vec3> &triangles)
        {
            JPH::Shape::GetTrianglesContext context;
            shape.GetTrianglesStart(context, JPH::AABox::sBiggest(), JPH::RVec3::sZero());
            constexpr int batchSize = 1024;
            JPH::Float3 vertices[batchSize * 3];
            int triangleCount = 0;
            while ((triangleCount = shape.GetTrianglesNext(context, batchSize, vertices, nullptr)) > 0)
                for (int vertex = 0; vertex < triangleCount * 3; ++vertex)
                    triangles.emplace_back(vertices[vertex].x, vertices[vertex].y, vertices[vertex].z);
        }

        vke_render::AABB toAABB(const JPH::AABox &bounds)
        {
            return {{bounds.mMin.GetX(), bounds.mMin.GetY(), bounds.mMin.GetZ()},
                    {bounds.mMax.GetX(), bounds.mMax.GetY(), bounds.mMax.GetZ()}};
        }
    }

    static Result<NavMeshGeometry> collectNavMeshGeometry(
        const vke_common::SceneManager &scene, entt::entity root, const vke_render::AABB &bounds,
        bool collectSubtreeOnly, std::vector<entt::entity> &entities)
    {
        const entt::registry &registry = scene.registry;
        if (!registry.valid(root) || !registry.all_of<vke_common::GameObject, vke_common::Transform>(root))
            return std::unexpected("navmesh region requires GameObject and Transform");

        NavMeshGeometry result;
        auto &triangles = result.triangles;
        std::unordered_map<entt::entity, NavSurfaceInfo> inheritedSurfaceInfos;
        auto resolveSurfaceInfo = [&](auto &&self, entt::entity entity) -> NavSurfaceInfo
        {
            if (entity == entt::null)
                return {};
            if (auto found = inheritedSurfaceInfos.find(entity); found != inheritedSurfaceInfos.end())
                return found->second;
            NavSurfaceInfo surfaceInfo;
            if (auto *component = registry.try_get<vke_component::NavMeshSurface>(entity))
                surfaceInfo = {component->area, component->flags};
            else
                surfaceInfo = self(self, registry.get<vke_common::Transform>(entity).parent);
            inheritedSurfaceInfos.emplace(entity, surfaceInfo);
            return surfaceInfo;
        };
        auto markTriangles = [&](entt::entity entity)
        {
            result.surfaceInfos.resize(triangles.size() / 3, resolveSurfaceInfo(resolveSurfaceInfo, entity));
        };
        std::unordered_map<const vke_render::Mesh *, MeshGeometry> meshGeometry;

        auto collectEntities = [&](const auto &entities)
        {
            for (const entt::entity entity : entities)
            {
                if (!registry.valid(entity) || scene.IsPendingDestroy(entity))
                    continue;

                const vke_common::GameObject *object = registry.try_get<vke_common::GameObject>(entity);
                const vke_common::Transform *transform = registry.try_get<vke_common::Transform>(entity);
                if (object == nullptr || transform == nullptr || !object->isStatic)
                    continue;

                if (registry.all_of<vke_component::NavMeshObstacle>(entity))
                    continue;

                const vke_component::RigidBody *rigidBody = registry.try_get<vke_component::RigidBody>(entity);
                if (rigidBody != nullptr && !rigidBody->bodyID.IsInvalid())
                {
                    JPH::BodyInterface &bodyInterface = vke_physics::PhysicsManager::GetBodyInterface();
                    if (bodyInterface.IsAdded(rigidBody->bodyID))
                    {
                        const JPH::TransformedShape shape = bodyInterface.GetTransformedShape(rigidBody->bodyID);
                        if (!toAABB(shape.GetWorldSpaceBounds()).Intersects(bounds))
                            continue;

                        const size_t triangleStart = triangles.size();
                        appendColliderTriangles(shape, triangles);
                        if (triangles.size() != triangleStart)
                        {
                            markTriangles(entity);
                            continue;
                        }
                    }
                }

                const vke_component::RenderableObject *renderable =
                    registry.try_get<vke_component::RenderableObject>(entity);
                const vke_render::Mesh *mesh =
                    renderable != nullptr && renderable->renderUnit != nullptr
                        ? renderable->renderUnit->mesh.get()
                        : nullptr;
                if (mesh == nullptr || mesh->infos.empty())
                {
                    const vke_component::SkeletonAnimator *animator =
                        registry.try_get<vke_component::SkeletonAnimator>(entity);
                    mesh = animator != nullptr && animator->renderUnit != nullptr
                               ? animator->renderUnit->mesh.get()
                               : nullptr;
                }
                if (mesh != nullptr && !mesh->infos.empty())
                {
                    if (!mesh->bounds.TransformBounds(transform->model).Intersects(bounds))
                        continue;

                    MeshGeometry &geometry = meshGeometry[mesh];
                    if (geometry.vertices.empty())
                        mesh->ReadData(geometry.vertices, geometry.indices);

                    appendMeshTriangles(*mesh, geometry, transform->model, triangles);
                    markTriangles(entity);
                }
            }
        };

        if (collectSubtreeOnly)
        {
            entities.push_back(root);
            scene.transformSystem.CollectEntitySubtree(entities);
            collectEntities(entities);
        }
        else
        {
            collectEntities(registry.view<const vke_common::GameObject, const vke_common::Transform>());
        }

        if (triangles.empty())
            return std::unexpected("navmesh region contains no bakeable geometry");
        return result;
    }

    template <typename Entities>
    static void collectLinks(const vke_common::SceneManager &scene, const Entities &entities,
                             uint32_t navMeshId, const vke_render::AABB &bounds, std::vector<NavOffMeshLink> &links)
    {
        for (const auto entity : entities)
        {
            if (scene.IsPendingDestroy(entity))
                continue;
            const auto *component = scene.registry.try_get<vke_component::NavMeshLink>(entity);
            if (!component || component->data.navMeshId != navMeshId)
                continue;
            const auto &linkTransform = scene.registry.get<vke_common::Transform>(entity);
            auto link = component->data.link;
            link.start = glm::vec3(linkTransform.model * glm::vec4(link.start, 1));
            link.end = glm::vec3(linkTransform.model * glm::vec4(link.end, 1));
            if (glm::any(glm::lessThan(link.start, bounds.min)) ||
                glm::any(glm::greaterThanEqual(link.start, bounds.max)))
                continue;
            links.push_back(link);
        }
    }

    static Result<std::vector<NavMeshTile>> buildTiles(
        const TileBuildInput &input, const NavMeshBuildSettings &settings,
        const NavAgentConfig &agent, bool updatable, const NavLinksByTile *linksByTile = nullptr)
    {
        const float cs = settings.cellSize;
        const float ch = settings.cellHeight;
        const int tileSize = settings.tileSize;
        const float tileWorldSize = tileSize * cs;
        const int triangleCount = static_cast<int>(input.indices.size() / 3);
        BuildContext context;
        const int borderSize = input.walkableRadius + 3;
        const int maxEdgeLen = static_cast<int>(settings.maxEdgeLength / cs);
        const float maxSimplificationError = settings.maxSimplificationError / cs;
        const int minRegionArea = static_cast<int>(settings.minRegionArea / (cs * cs));
        const int mergeRegionArea = static_cast<int>(settings.mergeRegionArea / (cs * cs));
        const float detailSampleDist = settings.detailSampleDistance < cs ? 0.0f : settings.detailSampleDistance;

        std::unique_ptr<NavMeshTileCache> tileCache;
        std::unique_ptr<dtNavMesh, decltype(&dtFreeNavMesh)> cacheMesh(nullptr, dtFreeNavMesh);
        if (updatable)
        {
            tileCache = std::make_unique<NavMeshTileCache>();
            tileCache->process.linksByTile = linksByTile;
            cacheMesh.reset(dtAllocNavMesh());
            dtNavMeshParams params{};
            params.tileWidth = params.tileHeight = tileWorldSize;
            params.maxTiles = 1;
            params.maxPolys = 1024;
            if (auto initialized = tileCache->Init(settings, agent.height, agent.radius, agent.maxClimb, 1); !initialized)
                return std::unexpected(initialized.error());
            if (!cacheMesh || dtStatusFailed(cacheMesh->init(&params)))
                return std::unexpected("cannot initialize tile cache builder");
        }

        std::vector<NavMeshTile> tiles;
        auto nextLinkTile = linksByTile ? linksByTile->begin() : NavLinksByTile::const_iterator{};
        for (int column = 0; linksByTile ? nextLinkTile != linksByTile->end() : column < input.tileCountX * input.tileCountY; ++column)
        {
            const int tileX = linksByTile ? nextLinkTile->first.X() - input.firstX : column % input.tileCountX;
            const int tileY = linksByTile ? nextLinkTile->first.Y() - input.firstY : column / input.tileCountX;
            if (linksByTile)
            {
                do
                    ++nextLinkTile;
                while (nextLinkTile != linksByTile->end() && nextLinkTile->first.X() == input.firstX + tileX &&
                       nextLinkTile->first.Y() == input.firstY + tileY);
            }
            const int tileWidth = tileSize;
            const int tileHeight = tileSize;
            float tileBmin[3] = {(input.firstX + tileX) * tileWorldSize, settings.boundsMin.y, (input.firstY + tileY) * tileWorldSize};
            float tileBmax[3] = {tileBmin[0] + tileWidth * cs, settings.boundsMax.y, tileBmin[2] + tileHeight * cs};
            float hfBmin[3] = {tileBmin[0] - borderSize * cs, tileBmin[1], tileBmin[2] - borderSize * cs};
            float hfBmax[3] = {tileBmax[0] + borderSize * cs, tileBmax[1], tileBmax[2] + borderSize * cs};
            const int hfWidth = tileWidth + 2 * borderSize;
            const int hfHeight = tileHeight + 2 * borderSize;

            RecastPtr<rcHeightfield, rcFreeHeightField> heightfield(rcAllocHeightfield(), rcFreeHeightField);
            if (!heightfield || !rcCreateHeightfield(&context, *heightfield, hfWidth, hfHeight,
                                                     hfBmin, hfBmax, cs, ch))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot create heightfield");

            if (!rcRasterizeTriangles(&context, input.vertices.data(), static_cast<int>(input.indices.size()),
                                      input.indices.data(), input.areas.data(), triangleCount, *heightfield, input.walkableClimb))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot rasterize geometry");

            rcFilterLowHangingWalkableObstacles(&context, input.walkableClimb, *heightfield);
            rcFilterLedgeSpans(&context, input.walkableHeight, input.walkableClimb, *heightfield);
            rcFilterWalkableLowHeightSpans(&context, input.walkableHeight, *heightfield);

            RecastPtr<rcCompactHeightfield, rcFreeCompactHeightfield> compactHeightfield(
                rcAllocCompactHeightfield(), rcFreeCompactHeightfield);
            if (!compactHeightfield || !rcBuildCompactHeightfield(&context, input.walkableHeight, input.walkableClimb,
                                                                  *heightfield, *compactHeightfield))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot build compact heightfield");

            if (!rcErodeWalkableArea(&context, input.walkableRadius, *compactHeightfield))
                return std::unexpected("cannot erode navmesh tile");

            if (updatable)
            {
                RecastPtr<rcHeightfieldLayerSet, rcFreeHeightfieldLayerSet> layers(
                    rcAllocHeightfieldLayerSet(), rcFreeHeightfieldLayerSet);
                if (!layers || !rcBuildHeightfieldLayers(&context, *compactHeightfield, borderSize,
                                                         input.walkableHeight, *layers))
                    return std::unexpected("cannot build navmesh heightfield layers");
                // Detour's coordinate queries enumerate at most 32 layers per column.
                if (layers->nlayers > 32)
                    return std::unexpected("tile cache supports at most 32 layers per tile coordinate");
                for (int index = 0; index < layers->nlayers; ++index)
                {
                    const auto &layer = layers->layers[index];
                    dtTileCacheLayerHeader header{};
                    header.magic = DT_TILECACHE_MAGIC;
                    header.version = DT_TILECACHE_VERSION;
                    header.tx = input.firstX + tileX;
                    header.ty = input.firstY + tileY;
                    header.tlayer = index;
                    rcVcopy(header.bmin, layer.bmin);
                    rcVcopy(header.bmax, layer.bmax);
                    header.width = static_cast<unsigned char>(layer.width);
                    header.height = static_cast<unsigned char>(layer.height);
                    header.minx = static_cast<unsigned char>(layer.minx);
                    header.maxx = static_cast<unsigned char>(layer.maxx);
                    header.miny = static_cast<unsigned char>(layer.miny);
                    header.maxy = static_cast<unsigned char>(layer.maxy);
                    header.hmin = static_cast<unsigned short>(layer.hmin);
                    header.hmax = static_cast<unsigned short>(layer.hmax);
                    unsigned char *bytes = nullptr;
                    int size = 0;
                    if (dtStatusFailed(dtBuildTileCacheLayer(&tileCache->compressor, &header, layer.heights,
                                                             layer.areas, layer.cons, &bytes, &size)))
                        return std::unexpected("cannot encode navmesh heightfield layer");
                    NavMeshTile tile;
                    tile.x = header.tx;
                    tile.y = header.ty;
                    tile.layer = index;
                    tile.cacheData.assign(bytes, bytes + size);
                    tile.cacheSurfaceInfos = input.surfaceInfoTable;
                    tileCache->process.surfaceInfosByTile[{tile.x, tile.y, tile.layer}] = input.surfaceInfoTable;
                    dtCompressedTileRef ref = 0;
                    const auto added = tileCache->cache->addTile(bytes, size, DT_COMPRESSEDTILE_FREE_DATA, &ref);
                    if (dtStatusFailed(added))
                    {
                        dtFree(bytes);
                        return std::unexpected("cannot add baked heightfield layer");
                    }
                    const auto built = tileCache->cache->buildNavMeshTile(ref, cacheMesh.get());
                    tileCache->cache->removeTile(ref, nullptr, nullptr);
                    tileCache->process.surfaceInfosByTile.erase({tile.x, tile.y, tile.layer});
                    if (dtStatusFailed(built))
                        return std::unexpected("cannot build cached navigation tile");
                    const auto *builtTile = cacheMesh->getTileAt(tile.x, tile.y, tile.layer);
                    if (!builtTile)
                        continue;
                    tile.data.assign(builtTile->data, builtTile->data + builtTile->dataSize);
                    cacheMesh->removeTile(cacheMesh->getTileRef(builtTile), nullptr, nullptr);
                    tiles.push_back(std::move(tile));
                }
                continue;
            }

            if (!rcBuildDistanceField(&context, *compactHeightfield) ||
                !rcBuildRegions(&context, *compactHeightfield, borderSize, minRegionArea, mergeRegionArea))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot build regions");

            RecastPtr<rcContourSet, rcFreeContourSet> contourSet(rcAllocContourSet(), rcFreeContourSet);
            if (!contourSet || !rcBuildContours(&context, *compactHeightfield, maxSimplificationError,
                                                maxEdgeLen, *contourSet))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot build contours");
            if (contourSet->nconts == 0)
                continue;

            RecastPtr<rcPolyMesh, rcFreePolyMesh> polyMesh(rcAllocPolyMesh(), rcFreePolyMesh);
            if (!polyMesh || !rcBuildPolyMesh(&context, *contourSet, settings.maxVertsPerPoly, *polyMesh))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot build polygon mesh");
            if (polyMesh->npolys == 0)
                continue;

            for (int i = 0; i < polyMesh->npolys; ++i)
            {
                const auto &surfaceInfo = input.surfaceInfoTable[polyMesh->areas[i] - 1];
                polyMesh->areas[i] = surfaceInfo.area;
                polyMesh->flags[i] = surfaceInfo.flags;
            }

            RecastPtr<rcPolyMeshDetail, rcFreePolyMeshDetail> detailMesh(
                rcAllocPolyMeshDetail(), rcFreePolyMeshDetail);
            if (!detailMesh || !rcBuildPolyMeshDetail(&context, *polyMesh, *compactHeightfield,
                                                      detailSampleDist, settings.detailSampleMaxError,
                                                      *detailMesh))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot build detail mesh");

            dtNavMeshCreateParams params{};
            params.verts = polyMesh->verts;
            params.vertCount = polyMesh->nverts;
            params.polys = polyMesh->polys;
            params.polyAreas = polyMesh->areas;
            params.polyFlags = polyMesh->flags;
            params.polyCount = polyMesh->npolys;
            params.nvp = polyMesh->nvp;
            params.detailMeshes = detailMesh->meshes;
            params.detailVerts = detailMesh->verts;
            params.detailVertsCount = detailMesh->nverts;
            params.detailTris = detailMesh->tris;
            params.detailTriCount = detailMesh->ntris;
            params.walkableHeight = agent.height;
            params.walkableRadius = agent.radius;
            params.walkableClimb = agent.maxClimb;
            params.tileX = input.firstX + tileX;
            params.tileY = input.firstY + tileY;
            params.tileLayer = 0;
            rcVcopy(params.bmin, polyMesh->bmin);
            rcVcopy(params.bmax, polyMesh->bmax);
            params.cs = cs;
            params.ch = ch;
            params.buildBvTree = true;

            NavLinkBuildData linkBuildData;
            if (linksByTile)
                if (auto found = linksByTile->find({params.tileX, params.tileY, params.tileLayer}); found != linksByTile->end())
                    linkBuildData.Apply(params, found->second);
            unsigned char *navData = nullptr;
            int navDataSize = 0;
            if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
                return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                       ": cannot create Detour tile data");

            NavMeshTile tile;
            tile.x = input.firstX + tileX;
            tile.y = input.firstY + tileY;
            tile.layer = 0;
            tile.data.assign(navData, navData + navDataSize);
            dtFree(navData);
            tiles.push_back(std::move(tile));

            VKE_LOG_DEBUG("Built navmesh tile {},{},{},{} bytes", tileX, tileY, 0, navDataSize)
        }

        if (tiles.empty())
            return std::unexpected("navmesh region contains no walkable surface");
        return tiles;
    }

    Result<std::vector<NavMeshTile>> BuildNavMeshTiles(
        const NavMeshGeometry &geometry,
        const NavMeshBuildSettings &settings,
        const NavAgentConfig &agent, bool updatable)
    {
        const auto &triangles = geometry.triangles;
        if (geometry.surfaceInfos.size() != triangles.size() / 3)
            return std::unexpected("navmesh requires one surface per triangle");
        if (auto valid = settings.Validate(); !valid)
            return std::unexpected(valid.error());
        if (auto valid = agent.Validate(); !valid)
            return std::unexpected(valid.error());
        if (updatable && settings.tileSize > 255)
            return std::unexpected("tile cache dimensions must fit in one byte");
        if (triangles.empty() || triangles.size() % 3 != 0)
            return std::unexpected("navmesh geometry must contain whole triangles");
        if (triangles.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
            return std::unexpected("navmesh geometry exceeds the supported vertex count");

        TileBuildInput input;
        const float cs = settings.cellSize;
        const float ch = settings.cellHeight;
        const float radiusInCells = std::ceil(agent.radius / cs);
        if (!(radiusInCells <= 127.0f))
            return std::unexpected("agent radius must span at most 127 cells; increase the cell size");
        input.walkableRadius = static_cast<int>(radiusInCells);
        input.walkableHeight = static_cast<int>(std::ceil(agent.height / ch));
        input.walkableClimb = static_cast<int>(std::floor(agent.maxClimb / ch));
        if (input.walkableHeight < 3)
            return std::unexpected("agent height must span at least three cell heights");

        const float tileWorldSize = settings.tileSize * cs;
        const double minX = std::floor(double(settings.boundsMin.x) / tileWorldSize);
        const double minY = std::floor(double(settings.boundsMin.z) / tileWorldSize);
        const double maxX = std::ceil(double(settings.boundsMax.x) / tileWorldSize);
        const double maxY = std::ceil(double(settings.boundsMax.z) / tileWorldSize);
        if (!std::isfinite(tileWorldSize) || tileWorldSize <= 0 ||
            minX < NavTileKey::MinCoordinate || minY < NavTileKey::MinCoordinate ||
            maxX > double(NavTileKey::MaxCoordinate) + 1 || maxY > double(NavTileKey::MaxCoordinate) + 1 ||
            (maxX - minX) * (maxY - minY) > MaxNavMeshTiles)
            return std::unexpected("navmesh grid exceeds supported bounds");
        input.firstX = static_cast<int>(minX);
        input.firstY = static_cast<int>(minY);
        input.tileCountX = static_cast<int>(maxX - minX);
        input.tileCountY = static_cast<int>(maxY - minY);
        const int tileSize = settings.tileSize;
        if (double(input.tileCountX) * input.tileCountY * tileSize * tileSize > (1 << 24))
            return std::unexpected("navmesh build area exceeds supported cell count");

        std::unordered_set<uint32_t> ids;
        for (const auto &link : geometry.links)
        {
            if (auto valid = link.Validate(); !valid)
                return std::unexpected(valid.error());
            const glm::vec3 extent(link.radius, agent.maxClimb, link.radius);
            const glm::vec3 queryMin = link.start - extent, queryMax = link.start + extent;
            const double minTileX = std::floor(double(queryMin.x) / tileWorldSize);
            const double minTileY = std::floor(double(queryMin.z) / tileWorldSize);
            const double maxTileX = std::floor(double(queryMax.x) / tileWorldSize);
            const double maxTileY = std::floor(double(queryMax.z) / tileWorldSize);
            if (!(minTileX >= NavTileKey::MinCoordinate && minTileY >= NavTileKey::MinCoordinate &&
                  maxTileX <= NavTileKey::MaxCoordinate && maxTileY <= NavTileKey::MaxCoordinate &&
                  (maxTileX - minTileX + 1) * (maxTileY - minTileY + 1) <= MaxNavMeshTiles))
                return std::unexpected("off-mesh link " + std::to_string(link.id) + " attachment query exceeds supported grid bounds");
            if (!ids.insert(link.id).second)
                return std::unexpected("duplicate off-mesh link ID " + std::to_string(link.id));
        }

        input.vertices.reserve(triangles.size() * 3);
        for (const glm::vec3 &vertex : triangles)
        {
            input.vertices.push_back(vertex.x);
            input.vertices.push_back(vertex.y);
            input.vertices.push_back(vertex.z);
        }

        const int triangleCount = static_cast<int>(triangles.size() / 3);
        input.indices.resize(triangles.size());
        std::iota(input.indices.begin(), input.indices.end(), 0);
        input.areas.reserve(triangleCount);
        for (const auto &surfaceInfo : geometry.surfaceInfos)
        {
            if (surfaceInfo.area >= DT_MAX_AREAS)
                return std::unexpected("navmesh area must be in 0..63");
            auto found = std::find(input.surfaceInfoTable.begin(), input.surfaceInfoTable.end(), surfaceInfo);
            if (found == input.surfaceInfoTable.end())
            {
                if (input.surfaceInfoTable.size() == RC_WALKABLE_AREA)
                    return std::unexpected("navmesh bake supports at most 63 distinct area/flags combinations");
                input.surfaceInfoTable.push_back(surfaceInfo);
                input.areas.push_back(static_cast<unsigned char>(input.surfaceInfoTable.size()));
            }
            else
                input.areas.push_back(static_cast<unsigned char>(found - input.surfaceInfoTable.begin() + 1));
        }

        BuildContext context;
        rcClearUnwalkableTriangles(&context, agent.maxSlopeAngle, input.vertices.data(),
                                   static_cast<int>(triangles.size()), input.indices.data(), triangleCount, input.areas.data());

        auto tiles = buildTiles(input, settings, agent, updatable);
        if (!tiles || geometry.links.empty())
            return tiles;

        std::unique_ptr<dtNavMesh, decltype(&dtFreeNavMesh)> mesh(dtAllocNavMesh(), dtFreeNavMesh);
        dtNavMeshParams params{};
        params.tileWidth = params.tileHeight = settings.cellSize * settings.tileSize;
        params.maxTiles = static_cast<int>(tiles->size());
        params.maxPolys = 1024;
        if (!mesh || dtStatusFailed(mesh->init(&params)))
            return std::unexpected("cannot initialize off-mesh attachment mesh");
        for (const auto &tile : *tiles)
        {
            const auto *header = reinterpret_cast<const dtMeshHeader *>(tile.data.data());
            if (header->polyCount > 1024)
                return std::unexpected("Detour tile exceeds 1024 polygons");
            auto *bytes = static_cast<unsigned char *>(dtAlloc(tile.data.size(), DT_ALLOC_PERM));
            if (!bytes)
                return std::unexpected("cannot allocate off-mesh attachment tile");
            std::memcpy(bytes, tile.data.data(), tile.data.size());
            if (dtStatusFailed(mesh->addTile(bytes, static_cast<int>(tile.data.size()), DT_TILE_FREE_DATA, 0, nullptr)))
            {
                dtFree(bytes);
                return std::unexpected("cannot add off-mesh attachment tile");
            }
            const auto *loaded = mesh->getTileAt(tile.x, tile.y, tile.layer);
            for (int i = 0; i < loaded->header->polyCount; ++i)
                loaded->polys[i].flags = 1;
        }
        dtNavMeshQuery query;
        if (dtStatusFailed(query.init(mesh.get(), 2048)))
            return std::unexpected("cannot initialize off-mesh attachment query");
        dtQueryFilter filter;
        NavLinksByTile linksByTile;
        for (auto link : geometry.links)
        {
            glm::vec3 extent(link.radius, agent.maxClimb, link.radius), projected{0};
            dtPolyRef ref = 0;
            auto status = query.findNearestPoly(glm::value_ptr(link.start), glm::value_ptr(extent), &filter, &ref, glm::value_ptr(projected));
            const glm::vec3 delta = projected - link.start;
            if (dtStatusFailed(status))
                return std::unexpected("off-mesh link " + std::to_string(link.id) + " attachment query failed: Detour status " + std::to_string(status));
            if (!ref || delta.x * delta.x + delta.z * delta.z > link.radius * link.radius)
                return std::unexpected("off-mesh link " + std::to_string(link.id) + " start has no attachment surface");
            const dtMeshTile *tile;
            const dtPoly *poly;
            mesh->getTileAndPolyByRefUnsafe(ref, &tile, &poly);
            const double endX = std::floor(double(link.end.x) / params.tileWidth);
            const double endY = std::floor(double(link.end.z) / params.tileHeight);
            if (std::abs(endX - tile->header->x) > 1 || std::abs(endY - tile->header->y) > 1)
                return std::unexpected("off-mesh link " + std::to_string(link.id) + " must end in the same or an adjacent tile column");
            link.start = projected;
            linksByTile[{tile->header->x, tile->header->y, tile->header->layer}].push_back(link);
        }
        auto linkedTiles = buildTiles(input, settings, agent, updatable, &linksByTile);
        if (!linkedTiles)
            return std::unexpected(linkedTiles.error());
        std::map<NavTileKey, NavMeshTile *> originals;
        for (auto &tile : *tiles)
            originals.emplace(NavTileKey{tile.x, tile.y, tile.layer}, &tile);
        for (auto &tile : *linkedTiles)
        {
            const NavTileKey key{tile.x, tile.y, tile.layer};
            if (auto found = linksByTile.find(key); found != linksByTile.end())
            {
                tile.links = std::move(found->second);
                const auto *header = reinterpret_cast<const dtMeshHeader *>(tile.data.data());
                if (header->offMeshConCount != tile.links.size() || header->polyCount > 1024)
                    return std::unexpected("off-mesh links exceed tile capacity or start lies outside its owner tile");
            }
            *originals.at(key) = std::move(tile);
        }
        return tiles;
    }

    Result<NavMeshBakeResult> BakeNavMeshRegion(entt::entity regionEntity, vke_common::AssetHandle agentConfigHandle)
    {
        vke_common::SceneManager *scene = vke_common::SceneManager::GetInstance();
        const vke_component::NavMeshRegion *region =
            scene->registry.try_get<vke_component::NavMeshRegion>(regionEntity);
        if (region == nullptr)
            return std::unexpected("entity has no NavMeshRegion component");
        const vke_common::Transform *transform = scene->registry.try_get<vke_common::Transform>(regionEntity);
        if (transform == nullptr)
            return std::unexpected("navmesh region requires Transform");

        auto agentConfig = vke_common::AssetManager::LoadNavAgentConfig(agentConfigHandle);
        if (!agentConfig)
            return std::unexpected("agent config: " + agentConfig.error());

        const vke_render::AABB localBounds{region->center - region->halfExtent,
                                           region->center + region->halfExtent};
        const vke_render::AABB worldBounds = localBounds.TransformBounds(transform->model);

        NavMeshBakeResult result;
        result.navMeshId = region->navMeshId;
        result.agentConfig = agentConfigHandle;
        result.settings.boundsMin = worldBounds.min;
        result.settings.boundsMax = worldBounds.max;

        const float width = result.settings.cellSize * result.settings.tileSize;
        const float border = (std::ceil((*agentConfig)->radius / result.settings.cellSize) + 3) * result.settings.cellSize;
        auto sampleBounds = worldBounds;
        for (int axis : {0, 2})
        {
            sampleBounds.min[axis] = std::floor(worldBounds.min[axis] / width) * width - border;
            sampleBounds.max[axis] = std::ceil(worldBounds.max[axis] / width) * width + border;
        }
        std::vector<entt::entity> subtree;
        auto triangles = collectNavMeshGeometry(*scene, regionEntity, sampleBounds, region->collectSubtreeOnly, subtree);
        if (!triangles)
            return std::unexpected(triangles.error());

        if (region->collectSubtreeOnly)
            collectLinks(*scene, subtree, region->navMeshId, worldBounds, triangles->links);
        else
            collectLinks(*scene, scene->registry.view<vke_component::NavMeshLink, vke_common::Transform>(),
                         region->navMeshId, worldBounds, triangles->links);

        auto tiles = BuildNavMeshTiles(*triangles, result.settings, **agentConfig, region->updatable);
        if (!tiles)
            return std::unexpected(tiles.error());
        result.tiles = std::move(*tiles);
        return result;
    }
}
