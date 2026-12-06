#include <navigation/navmesh.hpp>
#include <cmath>

namespace vke_navmesh
{
    vke_common::Result<void> NavOffMeshLink::Validate() const
    {
        if (!id || !std::isfinite(radius) || radius <= 0 || surface.area >= 64)
            return std::unexpected("link requires a nonzero ID, positive finite radius and area in [0, 63]");
        for (int i = 0; i < 3; ++i)
            if (!std::isfinite(start[i]) || !std::isfinite(end[i]))
                return std::unexpected("link endpoints must be finite");
        return {};
    }
}
