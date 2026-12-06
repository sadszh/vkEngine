#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <navigation/navmesh.hpp>

namespace vke_component
{
    struct NavMeshSurfaceData
    {
        uint8_t area = 0;
        uint16_t flags = 1;

        NavMeshSurfaceData() = default;
        NavMeshSurfaceData(const nlohmann::json &json)
            : area(json.value("area", uint8_t(0))), flags(json.value("flags", uint16_t(1))) {}

        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            return Object(json).Unsigneds({"area"}, 63).Unsigneds({"flags"}, UINT16_MAX).Result();
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::NavMeshSurface.jsonName}, {"area", area}, {"flags", flags}};
        }
    };

    class NavMeshSurface
    {
    public:
        uint8_t area = 0;
        uint16_t flags = 1;

        NavMeshSurface(const NavMeshSurfaceData &data) : area(data.area), flags(data.flags) {}
        void FillData(NavMeshSurfaceData &data) const
        {
            data.area = area;
            data.flags = flags;
        }
        void Unload() {}
    };
}
