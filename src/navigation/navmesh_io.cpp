#include <navigation/navmesh_io.hpp>
#include <navigation/navmesh_tile_cache.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <binary_io.hpp>
#include <DetourNavMesh.h>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <cstring>
#include <fstream>
#include <system_error>
#include <unordered_set>

namespace vke_navmesh
{
    using vke_common::PathToUTF8;
    using vke_common::ReadBytes;
    using vke_common::Result;
    using vke_common::WriteBytes;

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
        std::ofstream out(temporary, std::ios::out | std::ios::binary | std::ios::noreplace);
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
        std::string error;
        if (!written || out.fail())
            error = PathToUTF8(temporary) + ": failed to write navmesh file";
        else
        {
            std::error_code renameError;
            std::filesystem::rename(temporary, path, renameError);
            if (!renameError)
                return {};
            error = PathToUTF8(path) + ": replace navmesh file: " + renameError.message();
        }
        std::error_code removeError;
        std::filesystem::remove(temporary, removeError);
        if (removeError)
            error += "; remove temporary navmesh file: " + removeError.message();
        return std::unexpected(std::move(error));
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
