#include <tools/texture_conversion.hpp>
#include <common.hpp>
#include <render/mesh.hpp>
#include <tools/mesh_conversion.hpp>
#include <tinygltf/tiny_gltf.h>
#include <nlohmann/json.hpp>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <map>
#include <unordered_set>
#include <cstring>

bool checkScene(const tinygltf::Model &model, const tinygltf::Scene &scene);
vke_common::Result<void> processMeshNode(const tinygltf::Model &model, const tinygltf::Node &node, const std::string &opth, uint32_t lodLevels);
vke_common::Result<void> processMaterial(const tinygltf::Model &model, const tinygltf::Node &node, nlohmann::json &assetLUT, nlohmann::json &textureIndices, const std::filesystem::path &odir);

uint32_t maxMeshID = 2047;
uint32_t maxTextureID = 2047;
uint32_t maxMaterialID = 2047;

std::string gltfName;

vke_common::Result<nlohmann::json> loadJSON(const std::filesystem::path &pth)
{
    nlohmann::json ret;
    std::ifstream ifs(pth, std::ios::in);
    if (!ifs)
        return std::unexpected("Cannot open JSON: " + pth.string());
    ret = nlohmann::json::parse(ifs, nullptr, false);
    if (ret.is_discarded() || ifs.bad())
        return std::unexpected("Cannot read JSON: " + pth.string());
    ifs.close();
    return ret;
}

vke_common::Result<void> saveJSON(const std::filesystem::path &pth, const nlohmann::json &json)
{
    std::ofstream ofs(pth, std::ios::out);
    ofs << json;
    ofs.close();
    if (!ofs)
        return std::unexpected("Cannot write JSON: " + pth.string());
    return {};
}

int main(int argc, char **argv)
{
    bool meshOnly = false;
    uint32_t lodLevels = vke_tools::DEFAULT_MESH_LOD_LEVELS;
    std::vector<const char *> scenePaths;
    for (int i = 3; i < argc; ++i)
    {
        const std::string_view option(argv[i]);
        if (option == "--mesh-only")
            meshOnly = true;
        else if (option == "--lod-levels")
        {
            const auto value = i + 1 < argc ? vke_tools::ParseMeshLodLevels(std::string_view(argv[++i])) : std::nullopt;
            if (!value)
            {
                VKE_LOG_ERROR("--lod-levels requires an integer from 1 to 4, including LOD0")
                return -1;
            }
            lodLevels = *value;
        }
        else if (option.starts_with("--"))
        {
            VKE_LOG_ERROR("Unknown option: {}", option)
            return -1;
        }
        else
            scenePaths.push_back(argv[i]);
    }
    if (argc < 3 || (meshOnly ? !scenePaths.empty() : scenePaths.size() != 2))
    {
        VKE_LOG_ERROR("Usage: gltf_conv <input.glb> <output_dir> <scene.json> <assets.json> [--lod-levels 1..4]\n"
                      "       gltf_conv <input.glb> <output_dir> --mesh-only [--lod-levels 1..4]\n"
                      "LOD levels include LOD0; default: 1; 1 disables simplification")
        return -1;
    }

    std::filesystem::path pth(argv[1]);
    std::filesystem::path odir(argv[2]);
    std::filesystem::path opth = odir / pth.stem();
    opth += std::string(".mesh");
    gltfName = pth.stem().string();

    VKE_LOG_INFO("PTH {} ODIR {}", pth.string(), odir.string())

    tinygltf::Model model;
    tinygltf::TinyGLTF loader;
    std::string err;
    std::string warn;
    if (!loader.LoadBinaryFromFile(&model, &err, &warn, pth.string().c_str()) || model.scenes.empty())
    {
        VKE_LOG_ERROR("Cannot load GLTF: {}", err)
        return EXIT_FAILURE;
    }

    VKE_FATAL_IF(!checkScene(model, model.scenes[0]), "Invalid gltf format!")
    VKE_LOG_INFO("GLTF CHECK OK")

    const tinygltf::Node &node = model.nodes[model.scenes[0].nodes[0]]; // TODO load scene
    if (auto result = processMeshNode(model, node, opth.string(), lodLevels); !result)
    {
        VKE_LOG_ERROR("{}", result.error())
        return EXIT_FAILURE;
    }
    if (meshOnly)
        return 0;

    std::filesystem::path scenePth(scenePaths[0]);
    std::filesystem::path assetPth(scenePaths[1]);

    auto loadedScene = loadJSON(scenePth);
    auto loadedAssets = loadJSON(assetPth);
    if (!loadedScene || !loadedAssets)
    {
        VKE_LOG_ERROR("{}", !loadedScene ? loadedScene.error() : loadedAssets.error())
        return EXIT_FAILURE;
    }
    auto scene = std::move(*loadedScene);
    auto assetLUT = std::move(*loadedAssets);

    for (auto &asset : assetLUT)
    {
        switch (asset["type"].get<int>())
        {
        case 0: // texture
            maxTextureID = std::max(maxTextureID, asset["id"].get<uint32_t>());
            break;
        case 1: // mesh
            maxMeshID = std::max(maxMeshID, asset["id"].get<uint32_t>());
            break;
        case 4: // material
            maxMaterialID = std::max(maxMaterialID, asset["id"].get<uint32_t>());
            break;
        }
    }

    assetLUT.push_back({{"type", 1},
                        {"id", ++maxMeshID},
                        {"name", gltfName},
                        {"path", opth.string()}});

    uint32_t maxID = scene["maxid"];
    auto textureIndices = nlohmann::json::array();

    if (auto result = processMaterial(model, node, assetLUT, textureIndices, odir); !result)
    {
        VKE_LOG_ERROR("{}", result.error())
        return EXIT_FAILURE;
    }

    nlohmann::json gameObject = {
        {"id", maxID},
        {"static", true},
        {"name", gltfName},
        {"parent", 0},
        {"transform",
         {{"pos", nlohmann::json::array({0.0, 0.0, 0.0})},
          {"scl", nlohmann::json::array({1.0, 1.0, 1.0})},
          {"rot", nlohmann::json::array({0.0, 0.0, 0.0, 1.0})}}},
        {"components", nlohmann::json::array({{{"type", "renderableObject"},
                                               {"material", maxMaterialID},
                                               {"mesh", maxMeshID},
                                               {"textureIndices", textureIndices}}})},
        {"children", nlohmann::json::array()}};
    scene["maxid"] = maxID + 1;
    scene["objects"].push_back(gameObject);

    if (auto result = saveJSON(assetPth, assetLUT); !result)
    {
        VKE_LOG_ERROR("{}", result.error())
        return EXIT_FAILURE;
    }
    if (auto result = saveJSON(scenePth, scene); !result)
    {
        VKE_LOG_ERROR("{}", result.error())
        return EXIT_FAILURE;
    }
    return 0;
}

