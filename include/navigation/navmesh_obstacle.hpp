#pragma once
#include <glm/vec3.hpp>
#include <cstdint>

namespace vke_navmesh
{
    using ObstacleHandle = uint64_t;
    enum class ObstacleShape : int32_t
    {
        Box,
        Cylinder,
        OrientedBox
    };

    struct NavObstacle
    {
        ObstacleShape shape = ObstacleShape::Box;
        glm::vec3 center{0};
        glm::vec3 halfExtents{0.5f};
        float yRadians = 0;
    };
}
