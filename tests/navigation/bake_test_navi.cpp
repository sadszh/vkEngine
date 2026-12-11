#include <navigation/navmesh_bake.hpp>
#include <navigation/navmesh_io.hpp>
#include <navigation/navmesh_manager.hpp>
#include <component/navmesh_link.hpp>
#include <fstream>
#include <iostream>
#include <cstdlib>
#include <glm/geometric.hpp>

using namespace vke_navmesh;
using nlohmann::json;

namespace
{
    void require(bool condition, const std::string &message)
    {
        if (!condition)
        {
            std::cerr << message << '\n';
            std::exit(1);
        }
    }
    template <class T>
    T take(vke_common::Result<T> result)
    {
        require(bool(result), result ? "" : result.error());
        return std::move(*result);
    }
    void check(vke_common::Result<void> result)
    {
        require(bool(result), result ? "" : result.error());
    }
    glm::vec3 vector(const json &value) { return {value[0], value[1], value[2]}; }
    json read(const char *path)
    {
        std::ifstream input(path);
        require(bool(input), std::string("Cannot open ") + path);
        return json::parse(input);
    }
    float length(const NavPath &path)
    {
        float result = 0;
        for (size_t i = 1; i < path.points.size(); ++i)
            result += glm::length(path.points[i] - path.points[i - 1]);
        return result;
    }
    // This fixture uses axis-aligned unit cubes, matching builtin mesh 2's [-1,1] bounds.
    void appendCube(NavMeshGeometry &geometry, glm::vec3 position, glm::vec3 scale, NavSurfaceInfo surface)
    {
        for (int axis = 0; axis < 3; ++axis)
            for (float sign : {-1.0f, 1.0f})
            {
                glm::vec3 normal(0), u(0), v(0);
                normal[axis] = sign;
                u[(axis + 1) % 3] = 1;
                v[(axis + 2) % 3] = sign;
                const glm::vec3 corners[] = {normal - u - v, normal + u - v, normal + u + v, normal - u + v};
                for (int i : {0, 1, 2, 0, 2, 3})
                    geometry.triangles.push_back(position + corners[i] * scale);
                geometry.surfaceInfos.insert(geometry.surfaceInfos.end(), 2, surface);
            }
    }
}

