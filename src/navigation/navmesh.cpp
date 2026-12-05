#include <navigation/navmesh.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <binary_io.hpp>
#include <logger.hpp>
#include <Recast.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>
#include <glm/gtc/type_ptr.hpp>
#include <unordered_set>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <limits>
#include <memory>
#include <numeric>
#include <string>
#include <system_error>

namespace vke_navmesh
{
    using vke_common::PathToUTF8;
    using vke_common::ReadBytes;
    using vke_common::Result;
    using vke_common::WriteBytes;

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

        const float cs = settings.cellSize;
        const float ch = settings.cellHeight;
        const float radiusInCells = std::ceil(agent.radius / cs);
        if (!(radiusInCells <= 127.0f))
            return std::unexpected("agent radius must span at most 127 cells; increase the cell size");
        const int walkableRadius = static_cast<int>(radiusInCells);
        const int walkableHeight = static_cast<int>(std::ceil(agent.height / ch));
        const int walkableClimb = static_cast<int>(std::floor(agent.maxClimb / ch));
        if (walkableHeight < 3)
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
        const int firstX = static_cast<int>(minX), firstY = static_cast<int>(minY);
        const int tileCountX = static_cast<int>(maxX - minX), tileCountY = static_cast<int>(maxY - minY);
        const int tileSize = settings.tileSize;
        if (double(tileCountX) * tileCountY * tileSize * tileSize > (1 << 24))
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

        const int borderSize = walkableRadius + 3;
        const int maxEdgeLen = static_cast<int>(settings.maxEdgeLength / cs);
        const float maxSimplificationError = settings.maxSimplificationError / cs;
        const int minRegionArea = static_cast<int>(settings.minRegionArea / (cs * cs));
        const int mergeRegionArea = static_cast<int>(settings.mergeRegionArea / (cs * cs));
        const float detailSampleDist = settings.detailSampleDistance < cs ? 0.0f : settings.detailSampleDistance;

        std::vector<float> vertices;
        vertices.reserve(triangles.size() * 3);
        for (const glm::vec3 &vertex : triangles)
        {
            vertices.push_back(vertex.x);
            vertices.push_back(vertex.y);
            vertices.push_back(vertex.z);
        }

        const int triangleCount = static_cast<int>(triangles.size() / 3);
        std::vector<int> indices(triangles.size());
        std::iota(indices.begin(), indices.end(), 0);
        std::vector<unsigned char> areas;
        areas.reserve(triangleCount);
        std::vector<NavSurfaceInfo> surfaceInfoTable;
        for (const auto &surfaceInfo : geometry.surfaceInfos)
        {
            if (surfaceInfo.area >= DT_MAX_AREAS)
                return std::unexpected("navmesh area must be in 0..63");
            auto found = std::find(surfaceInfoTable.begin(), surfaceInfoTable.end(), surfaceInfo);
            if (found == surfaceInfoTable.end())
            {
                if (surfaceInfoTable.size() == RC_WALKABLE_AREA)
                    return std::unexpected("navmesh bake supports at most 63 distinct area/flags combinations");
                surfaceInfoTable.push_back(surfaceInfo);
                areas.push_back(static_cast<unsigned char>(surfaceInfoTable.size()));
            }
            else
                areas.push_back(static_cast<unsigned char>(found - surfaceInfoTable.begin() + 1));
        }

        BuildContext context;
        rcClearUnwalkableTriangles(&context, agent.maxSlopeAngle, vertices.data(),
                                   static_cast<int>(triangles.size()), indices.data(), triangleCount, areas.data());

        auto buildTiles = [&](const NavLinksByTile *linksByTile = nullptr) -> Result<std::vector<NavMeshTile>>
        {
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
                if (!tileCache->Init(settings, agent.height, agent.radius, agent.maxClimb, 1) ||
                    !cacheMesh || dtStatusFailed(cacheMesh->init(&params)))
                    return std::unexpected("cannot initialize tile cache builder");
            }

