#ifndef MESH_CONVERSION_H
#define MESH_CONVERSION_H

#include <render/mesh.hpp>
#include <optional>
#include <string_view>

namespace vke_tools
{
    inline constexpr uint32_t DEFAULT_MESH_LOD_LEVELS = 1;

    template <typename Char>
    std::optional<uint32_t> ParseMeshLodLevels(std::basic_string_view<Char> value)
    {
        if (value.size() != 1 || value[0] < Char('1') || value[0] > Char('4'))
            return std::nullopt;
        return static_cast<uint32_t>(value[0] - Char('0'));
    }

    vke_common::Result<void> WriteMeshWithLods(std::ostream &output, const std::vector<vke_render::MeshInfo> &infos,
                                               std::span<const std::byte> vertices, std::span<const std::byte> indices,
                                               uint32_t lodLevels = DEFAULT_MESH_LOD_LEVELS);
}

#endif
