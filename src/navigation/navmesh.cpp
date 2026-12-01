#include <navigation/navmesh.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <binary_io.hpp>
#include <logger.hpp>
#include <Recast.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMesh.h>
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
            minX < INT32_MIN || minY < INT32_MIN || maxX >= INT32_MAX || maxY >= INT32_MAX ||
            (maxX - minX) * (maxY - minY) > MaxNavMeshTiles)
            return std::unexpected("navmesh grid exceeds supported bounds");
        const int firstX = static_cast<int>(minX), firstY = static_cast<int>(minY);
        const int tileCountX = static_cast<int>(maxX - minX), tileCountY = static_cast<int>(maxY - minY);
        const int tileSize = settings.tileSize;
        if (double(tileCountX) * tileCountY * tileSize * tileSize > (1 << 24))
            return std::unexpected("navmesh build area exceeds supported cell count");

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

        std::unique_ptr<NavMeshTileCache> tileCache;
        std::unique_ptr<dtNavMesh, decltype(&dtFreeNavMesh)> cacheMesh(nullptr, dtFreeNavMesh);
        if (updatable)
        {
            tileCache = std::make_unique<NavMeshTileCache>();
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
        for (int tileY = 0; tileY < tileCountY; ++tileY)
        {
            for (int tileX = 0; tileX < tileCountX; ++tileX)
            {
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
        }

        if (tiles.empty())
            return std::unexpected("navmesh region contains no walkable surface");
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
            if (tile.data.empty() || tile.data.size() > MaxNavMeshTileBytes || tile.cacheData.size() > MaxNavMeshTileBytes)
                return std::unexpected(PathToUTF8(path) + ": invalid navmesh tile size");
            if (tile.cacheSurfaceInfos.size() > 63 || tile.cacheData.empty() != tile.cacheSurfaceInfos.empty())
                return std::unexpected("invalid tile cache surface table");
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
            if (layer < 0 || dataSize == 0 || dataSize > MaxNavMeshTileBytes || cacheSize > MaxNavMeshTileBytes)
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
                header.offMeshConCount != 0 || header.detailMeshCount != header.polyCount)
                return std::unexpected("invalid Detour tile header");
            auto aligned = [](uint64_t bytes)
            { return (bytes + 3) & ~uint64_t(3); };
            const uint64_t size = aligned(sizeof(header)) + aligned(uint64_t(header.vertCount) * 3 * sizeof(float)) +
                                  aligned(uint64_t(header.polyCount) * sizeof(dtPoly)) + aligned(uint64_t(header.maxLinkCount) * sizeof(dtLink)) +
                                  aligned(uint64_t(header.detailMeshCount) * sizeof(dtPolyDetail)) + aligned(uint64_t(header.detailVertCount) * 3 * sizeof(float)) +
                                  aligned(uint64_t(header.detailTriCount) * 4) + aligned(uint64_t(header.bvNodeCount) * sizeof(dtBVNode));
            if (size != tile.data.size())
                return std::unexpected("invalid Detour tile data size");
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