            std::vector<NavMeshTile> tiles;
            auto nextLinkTile = linksByTile ? linksByTile->begin() : NavLinksByTile::const_iterator{};
            for (int column = 0; linksByTile ? nextLinkTile != linksByTile->end() : column < tileCountX * tileCountY; ++column)
            {
                const int tileX = linksByTile ? nextLinkTile->first.X() - firstX : column % tileCountX;
                const int tileY = linksByTile ? nextLinkTile->first.Y() - firstY : column / tileCountX;
                if (linksByTile)
                {
                    do
                        ++nextLinkTile;
                    while (nextLinkTile != linksByTile->end() && nextLinkTile->first.X() == firstX + tileX &&
                           nextLinkTile->first.Y() == firstY + tileY);
                }
                const int tileWidth = tileSize;
                const int tileHeight = tileSize;
                float tileBmin[3] = {(firstX + tileX) * tileWorldSize, settings.boundsMin.y, (firstY + tileY) * tileWorldSize};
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

                if (!rcRasterizeTriangles(&context, vertices.data(), static_cast<int>(triangles.size()),
                                          indices.data(), areas.data(), triangleCount, *heightfield, walkableClimb))
                    return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                           ": cannot rasterize geometry");

                rcFilterLowHangingWalkableObstacles(&context, walkableClimb, *heightfield);
                rcFilterLedgeSpans(&context, walkableHeight, walkableClimb, *heightfield);
                rcFilterWalkableLowHeightSpans(&context, walkableHeight, *heightfield);

                RecastPtr<rcCompactHeightfield, rcFreeCompactHeightfield> compactHeightfield(
                    rcAllocCompactHeightfield(), rcFreeCompactHeightfield);
                if (!compactHeightfield || !rcBuildCompactHeightfield(&context, walkableHeight, walkableClimb,
                                                                      *heightfield, *compactHeightfield))
                    return std::unexpected("navmesh tile " + std::to_string(tileX) + "," + std::to_string(tileY) +
                                           ": cannot build compact heightfield");

                if (!rcErodeWalkableArea(&context, walkableRadius, *compactHeightfield))
                    return std::unexpected("cannot erode navmesh tile");

                if (updatable)
                {
                    RecastPtr<rcHeightfieldLayerSet, rcFreeHeightfieldLayerSet> layers(
                        rcAllocHeightfieldLayerSet(), rcFreeHeightfieldLayerSet);
                    if (!layers || !rcBuildHeightfieldLayers(&context, *compactHeightfield, borderSize,
                                                             walkableHeight, *layers))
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
                        header.tx = firstX + tileX;
                        header.ty = firstY + tileY;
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
                        tile.cacheSurfaceInfos = surfaceInfoTable;
                        tileCache->process.surfaceInfosByTile[{tile.x, tile.y, tile.layer}] = surfaceInfoTable;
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
                    const auto &surfaceInfo = surfaceInfoTable[polyMesh->areas[i] - 1];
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
                params.tileX = firstX + tileX;
                params.tileY = firstY + tileY;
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
                tile.x = firstX + tileX;
                tile.y = firstY + tileY;
                tile.layer = 0;
                tile.data.assign(navData, navData + navDataSize);
                dtFree(navData);
                tiles.push_back(std::move(tile));

                VKE_LOG_DEBUG("Built navmesh tile {},{},{},{} bytes", tileX, tileY, 0, navDataSize)
            }

