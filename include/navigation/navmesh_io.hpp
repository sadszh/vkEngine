#pragma once
#include <navigation/navmesh.hpp>
#include <filesystem>

namespace vke_navmesh
{
    inline constexpr uint32_t NavMeshFileMagic = 0x4E4D4B56; // "VKMN"
    inline constexpr uint32_t NavMeshFileVersion = 5;
    inline constexpr uint32_t MaxNavMeshTileBytes = 64u << 20;

    vke_common::Result<void> WriteNavMeshFile(const std::filesystem::path &path, const std::vector<NavMeshTile> &tiles);
    vke_common::Result<std::vector<NavMeshTile>> ReadNavMeshFile(const std::filesystem::path &path);
}