int main()
{
    vke_common::Logger::Init(vke_common::LoggerOutput::Console);
    const auto scene = read("tests/scene/test_navi_scene.json");
    const auto assets = read("tests/scene/test_navi_desc.json");
    NavAgentConfig agent;
    NavMeshBuildSettings settings;
    for (const auto &asset : assets)
    {
        if (asset["type"] == 10)
            agent = NavAgentConfig(asset);
        if (asset["type"] == 11)
            settings = NavMeshBuildSettings(asset["settings"]);
    }
    NavMeshGeometry geometry;
    NavObstacle obstacle;
    for (const auto &object : scene["objects"])
    {
        const auto position = vector(object["transform"]["pos"]);
        const auto scale = vector(object["transform"]["scl"]);
        NavSurfaceInfo surface;
        bool cube = false, isObstacle = false;
        for (const auto &component : object["components"])
        {
            const auto type = component["type"];
            if (type == "navMeshSurface")
                surface = {component["area"], component["flags"]};
            if (type == "renderableObject")
            {
                require(component["mesh"] == 2, "Fixture baker supports cube mesh 2 only");
                cube = true;
            }
            if (type == "navMeshLink")
            {
                check(vke_component::NavMeshLinkData::ValidateJSON(component));
                auto link = vke_component::NavMeshLinkData(component).link;
                link.start = position + link.start * scale;
                link.end = position + link.end * scale;
                geometry.links.push_back(link);
            }
            if (type == "navMeshObstacle")
            {
                isObstacle = true;
                obstacle.center = position + vector(component["center"]) * scale;
                obstacle.halfExtents = vector(component["halfExtents"]) * scale;
            }
        }
        if (cube && object["static"] == true && !isObstacle)
        {
            require(object["parent"] == 0 && object["transform"]["rot"] == json::array({0, 0, 0, 1}),
                    "Fixture baker requires unparented, axis-aligned floor cubes");
            appendCube(geometry, position, scale, surface);
        }
    }
    auto tiles = take(BuildNavMeshTiles(geometry, settings, agent, true));
    auto *manager = NavMeshManager::Init();
    check(manager->Register(NavMeshTilesData(2010, 7, 2001, settings, tiles)));
    const glm::vec3 extent(.75f, 2, .75f);
    auto find = [&](glm::vec3 start, glm::vec3 end, const dtQueryFilter &filter = dtQueryFilter{})
    { return take(manager->FindPath(7, start, end, extent, filter)); };
    auto basic = find({-15, 0, 8}, {5, 0, 8});
    require(basic.status == PathStatus::Complete && basic.traversals.empty(), "Ground route must complete");
    auto handle = take(manager->AddObstacle(7, obstacle));
    auto blocked = find({-15, 0, 8}, {5, 0, 8});
    require(blocked.status == PathStatus::Complete && length(blocked) > length(basic) + .1f, "Obstacle must produce a detour");
    check(manager->RemoveObstacle(7, handle));
    require(std::abs(length(find({-15, 0, 8}, {5, 0, 8})) - length(basic)) < .1f, "Obstacle removal must restore the direct route");
    dtQueryFilter costly;
    costly.setAreaCost(1, 6);
    auto cheapPath = find({-15, 0, 0}, {5, 0, 0});
    auto costlyPath = find({-15, 0, 0}, {5, 0, 0}, costly);
    require(costlyPath.status == PathStatus::Complete && length(costlyPath) > length(cheapPath) + .5f, "Amber cost must change the route");
    dtQueryFilter restricted;
    restricted.setExcludeFlags(2);
    auto openPath = find({-15, 0, 5}, {5, 0, 5});
    auto restrictedPath = find({-15, 0, 5}, {5, 0, 5}, restricted);
    require(restrictedPath.status == PathStatus::Complete && length(restrictedPath) > length(openPath) + .5f, "Purple flags must change the route");
    auto jump = find({4, 0, 0}, {17, 0, 0});
    require(jump.status == PathStatus::Complete && jump.traversals.size() == 1 && jump.traversals[0].linkId == 701, "Island must require link 701");
    auto reverse = find({17, 0, 0}, {4, 0, 0});
    require(reverse.status == PathStatus::Complete && reverse.traversals.size() == 1, "Link must support return travel");
    auto crossing = reverse.traversals[0];
    require(reverse.points[crossing.entryPointIndex].x > reverse.points[crossing.exitPointIndex].x, "Reverse endpoints must be ordered by travel");
    restricted.setExcludeFlags(4);
    require(find({4, 0, 0}, {17, 0, 0}, restricted).status == PathStatus::Partial, "Link flags must prevent crossing");
    check(manager->SetLinkEnabled(7, 701, false));
    handle = take(manager->AddObstacle(7, obstacle));
    check(manager->RemoveObstacle(7, handle));
    auto disconnected = find({4, 0, 0}, {17, 0, 0});
    require(disconnected.status == PathStatus::Partial && disconnected.traversals.empty(), "Disabled link must survive obstacle rebuilding");
    check(manager->SetLinkEnabled(7, 701, true));
    require(find({4, 0, 0}, {17, 0, 0}).status == PathStatus::Complete, "Link must reconnect");
    NavRaycast hit;
    require(take(manager->Raycast(7, {4, 0, 0}, {17, 0, 0}, extent, hit)) && hit.blocked, "Raycast must stop at the gap");
    const char *path = "tests/navigation/test_navi.navmesh";
    check(WriteNavMeshFile(path, tiles));
    {
        const char *legacyPath = "out/navitest/unsupported.navmesh";
        std::ofstream legacy(legacyPath, std::ios::binary);
        const uint32_t header[] = {NavMeshFileMagic, 4, 1};
        legacy.write(reinterpret_cast<const char *>(header), sizeof(header));
        legacy.close();
        auto result = ReadNavMeshFile(legacyPath);
        std::filesystem::remove(legacyPath);
        require(!result && result.error().find("unsupported navmesh version 4") != std::string::npos,
                "Reader must reject v4 files");
    }
    auto loaded = take(ReadNavMeshFile(path));
    manager->Clear();
    check(manager->Register(NavMeshTilesData(2010, 7, 2001, settings, loaded)));
    require(find({4, 0, 0}, {17, 0, 0}).traversals.size() == 1, "Serialized link must load");
    std::cout << "PASS: ground, obstacle rebuild, area cost, flags, bidirectional off-mesh, link toggle, raycast, serialization, v4 rejection\n"
              << "Saved " << tiles.size() << " tiles to " << path << '\n';
    NavMeshManager::Dispose();
    vke_common::Logger::Dispose();
}
