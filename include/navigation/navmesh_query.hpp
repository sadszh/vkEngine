#pragma once
#include <glm/vec3.hpp>
#include <cstdint>
#include <vector>

namespace vke_navmesh
{
    enum class PathStatus : int32_t
    {
        NoPath,
        Complete,
        Partial
    };
    struct NavLinkTraversal
    {
        uint32_t linkId;
        uint32_t entryPointIndex;
        uint32_t exitPointIndex;
    };
    struct NavPath
    {
        PathStatus status = PathStatus::NoPath;
        std::vector<glm::vec3> points;
        std::vector<NavLinkTraversal> traversals;
    };
    struct NavRaycast
    {
        bool blocked = false;
        glm::vec3 position{0};
        glm::vec3 normal{0};
    };
}
