#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <navigation/navmesh.hpp>

namespace vke_component
{
    struct NavMeshLinkData
    {
        uint32_t navMeshId = 1;
        vke_navmesh::NavOffMeshLink link;

        NavMeshLinkData() = default;
        NavMeshLinkData(const nlohmann::json &json)
        {
            navMeshId = json.value("navMeshId", 1u);
            link.id = json.value("linkId", 1u);
            for (int i = 0; i < 3; ++i)
            {
                link.start[i] = json["start"][i];
                link.end[i] = json["end"][i];
            }
            link.radius = json.value("radius", 0.5f);
            link.surface.area = json.value("area", uint8_t(0));
            link.surface.flags = json.value("flags", uint16_t(1));
            link.bidirectional = json.value("bidirectional", true);
            link.enabled = json.value("enabled", true);
        }
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            auto result = Object(json).Require({"start", "end"}).Vectors({"start", "end"}, 3).Unsigneds({"navMeshId", "linkId"}, UINT32_MAX).Unsigneds({"area"}, 63).Unsigneds({"flags"}, UINT16_MAX).Numbers({"radius"}).Booleans({"bidirectional", "enabled"}).Result();
            if (!result)
                return result;
            return NavMeshLinkData(json).link.Validate();
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::NavMeshLink.jsonName},
                    {"navMeshId", navMeshId},
                    {"linkId", link.id},
                    {"start", {link.start.x, link.start.y, link.start.z}},
                    {"end", {link.end.x, link.end.y, link.end.z}},
                    {"radius", link.radius},
                    {"area", link.surface.area},
                    {"flags", link.surface.flags},
                    {"bidirectional", link.bidirectional},
                    {"enabled", link.enabled}};
        }
    };

    class NavMeshLink
    {
    public:
        NavMeshLinkData data;
        NavMeshLink(const NavMeshLinkData &data) : data(data) {}
        void FillData(NavMeshLinkData &value) const { value = data; }
        void Unload() {}
    };
}