bool checkAttribute(const std::string &&name,
                    const tinygltf::Model &model,
                    const tinygltf::Primitive &prim,
                    const int type, const int ctype)
{
    auto it = prim.attributes.find(name);
    if (it == prim.attributes.end())
        return true;
    VKE_LOG_INFO("CHECK ATTR {}", name)
    const tinygltf::Accessor &accessor = model.accessors[it->second];
    if (accessor.type != type || accessor.componentType != ctype)
        return false;
    return true;
}

bool checkMesh(const tinygltf::Model &model, const tinygltf::Node &node)
{
    if (node.mesh == -1)
        return false;

    auto &mesh = model.meshes[node.mesh];
    for (auto &prim : mesh.primitives)
    {
        if (prim.mode != -1 && prim.mode != TINYGLTF_MODE_TRIANGLES)
            return false;
        if (prim.attributes.size() == 0)
            return false;
        int cnt = model.accessors[prim.attributes.begin()->second].count;
        for (auto &[name, idx] : prim.attributes)
            if (model.accessors[idx].count != cnt)
                return false;

        if (!checkAttribute("NORMAL", model, prim, TINYGLTF_TYPE_VEC3, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("POSITION", model, prim, TINYGLTF_TYPE_VEC3, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("TANGENT", model, prim, TINYGLTF_TYPE_VEC4, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("TEXCOORD_0", model, prim, TINYGLTF_TYPE_VEC2, TINYGLTF_PARAMETER_TYPE_FLOAT))
            return false;

        if (prim.indices == -1)
            return false;
        const tinygltf::Accessor &accessor = model.accessors[prim.indices];
        if (accessor.type != TINYGLTF_TYPE_SCALAR)
            return false;
        if (accessor.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_SHORT &&
            accessor.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_INT)
            return false;
    }
    return true;
}

bool checkSkin(const tinygltf::Model &model, const int meshID)
{
    auto &mesh = model.meshes[meshID];
    VKE_LOG_INFO("CHECK SKIN {} NAME {} PRIM_CNT {}", meshID, mesh.name, mesh.primitives.size())
    for (auto &prim : mesh.primitives)
    {
        if (prim.attributes.size() == 0)
            return false;
        int cnt = model.accessors[prim.attributes.begin()->second].count;
        for (auto &[name, idx] : prim.attributes)
            if (model.accessors[idx].count != cnt)
                return false;

        if (!checkAttribute("NORMAL", model, prim, TINYGLTF_TYPE_VEC3, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("POSITION", model, prim, TINYGLTF_TYPE_VEC3, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("TANGENT", model, prim, TINYGLTF_TYPE_VEC4, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("TEXCOORD_0", model, prim, TINYGLTF_TYPE_VEC2, TINYGLTF_PARAMETER_TYPE_FLOAT) ||
            !checkAttribute("JOINTS_0", model, prim, TINYGLTF_TYPE_VEC4, TINYGLTF_PARAMETER_TYPE_UNSIGNED_BYTE) ||
            !checkAttribute("WEIGHTS_0", model, prim, TINYGLTF_TYPE_VEC4, TINYGLTF_PARAMETER_TYPE_FLOAT))
            return false;

        if (prim.indices == -1)
            return false;
        const tinygltf::Accessor &accessor = model.accessors[prim.indices];
        if (accessor.type != TINYGLTF_TYPE_SCALAR)
            return false;
        if (accessor.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_SHORT &&
            accessor.componentType != TINYGLTF_PARAMETER_TYPE_UNSIGNED_INT)
            return false;
    }
    return true;
}

bool checkSkinNode(const tinygltf::Model &model, const int nodeID, std::unordered_set<int> &visited)
{
    visited.insert(nodeID);
    const tinygltf::Node &node = model.nodes[nodeID];
    VKE_LOG_INFO("CHECK SKIN_NODE ID {} NAME {} MESH {}", nodeID, node.name, node.mesh)
    if (node.mesh == -1 || !checkSkin(model, node.mesh))
        return false;
    auto &skin = model.skins[node.skin];
    for (int jointID : skin.joints)
        visited.insert(jointID);
    return true;
}

bool checkNode(const tinygltf::Model &model, const int nodeID, std::unordered_set<int> &visited)
{
    visited.insert(nodeID);
    const tinygltf::Node &node = model.nodes[nodeID];
    VKE_LOG_INFO("CHECK NODE ID {} NAME {} MESH {} CHILDREN CNT {}", nodeID, node.name, node.mesh, node.children.size())
    if (node.mesh == -1)
    {
        if (node.children.size() == 2 && model.nodes[node.children[0]].skin != -1 && !checkSkinNode(model, node.children[0], visited))
            return false;
    }
    else
    {
        if (!checkMesh(model, node))
            return false;
    }

    for (int child : node.children)
        if (visited.find(child) == visited.end() && !checkNode(model, child, visited))
            return false;
    return true;
}

bool checkScene(const tinygltf::Model &model, const tinygltf::Scene &scene)
{
    VKE_LOG_INFO("CHECK SCENE {} NODE CNT {}", scene.name, scene.nodes.size())
    std::unordered_set<int> visited;
    for (int nodeID : scene.nodes)
        if (visited.find(nodeID) == visited.end() && !checkNode(model, nodeID, visited))
            return false;
    return true;
}

vke_common::Result<void> processMaterial(const tinygltf::Model &model, const tinygltf::Node &node, nlohmann::json &assetLUT, nlohmann::json &textureIndices, const std::filesystem::path &odir)
{
    std::unordered_set<int> materialSet;
    using vke_tools::TexturePurpose;
    std::map<std::pair<int, TexturePurpose>, uint32_t> textureMap;
    auto &mesh = model.meshes[node.mesh];
    for (auto &prim : mesh.primitives)
        materialSet.insert(prim.material);
    bool textureMissing = false;
    for (auto matID : materialSet)
    {
        auto &mat = model.materials[matID];
        const std::pair<int, TexturePurpose> keys[] = {
            {mat.pbrMetallicRoughness.baseColorTexture.index, TexturePurpose::Color},
            {mat.pbrMetallicRoughness.metallicRoughnessTexture.index, TexturePurpose::Data},
            {mat.normalTexture.index, TexturePurpose::Normal}};
        for (const auto &key : keys)
            if (key.first < 0)
                textureMissing = true;
            else
                textureMap.try_emplace(key, 0);
    }

    auto texArr = nlohmann::json::array();
    if (textureMissing)
        texArr.push_back(1);
    uint32_t textureOffset = textureMissing ? 1 : 0;
    for (auto &[key, texAssetID] : textureMap)
    {
        const auto [texID, purpose] = key;
        texAssetID = textureOffset++;
        const auto &image = model.images[model.textures[texID].source];
        const auto oTexPath = odir / (gltfName + "_texture_" + std::to_string(texID) + "_" +
                                      std::to_string(static_cast<int>(purpose)) + ".texture");
        auto source = vke_tools::DecodeTextureSource(image.image, image.width, image.height, image.component, image.bits);
        if (!source)
            return std::unexpected(source.error());
        auto metadata = vke_tools::WriteTexture(std::move(*source), oTexPath, {purpose});
        if (!metadata)
            return std::unexpected(metadata.error());
        auto record = nlohmann::json::object();
        record.update({{"type", 0}, {"id", ++maxTextureID}, {"name", gltfName + "_Tex_" + std::to_string(maxTextureID)}, {"path", vke_common::PathToUTF8(oTexPath)}});
        assetLUT.push_back(std::move(record));
        texArr.push_back(maxTextureID);
    }
    if (textureMissing)
        for (auto purpose : {TexturePurpose::Color, TexturePurpose::Data, TexturePurpose::Normal})
            textureMap[{-1, purpose}] = 0;

    assetLUT.push_back({{"type", 4},
                        {"id", ++maxMaterialID},
                        {"name", gltfName + std::string("_Mat_") + std::to_string(maxMaterialID)},
                        {"path", ""},
                        {"shader", 3},
                        {"textures", texArr},
                        {"bindingInfos", nlohmann::json::array({{{"binding", 0},
                                                                 {"offset", 0},
                                                                 {"cnt", texArr.size()}}})}});

    for (auto &prim : mesh.primitives)
    {
        auto &mat = model.materials[prim.material];
        auto &metallicRoughness = mat.pbrMetallicRoughness;
        auto &baseColorTexture = metallicRoughness.baseColorTexture;
        auto &metallicRoughnessTexture = metallicRoughness.metallicRoughnessTexture;
        auto &normalTexture = mat.normalTexture;

        textureIndices.push_back({textureMap[{baseColorTexture.index, TexturePurpose::Color}],
                                  textureMap[{metallicRoughnessTexture.index, TexturePurpose::Data}],
                                  textureMap[{normalTexture.index, TexturePurpose::Normal}]});
    }
    return {};
}

template <typename T, size_t OSTRIDE>
void copyGLTFBuffer(const tinygltf::Model &model,
                    const uint32_t accessorIdx,
                    vke_render::CPUBuffer<> &obuffer,
                    const size_t offset)
{
    auto &accessor = model.accessors[accessorIdx];
    auto &view = model.bufferViews[accessor.bufferView];
    auto &buffer = model.buffers[view.buffer];
    std::byte *obufferp = obuffer.data + offset;

    const unsigned char *bufferp = buffer.data.data() + view.byteOffset + accessor.byteOffset;
    const uint32_t cnt = accessor.count;
    const uint32_t componentCnt = tinygltf::GetNumComponentsInType((uint32_t)(accessor.type));

    size_t stride = view.byteStride == 0
                        ? tinygltf::GetComponentSizeInBytes((uint32_t)(accessor.componentType)) * componentCnt
                        : view.byteStride;
    for (int i = 0; i < cnt; ++i)
    {
        for (int j = 0; j < componentCnt; ++j)
            *(((T *)obufferp) + j) = *(((T *)bufferp) + j);
        obufferp += OSTRIDE;
        bufferp += stride;
    }
}

void copyAttribute(const tinygltf::Model &model,
                   const tinygltf::Primitive &prim,
                   const std::string &&name,
                   vke_render::CPUBuffer<> &obuffer,
                   const size_t offset)
{
    VKE_LOG_INFO("CPOY ATTR {}", name)
    auto it = prim.attributes.find(name);
    if (it != prim.attributes.end())
        copyGLTFBuffer<float, sizeof(vke_render::Vertex)>(model, it->second, obuffer, offset);
}

vke_common::Result<void> processMeshNode(const tinygltf::Model &model, const tinygltf::Node &node, const std::string &opth, uint32_t lodLevels)
{
    auto &mesh = model.meshes[node.mesh];
    size_t vertexSumSize = 0, indexSumSize = 0;
    std::vector<vke_render::MeshInfo> meshInfos(mesh.primitives.size());
    std::map<uint32_t, uint32_t> indexFirstPrim;
    int i = 0;
    for (auto &prim : mesh.primitives)
    {
        vke_render::MeshInfo &meshInfo = meshInfos[i];
        meshInfo.vertexOffset = vertexSumSize;
        meshInfo.vertexCnt = model.accessors[prim.attributes.begin()->second].count;
        meshInfo.vertexSize = sizeof(vke_render::Vertex) * meshInfo.vertexCnt;
        vertexSumSize += meshInfo.vertexSize;

        auto it = indexFirstPrim.find(prim.indices);

        if (it == indexFirstPrim.end())
        {
            const tinygltf::Accessor &accessor = model.accessors[prim.indices];
            meshInfo.indexCnt = accessor.count;
            meshInfo.indexOffset = indexSumSize;
            meshInfo.indexSize = tinygltf::GetComponentSizeInBytes((uint32_t)(accessor.componentType)) * accessor.count;
            indexSumSize += meshInfo.indexSize;
            indexFirstPrim[prim.indices] = i;
        }
        else
        {
            vke_render::MeshInfo &prevInfo = meshInfos[it->second];
            meshInfo.indexOffset = prevInfo.indexOffset;
            meshInfo.indexSize = prevInfo.indexSize;
            meshInfo.indexCnt = prevInfo.indexCnt;
        }

        VKE_LOG_INFO("VOFF {} VSIZ {} IOFF {} ISIZ {}", meshInfo.vertexOffset, meshInfo.vertexSize, meshInfo.indexOffset, meshInfo.indexSize)
        ++i;
    }

    vke_render::CPUBuffer<> vertices(vertexSumSize);
    vke_render::CPUBuffer<> indices(indexSumSize);
    // Optional attributes absent from the source retain zero values.
    std::memset(vertices.data, 0, vertices.size);

    i = 0;
    for (auto &prim : mesh.primitives)
    {
        VKE_LOG_INFO("DO COPY {}", i)
        vke_render::MeshInfo &meshInfo = meshInfos[i++];
        copyAttribute(model, prim, "POSITION", vertices, meshInfo.vertexOffset);
        copyAttribute(model, prim, "NORMAL", vertices, meshInfo.vertexOffset + 3 * sizeof(float));
        copyAttribute(model, prim, "TANGENT", vertices, meshInfo.vertexOffset + 6 * sizeof(float));
        copyAttribute(model, prim, "TEXCOORD_0", vertices, meshInfo.vertexOffset + 10 * sizeof(float));
        if (i > 1 && meshInfo.indexOffset < meshInfos[i - 2].indexOffset)
            continue;
        VKE_LOG_INFO("COPY INDEX0 {}", meshInfo.indexOffset)
        if (meshInfo.indexSize / meshInfo.indexCnt == 2)
            copyGLTFBuffer<unsigned short, sizeof(unsigned short)>(model, prim.indices, indices, meshInfo.indexOffset);
        else
            copyGLTFBuffer<unsigned int, sizeof(unsigned int)>(model, prim.indices, indices, meshInfo.indexOffset);
        VKE_LOG_INFO("COPY INDEX1 {}", meshInfo.indexOffset)
    }

    for (auto &info : meshInfos)
        VKE_LOG_INFO("VO {} VS {} IO {} IS {} IC {}", info.vertexOffset, info.vertexSize, info.indexOffset, info.indexSize, info.indexCnt)

    std::ofstream outFile(opth, std::ios::binary);
    auto result = vke_tools::WriteMeshWithLods(outFile, meshInfos, {vertices.data, vertices.size}, {indices.data, indices.size}, lodLevels);
    outFile.close();
    if (!result)
        return result;
    if (!outFile)
        return std::unexpected("Cannot close mesh file: " + opth);
    return {};
}