            if (tiles.empty())
                return std::unexpected("navmesh region contains no walkable surface");
            return tiles;
        };
        auto tiles = buildTiles();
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
            if (dtStatusFailed(status) || !ref || delta.x * delta.x + delta.z * delta.z > link.radius * link.radius)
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
        auto linkedTiles = buildTiles(&linksByTile);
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

    Result<void> WriteNavMeshFile(const std::filesystem::path &path, const std::vector<NavMeshTile> &tiles)
    {
        if (tiles.empty())
            return std::unexpected(PathToUTF8(path) + ": navmesh contains no tiles");
        if (tiles.size() > MaxNavMeshTiles)
            return std::unexpected(PathToUTF8(path) + ": too many navmesh tiles");
        for (const NavMeshTile &tile : tiles)
        {
            if (!NavTileKey::IsValid(tile.x, tile.y, tile.layer))
                return std::unexpected(PathToUTF8(path) + ": navmesh tile coordinate exceeds supported bounds");
            if (tile.data.empty() || tile.data.size() > MaxNavMeshTileBytes || tile.cacheData.size() > MaxNavMeshTileBytes)
                return std::unexpected(PathToUTF8(path) + ": invalid navmesh tile size");
            if (tile.cacheSurfaceInfos.size() > 63 || tile.cacheData.empty() != tile.cacheSurfaceInfos.empty())
                return std::unexpected("invalid tile cache surface table");
            if (tile.links.size() > 1024)
                return std::unexpected("too many off-mesh links in tile");
            for (const auto &link : tile.links)
                if (auto valid = link.Validate(); !valid)
                    return valid;
            for (const auto &surfaceInfo : tile.cacheSurfaceInfos)
                if (surfaceInfo.area >= DT_MAX_AREAS)
                    return std::unexpected("invalid tile cache surface area");
        }

        auto temporary = path;
        temporary += ".tmp";
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return std::unexpected(PathToUTF8(temporary) + ": cannot create temporary navmesh file");

        const uint32_t magic = NavMeshFileMagic;
        const uint32_t version = NavMeshFileVersion;
        const uint32_t tileCount = static_cast<uint32_t>(tiles.size());
        bool written = WriteBytes(out, &magic, sizeof(magic)) &&
                       WriteBytes(out, &version, sizeof(version)) &&
                       WriteBytes(out, &tileCount, sizeof(tileCount));
        for (const NavMeshTile &tile : tiles)
        {
            const int32_t x = tile.x;
            const int32_t y = tile.y;
            const int32_t layer = tile.layer;
            const uint32_t dataSize = static_cast<uint32_t>(tile.data.size());
            const uint32_t cacheSize = static_cast<uint32_t>(tile.cacheData.size());
            const uint8_t surfaceInfoCount = static_cast<uint8_t>(tile.cacheSurfaceInfos.size());
            written = written && WriteBytes(out, &x, sizeof(x)) && WriteBytes(out, &y, sizeof(y)) &&
                      WriteBytes(out, &layer, sizeof(layer)) && WriteBytes(out, &dataSize, sizeof(dataSize)) &&
                      WriteBytes(out, &cacheSize, sizeof(cacheSize)) && WriteBytes(out, &surfaceInfoCount, sizeof(surfaceInfoCount));
            for (const auto &surfaceInfo : tile.cacheSurfaceInfos)
                written = written && WriteBytes(out, &surfaceInfo.area, sizeof(surfaceInfo.area)) &&
                          WriteBytes(out, &surfaceInfo.flags, sizeof(surfaceInfo.flags));
            const uint32_t linkCount = static_cast<uint32_t>(tile.links.size());
            written = written && WriteBytes(out, &linkCount, sizeof(linkCount));
            for (const auto &link : tile.links)
            {
                const uint8_t direction = link.bidirectional, enabled = link.enabled;
                written = written && WriteBytes(out, &link.id, sizeof(link.id)) &&
                          WriteBytes(out, glm::value_ptr(link.start), 3 * sizeof(float)) &&
                          WriteBytes(out, glm::value_ptr(link.end), 3 * sizeof(float)) &&
                          WriteBytes(out, &link.radius, sizeof(link.radius)) &&
                          WriteBytes(out, &link.surface.area, sizeof(link.surface.area)) &&
                          WriteBytes(out, &link.surface.flags, sizeof(link.surface.flags)) &&
                          WriteBytes(out, &direction, sizeof(direction)) && WriteBytes(out, &enabled, sizeof(enabled));
            }
            written = written && WriteBytes(out, tile.data.data(), tile.data.size()) &&
                      (!cacheSize || WriteBytes(out, tile.cacheData.data(), tile.cacheData.size()));
            if (!written)
                break;
        }
        out.close();
        if (!written || out.fail())
        {
            std::error_code removeError;
            std::filesystem::remove(temporary, removeError);
            return std::unexpected(PathToUTF8(temporary) + ": failed to write navmesh file");
        }

        std::error_code renameError;
        std::filesystem::rename(temporary, path, renameError);
        if (renameError)
        {
            std::error_code removeError;
            std::filesystem::remove(temporary, removeError);
            return std::unexpected(PathToUTF8(path) + ": replace navmesh file: " + renameError.message());
        }
        return {};
    }

    Result<std::vector<NavMeshTile>> ReadNavMeshFile(const std::filesystem::path &path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            return std::unexpected(PathToUTF8(path) + ": cannot open navmesh file");

        uint32_t magic = 0;
        uint32_t version = 0;
        uint32_t tileCount = 0;
        if (!ReadBytes(in, &magic, sizeof(magic)) || !ReadBytes(in, &version, sizeof(version)) ||
            !ReadBytes(in, &tileCount, sizeof(tileCount)))
            return std::unexpected(PathToUTF8(path) + ": truncated navmesh header");
        if (magic != NavMeshFileMagic)
            return std::unexpected(PathToUTF8(path) + ": not a navmesh file");
        if (version != NavMeshFileVersion)
            return std::unexpected(PathToUTF8(path) + ": unsupported navmesh version " + std::to_string(version));
        if (tileCount == 0 || tileCount > MaxNavMeshTiles)
            return std::unexpected(PathToUTF8(path) + ": invalid navmesh tile count");

        std::vector<NavMeshTile> tiles;
        tiles.reserve(tileCount);
        std::unordered_set<uint32_t> linkIds;
        for (uint32_t i = 0; i < tileCount; ++i)
        {
            int32_t x = 0;
            int32_t y = 0;
            int32_t layer = 0;
            uint32_t dataSize = 0;
            uint32_t cacheSize = 0;
            if (!ReadBytes(in, &x, sizeof(x)) || !ReadBytes(in, &y, sizeof(y)) ||
                !ReadBytes(in, &layer, sizeof(layer)) || !ReadBytes(in, &dataSize, sizeof(dataSize)) ||
                !ReadBytes(in, &cacheSize, sizeof(cacheSize)))
                return std::unexpected(PathToUTF8(path) + ": truncated navmesh tile header");
            if (!NavTileKey::IsValid(x, y, layer) || dataSize == 0 || dataSize > MaxNavMeshTileBytes || cacheSize > MaxNavMeshTileBytes)
                return std::unexpected(PathToUTF8(path) + ": invalid navmesh tile");

            NavMeshTile tile;
            tile.x = x;
            tile.y = y;
            tile.layer = layer;
            uint8_t surfaceInfoCount = 0;
            if (!ReadBytes(in, &surfaceInfoCount, sizeof(surfaceInfoCount)) || surfaceInfoCount > 63 ||
                (cacheSize == 0) != (surfaceInfoCount == 0))
                return std::unexpected("invalid tile cache surface table");
            tile.cacheSurfaceInfos.resize(surfaceInfoCount);
            for (auto &surfaceInfo : tile.cacheSurfaceInfos)
                if (!ReadBytes(in, &surfaceInfo.area, sizeof(surfaceInfo.area)) ||
                    !ReadBytes(in, &surfaceInfo.flags, sizeof(surfaceInfo.flags)) || surfaceInfo.area >= DT_MAX_AREAS)
                    return std::unexpected("invalid tile cache surface entry");
            uint32_t linkCount = 0;
            if (!ReadBytes(in, &linkCount, sizeof(linkCount)) || linkCount > 1024)
                return std::unexpected("invalid off-mesh link count");
            tile.links.resize(linkCount);
            for (auto &link : tile.links)
            {
                uint8_t direction = 0, enabled = 0;
                if (!ReadBytes(in, &link.id, sizeof(link.id)) ||
                    !ReadBytes(in, glm::value_ptr(link.start), 3 * sizeof(float)) ||
                    !ReadBytes(in, glm::value_ptr(link.end), 3 * sizeof(float)) ||
                    !ReadBytes(in, &link.radius, sizeof(link.radius)) ||
                    !ReadBytes(in, &link.surface.area, sizeof(link.surface.area)) ||
                    !ReadBytes(in, &link.surface.flags, sizeof(link.surface.flags)) ||
                    !ReadBytes(in, &direction, sizeof(direction)) || !ReadBytes(in, &enabled, sizeof(enabled)) ||
                    direction > 1 || enabled > 1)
                    return std::unexpected("invalid off-mesh link record");
                link.bidirectional = direction != 0;
                link.enabled = enabled != 0;
                if (auto valid = link.Validate(); !valid)
                    return std::unexpected(valid.error());
                if (!linkIds.insert(link.id).second)
                    return std::unexpected("duplicate off-mesh link ID");
            }
            tile.data.resize(dataSize);
            if (!ReadBytes(in, tile.data.data(), tile.data.size()))
                return std::unexpected(PathToUTF8(path) + ": truncated navmesh tile data");
            dtMeshHeader header{};
            if (tile.data.size() < sizeof(header))
                return std::unexpected("truncated Detour tile header");
            std::memcpy(&header, tile.data.data(), sizeof(header));
            if (header.magic != DT_NAVMESH_MAGIC || header.version != DT_NAVMESH_VERSION ||
                header.x != x || header.y != y || header.layer != layer || header.polyCount <= 0 ||
                header.vertCount <= 0 || header.maxLinkCount < 0 ||
                header.detailVertCount < 0 || header.detailTriCount < 0 || header.bvNodeCount < 0 ||
                header.offMeshConCount != tile.links.size() || header.offMeshBase <= 0 ||
                header.offMeshBase > header.polyCount || header.polyCount - header.offMeshBase != header.offMeshConCount ||
                header.detailMeshCount != header.offMeshBase)
                return std::unexpected("invalid Detour tile header");
            auto aligned = [](uint64_t bytes)
            { return (bytes + 3) & ~uint64_t(3); };
            const uint64_t size = aligned(sizeof(header)) + aligned(uint64_t(header.vertCount) * 3 * sizeof(float)) +
                                  aligned(uint64_t(header.polyCount) * sizeof(dtPoly)) + aligned(uint64_t(header.maxLinkCount) * sizeof(dtLink)) +
                                  aligned(uint64_t(header.detailMeshCount) * sizeof(dtPolyDetail)) + aligned(uint64_t(header.detailVertCount) * 3 * sizeof(float)) +
                                  aligned(uint64_t(header.detailTriCount) * 4) + aligned(uint64_t(header.bvNodeCount) * sizeof(dtBVNode)) +
                                  aligned(uint64_t(header.offMeshConCount) * sizeof(dtOffMeshConnection));
            if (size != tile.data.size())
                return std::unexpected("invalid Detour tile data size");
            const auto *polys = reinterpret_cast<const dtPoly *>(tile.data.data() + aligned(sizeof(header)) +
                                                                 aligned(uint64_t(header.vertCount) * 3 * sizeof(float)));
            const auto *connections = reinterpret_cast<const dtOffMeshConnection *>(tile.data.data() + size -
                                                                                    aligned(uint64_t(header.offMeshConCount) * sizeof(dtOffMeshConnection)));
            for (int index = 0; index < header.offMeshConCount; ++index)
            {
                const auto &link = tile.links[index];
                const auto &connection = connections[index];
                if (connection.poly != header.offMeshBase + index || connection.userId != link.id ||
                    connection.rad != link.radius || connection.flags != (link.bidirectional ? DT_OFFMESH_CON_BIDIR : 0))
                    return std::unexpected("off-mesh connection differs from its definition");
                const auto &poly = polys[connection.poly];
                if (poly.getType() != DT_POLYTYPE_OFFMESH_CONNECTION || poly.vertCount != 2 ||
                    poly.verts[0] >= header.vertCount || poly.verts[1] >= header.vertCount ||
                    poly.getArea() != link.surface.area || poly.flags != (link.enabled ? link.surface.flags : 0))
                    return std::unexpected("invalid off-mesh polygon");
                for (int axis = 0; axis < 3; ++axis)
                    if (connection.pos[axis] != link.start[axis] || connection.pos[axis + 3] != link.end[axis])
                        return std::unexpected("off-mesh endpoint differs from its definition");
            }
            if (cacheSize)
            {
                tile.cacheData.resize(cacheSize);
                if (!ReadBytes(in, tile.cacheData.data(), cacheSize))
                    return std::unexpected("truncated tile cache layer data");
                dtTileCacheLayerHeader cacheHeader{};
                const size_t headerSize = (sizeof(cacheHeader) + 3) & ~size_t(3);
                if (cacheSize < headerSize)
                    return std::unexpected("truncated tile cache layer header");
                std::memcpy(&cacheHeader, tile.cacheData.data(), sizeof(cacheHeader));
                if (cacheHeader.magic != DT_TILECACHE_MAGIC || cacheHeader.version != DT_TILECACHE_VERSION ||
                    cacheHeader.tx != x || cacheHeader.ty != y || cacheHeader.tlayer != layer || layer >= 32 ||
                    !cacheHeader.width || !cacheHeader.height || cacheHeader.minx > cacheHeader.maxx ||
                    cacheHeader.miny > cacheHeader.maxy || cacheHeader.maxx >= cacheHeader.width ||
                    cacheHeader.maxy >= cacheHeader.height || cacheHeader.hmin > cacheHeader.hmax ||
                    cacheHeader.hmax - cacheHeader.hmin > 255)
                    return std::unexpected("invalid tile cache layer header");
                for (int axis = 0; axis < 3; ++axis)
                    if (!std::isfinite(cacheHeader.bmin[axis]) || !std::isfinite(cacheHeader.bmax[axis]) ||
                        cacheHeader.bmin[axis] != header.bmin[axis] || cacheHeader.bmax[axis] != header.bmax[axis])
                        return std::unexpected("tile cache and navigation tile bounds differ");
                if (!std::isfinite(header.walkableHeight) || header.walkableHeight <= 0 ||
                    !std::isfinite(header.walkableRadius) || header.walkableRadius <= 0 ||
                    !std::isfinite(header.walkableClimb) || header.walkableClimb < 0)
                    return std::unexpected("invalid tile cache agent parameters");
                const int gridSize = cacheHeader.width * cacheHeader.height;
                std::vector<unsigned char> grids(gridSize * 3);
                NavMeshLayerCompressor compressor;
                int decoded = 0;
                if (dtStatusFailed(compressor.decompress(tile.cacheData.data() + headerSize,
                                                         static_cast<int>(cacheSize - headerSize), grids.data(), static_cast<int>(grids.size()), &decoded)) ||
                    decoded != static_cast<int>(grids.size()))
                    return std::unexpected("invalid tile cache layer grids");
                for (int cell = 0; cell < gridSize; ++cell)
                    if (grids[gridSize + cell] > tile.cacheSurfaceInfos.size())
                        return std::unexpected("invalid tile cache area");
            }
            tiles.push_back(std::move(tile));
        }
        if (in.peek() != std::char_traits<char>::eof())
            return std::unexpected(PathToUTF8(path) + ": unexpected trailing navmesh data");
        return tiles;
    }
}
