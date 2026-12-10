#pragma once

#include <component/transform.hpp>
#include <string>
#include <unordered_set>
#include <vector>

namespace vke_anim
{
    struct SkeletonSocketData
    {
        std::string name;
        std::string bone;
        vke_common::TransformData transform;

        SkeletonSocketData() = default;
        SkeletonSocketData(const nlohmann::json &json)
            : name(json["name"]), bone(json["bone"]), transform(json["transform"]) {}

        nlohmann::json ToJSON() const
        {
            return {{"name", name}, {"bone", bone}, {"transform", transform.ToJSON()}};
        }

        static vke_common::Result<void> ValidateList(const nlohmann::json &json)
        {
            if (!json.is_array())
                return std::unexpected("sockets must be an array");
            std::unordered_set<std::string> names;
            for (const auto &socket : json)
            {
                auto valid = vke_common::json_validation::Object(socket).Require({"name", "bone", "transform"}).Strings({"name", "bone"}).Result();
                if (!valid)
                    return valid;
                const auto name = socket["name"].get<std::string>();
                if (name.empty() || socket["bone"].get_ref<const std::string &>().empty())
                    return std::unexpected("socket name and bone must be nonempty");
                if (!names.insert(name).second)
                    return std::unexpected("duplicate socket name: " + name);
                if (auto result = vke_common::TransformData::ValidateJSON(socket["transform"]); !result)
                    return std::unexpected("socket " + name + ": " + result.error());
            }
            return {};
        }
    };

    struct SkeletonSocket
    {
        std::string name;
        int joint;
        glm::mat4 offset;
    };
}
