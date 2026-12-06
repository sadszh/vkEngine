#include <navigation/navmesh_link_build.hpp>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMesh.h>

namespace vke_navmesh
{
    void NavLinkBuildData::Apply(dtNavMeshCreateParams &params, const std::vector<NavOffMeshLink> &links)
    {
        vertices.clear();
        radii.clear();
        flags.clear();
        areas.clear();
        directions.clear();
        ids.clear();
        for (const auto &link : links)
        {
            for (const auto &p : {link.start, link.end})
                vertices.insert(vertices.end(), {p.x, p.y, p.z});
            radii.push_back(link.radius);
            flags.push_back(link.enabled ? link.surface.flags : 0);
            areas.push_back(link.surface.area);
            directions.push_back(link.bidirectional ? DT_OFFMESH_CON_BIDIR : 0);
            ids.push_back(link.id);
        }
        params.offMeshConCount = static_cast<int>(links.size());
        params.offMeshConVerts = vertices.data();
        params.offMeshConRad = radii.data();
        params.offMeshConFlags = flags.data();
        params.offMeshConAreas = areas.data();
        params.offMeshConDir = directions.data();
        params.offMeshConUserID = ids.data();
    }
}
