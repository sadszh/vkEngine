#pragma once
#include <navigation/navmesh.hpp>
#include <navigation/navmesh_tile_key.hpp>
#include <map>

struct dtNavMeshCreateParams;

namespace vke_navmesh
{
    using NavLinksByTile = std::map<NavTileKey, std::vector<NavOffMeshLink>>;

    struct NavLinkBuildData
    {
        std::vector<float> vertices, radii;
        std::vector<unsigned short> flags;
        std::vector<unsigned char> areas, directions;
        std::vector<unsigned int> ids;

        void Apply(dtNavMeshCreateParams &params, const std::vector<NavOffMeshLink> &links);
    };
}
