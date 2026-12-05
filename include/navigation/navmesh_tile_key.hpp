#pragma once
#include <compare>
#include <cstdint>

namespace vke_navmesh
{
    class NavTileKey
    {
    public:
        static constexpr int MinCoordinate = -(1 << 28);
        static constexpr int MaxCoordinate = (1 << 28) - 1;
        static constexpr int MaxLayer = 63;

        static constexpr bool IsValid(int x, int y, int layer)
        {
            return x >= MinCoordinate && x <= MaxCoordinate &&
                   y >= MinCoordinate && y <= MaxCoordinate && layer >= 0 && layer <= MaxLayer;
        }

        constexpr NavTileKey(int x = 0, int y = 0, int layer = 0)
            : value((uint64_t(x - MinCoordinate) << 35) |
                    (uint64_t(y - MinCoordinate) << 6) | uint64_t(layer)) {}

        constexpr int X() const { return int(value >> 35) + MinCoordinate; }
        constexpr int Y() const { return int((value >> 6) & ((uint64_t(1) << 29) - 1)) + MinCoordinate; }
        constexpr int Layer() const { return int(value & MaxLayer); }
        auto operator<=>(const NavTileKey &) const = default;

    private:
        uint64_t value; // x: 29 bits, y: 29 bits, layer: 6 bits, from most to least significant.
    };
}
