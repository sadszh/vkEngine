#ifndef ANIMATION_EVENTS_H
#define ANIMATION_EVENTS_H

#include <common.hpp>
#include <json_validation.hpp>
#include <ds/id_allocator.hpp>
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace vke_anim
{
    struct AnimationEventMarker
    {
        uint64_t id;
        float timeRatio;
        std::string name;
    };

    class AnimationEventTrack
    {
    public:
        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            if (!json.is_array())
                return std::unexpected("events must be an array");
            for (const auto &event : json)
            {
                auto result = vke_common::json_validation::Object(event).Require({"timeRatio", "name"}).Numbers({"timeRatio"}).Strings({"name"}).Result();
                if (!result)
                    return result;
                if (!validMarker(event["timeRatio"].get<float>(), event["name"].get<std::string>()))
                    return std::unexpected("event requires a finite timeRatio in [0, 1] and a nonempty name");
            }
            return {};
        }

        AnimationEventTrack() = default;
        // Requires ValidateJSON at the input boundary.
        explicit AnimationEventTrack(const nlohmann::json &json)
        {
            for (const auto &event : json)
                markers.push_back({idAllocator.Alloc(), event["timeRatio"].get<float>(), event["name"].get<std::string>()});
            sortMarkers();
        }

        vke_common::Result<uint64_t> Add(float ratio, std::string name)
        {
            if (!validMarker(ratio, name))
                return std::unexpected("event requires a finite timeRatio in [0, 1] and a nonempty name");
            const auto id = idAllocator.Alloc();
            markers.push_back({id, ratio, std::move(name)});
            sortMarkers();
            return id;
        }

        vke_common::Result<void> Update(uint64_t id, float ratio, std::string name)
        {
            if (!validMarker(ratio, name))
                return std::unexpected("event requires a finite timeRatio in [0, 1] and a nonempty name");
            auto found = std::find_if(markers.begin(), markers.end(), [id](const auto &m)
                                      { return m.id == id; });
            if (found == markers.end())
                return std::unexpected("unknown animation event ID");
            found->timeRatio = ratio;
            found->name = std::move(name);
            sortMarkers();
            return {};
        }

        bool Remove(uint64_t id)
        {
            return std::erase_if(markers, [id](const auto &m)
                                 { return m.id == id; }) != 0;
        }

        void Clear() { markers.clear(); }
        std::span<const AnimationEventMarker> GetMarkers() const { return markers; }

        nlohmann::json ToJSON() const
        {
            auto json = nlohmann::json::array();
            for (const auto &marker : markers)
                json.push_back({{"timeRatio", marker.timeRatio}, {"name", marker.name}});
            return json;
        }

        template <typename Emit>
        void Collect(double from, double to, bool loop, Emit emit) const
        {
            if (markers.empty() || from == to)
                return;
            const bool forward = to > from;
            const double low = std::min(from, to), high = std::max(from, to);
            const double first = loop ? std::floor(low) - 1.0 : 0.0;
            const double last = loop ? std::floor(high) : 0.0;
            auto collectCycle = [&](double cycle)
            {
                auto begin = std::lower_bound(markers.begin(), markers.end(), low - cycle,
                                              [](const auto &m, double t)
                                              { return m.timeRatio < t; });
                auto end = std::upper_bound(begin, markers.end(), high - cycle,
                                            [](double t, const auto &m)
                                            { return t < m.timeRatio; });
                auto send = [&](const auto &m)
                {
                    const double time = cycle + m.timeRatio;
                    if (forward ? time > from && time <= to : time >= to && time < from)
                        emit(m, (time - from) / (to - from));
                };
                if (forward)
                    for (auto it = begin; it != end; ++it)
                        send(*it);
                else
                    while (end != begin)
                    {
                        auto group = end - 1;
                        while (group != begin && (group - 1)->timeRatio == (end - 1)->timeRatio)
                            --group;
                        for (auto it = group; it != end; ++it)
                            send(*it);
                        end = group;
                    }
            };
            if (forward)
                for (double cycle = first; cycle <= last; cycle += 1.0)
                    collectCycle(cycle);
            else
                for (double cycle = last; cycle >= first; cycle -= 1.0)
                    collectCycle(cycle);
        }

        static bool ReachedEnd(double from, double to, bool loop)
        {
            return !loop && ((from < 1.0 && to >= 1.0) || (from > 0.0 && to <= 0.0));
        }

    private:
        static bool validMarker(float ratio, const std::string &name)
        {
            return std::isfinite(ratio) && ratio >= 0.0f && ratio <= 1.0f && !name.empty();
        }
        void sortMarkers()
        {
            std::sort(markers.begin(), markers.end(), [](const auto &a, const auto &b)
                      { return a.timeRatio == b.timeRatio ? a.id < b.id : a.timeRatio < b.timeRatio; });
        }
        std::vector<AnimationEventMarker> markers;
        vke_ds::NaiveIDAllocator<uint64_t> idAllocator{1};
    };
}

#endif
