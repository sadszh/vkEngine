#pragma once

#include <json_validation.hpp>
#include <glm/glm.hpp>
#include <cmath>
#include <string>
#include <unordered_set>

namespace vke_anim
{
    enum class SkeletonIKType
    {
        TwoBone,
        Aim
    };

    struct SkeletonIKDefinition
    {
        std::string name;
        SkeletonIKType type = SkeletonIKType::TwoBone;
        std::string start, middle, end;
        glm::vec3 axis{0, 0, 1}, forward{1, 0, 0}, up{0, 1, 0}, offset{0};

        static glm::vec3 ReadVector(const nlohmann::json &json, const char *key, glm::vec3 fallback)
        {
            if (!json.contains(key))
                return fallback;
            const auto &v = json[key];
            return {v[0].get<float>(), v[1].get<float>(), v[2].get<float>()};
        }

        SkeletonIKDefinition() = default;
        explicit SkeletonIKDefinition(const nlohmann::json &json)
            : name(json["name"]), type(json["type"] == "aim" ? SkeletonIKType::Aim : SkeletonIKType::TwoBone),
              start(json["start"]), middle(json.value("middle", "")), end(json.value("end", "")),
              axis(ReadVector(json, "midAxis", {0, 0, 1})), forward(ReadVector(json, "forward", {1, 0, 0})),
              up(ReadVector(json, "up", {0, 1, 0})), offset(ReadVector(json, "offset", {0, 0, 0})) {}

        nlohmann::json ToJSON() const
        {
            nlohmann::json json = {{"name", name}, {"type", type == SkeletonIKType::Aim ? "aim" : "twoBone"}, {"start", start}};
            if (type == SkeletonIKType::TwoBone)
            {
                json["middle"] = middle;
                json["end"] = end;
                json["midAxis"] = {axis.x, axis.y, axis.z};
            }
            else
            {
                json["forward"] = {forward.x, forward.y, forward.z};
                json["up"] = {up.x, up.y, up.z};
                json["offset"] = {offset.x, offset.y, offset.z};
            }
            return json;
        }

        static vke_common::Result<void> ValidateList(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            if (!json.is_array())
                return std::unexpected("ik must be an array");
            std::unordered_set<std::string> names;
            for (const auto &entry : json)
            {
                auto valid = Object(entry).Require({"name", "type", "start"}).Strings({"name", "type", "start", "middle", "end"}).Vectors({"midAxis", "forward", "up", "offset"}, 3).Result();
                if (!valid)
                    return valid;
                const std::string name = entry["name"];
                if (name.empty() || !names.insert(name).second || entry["start"] == "")
                    return std::unexpected("IK names must be nonempty and unique; start must be nonempty");
                const std::string type = entry["type"];
                if (type != "aim" && type != "twoBone")
                    return std::unexpected("invalid IK type");
                if (type == "twoBone" && (entry.value("middle", "").empty() || entry.value("end", "").empty()))
                    return std::unexpected("twoBone requires middle and end");
                const SkeletonIKDefinition def(entry);
                auto unit = [](glm::vec3 v)
                { return std::isfinite(glm::dot(v, v)) && std::abs(glm::dot(v, v) - 1.0f) < 1e-4f; };
                if ((def.type == SkeletonIKType::TwoBone && !unit(def.axis)) ||
                    (def.type == SkeletonIKType::Aim && (!unit(def.forward) || !unit(def.up) || glm::length(glm::cross(def.forward, def.up)) < 1e-4f)))
                    return std::unexpected("IK axes must be unit vectors; aim forward and up must not be parallel");
            }
            return {};
        }
    };

    struct SkeletonIKBinding
    {
        SkeletonIKDefinition definition;
        int start, middle = -1, end = -1;
    };

    struct SkeletonIKSettings
    {
        glm::vec3 target{0}, poleDirection{0, 1, 0};
        float weight = 0.0f, soften = 1.0f, twist = 0.0f;

        bool Valid() const
        {
            return std::isfinite(target.x) && std::isfinite(target.y) && std::isfinite(target.z) &&
                   std::isfinite(glm::dot(poleDirection, poleDirection)) && glm::dot(poleDirection, poleDirection) > 1e-12f &&
                   std::isfinite(weight) && weight >= 0 && weight <= 1 &&
                   std::isfinite(soften) && soften >= 0 && soften <= 1 && std::isfinite(twist);
        }
    };
}
