#include <tools/mesh_conversion.hpp>
#include <meshoptimizer/meshoptimizer.h>
#include <array>
#include <cstring>

namespace vke_tools
{
    vke_common::Result<void> WriteMeshWithLods(std::ostream &output, const std::vector<vke_render::MeshInfo> &infos,
                                               std::span<const std::byte> vertices, std::span<const std::byte> indices, uint32_t lodLevels)
    {
        using namespace vke_render;
        if (lodLevels < 1 || lodLevels > 4)
            return std::unexpected("LOD levels must be between 1 and 4");
        std::vector<MeshInfo> baseInfos = infos;
        std::vector<uint32_t> combinedIndices;
        for (auto &info : baseInfos)
        {
            if (info.vertexCnt == 0 || info.indexCnt == 0 || info.indexCnt % 3 != 0 ||
                info.vertexSize != info.vertexCnt * sizeof(Vertex) ||
                info.vertexOffset > vertices.size() || info.vertexSize > vertices.size() - info.vertexOffset ||
                info.indexOffset > indices.size() || info.indexSize > indices.size() - info.indexOffset ||
                (info.indexSize != info.indexCnt * 2 && info.indexSize != info.indexCnt * 4))
                return std::unexpected("LOD generation requires indexed static triangles");
            const size_t start = combinedIndices.size();
            const size_t stride = info.getIndexUnitSize();
            combinedIndices.resize(start + info.indexCnt);
            for (size_t i = 0; i < info.indexCnt; ++i)
            {
                uint32_t index = 0;
                std::memcpy(&index, indices.data() + info.indexOffset + i * stride, stride);
                if (index >= info.vertexCnt)
                    return std::unexpected("Mesh index exceeds primitive vertices");
                combinedIndices[start + i] = index;
            }
            info.indexOffset = start * sizeof(uint32_t);
            info.indexSize = info.indexCnt * sizeof(uint32_t);
        }

        const std::array<float, 3> lodSwitchThresholds{0.3f, 0.1f, 0.03f};
        const std::array<float, 3> errors{0.005f, 0.01f, 0.02f};
        std::vector<MeshLod> lods;
        size_t previousCount = combinedIndices.size();
        for (size_t level = 0; level + 1 < lodLevels; ++level)
        {
            MeshLod lod{lodSwitchThresholds[level], baseInfos};
            std::vector<uint32_t> levelIndices;
            for (size_t primitive = 0; primitive < baseInfos.size(); ++primitive)
            {
                const auto &base = baseInfos[primitive];
                auto &info = lod.infos[primitive];
                std::vector<uint32_t> simplified(base.indexCnt);
                const size_t targetCount = std::max(size_t(3), (base.indexCnt / (size_t(1) << (level + 1))) / 3 * 3);
                // Preserve open boundaries, including boundaries between material primitives.
                const size_t count = meshopt_simplify(simplified.data(),
                                                      combinedIndices.data() + base.indexOffset / sizeof(uint32_t), base.indexCnt,
                                                      reinterpret_cast<const float *>(vertices.data() + base.vertexOffset), base.vertexCnt, sizeof(Vertex),
                                                      targetCount, errors[level], meshopt_SimplifyLockBorder);
                // A more distant level never increases a primitive's triangle count.
                const auto &previous = lods.empty() ? base : lods.back().infos[primitive];
                if (count == 0 || count >= previous.indexCnt)
                {
                    info = previous;
                    continue;
                }
                simplified.resize(count);
                meshopt_optimizeVertexCache(simplified.data(), simplified.data(), count, base.vertexCnt);
                info.indexOffset = (combinedIndices.size() + levelIndices.size()) * sizeof(uint32_t);
                info.indexCnt = count;
                info.indexSize = count * sizeof(uint32_t);
                levelIndices.insert(levelIndices.end(), simplified.begin(), simplified.end());
            }
            size_t count = 0;
            for (const auto &info : lod.infos)
                count += info.indexCnt;
            if (count >= previousCount)
                continue;
            previousCount = count;
            combinedIndices.insert(combinedIndices.end(), levelIndices.begin(), levelIndices.end());
            lods.push_back(std::move(lod));
        }

        CPUBuffer<> vertexBuffer(vertices.size());
        CPUBuffer<> indexBuffer(combinedIndices.size() * sizeof(uint32_t));
        std::memcpy(vertexBuffer.data, vertices.data(), vertices.size());
        std::memcpy(indexBuffer.data, combinedIndices.data(), indexBuffer.size);
        Mesh::MeshDataToBinary(output, baseInfos, vertexBuffer, indexBuffer, lods);
        if (!output)
            return std::unexpected("Cannot write mesh data");
        VKE_LOG_INFO("Mesh LODs: {} (including LOD0)", lods.size() + 1)
        return {};
    }
}
