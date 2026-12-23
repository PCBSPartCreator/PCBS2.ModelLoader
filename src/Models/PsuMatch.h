#pragma once
#include "model.h"
#include <algorithm>
#include <array>
#include <set>
#include <tuple>

namespace PsuMatch
{
    using Point = std::array<float, 3>;
    struct Socket { std::string name; Point point; };
    inline bool Generic(const std::string& name)
    {
        return name.rfind("Connectors/Connector_", 0) == 0;
    }

    // The game's IDs of 8-pin sockets in the order MB_8Pin, 8Pin (1), 8Pin (2) ...
    inline const std::array<const char*, 11> EIGHTS = { "116","117","118","119","120","121","127","128","129","130","004" };

    inline bool IsEight(const std::string& name)
    {
        return name == "Connectors/MB_8Pin" || name.rfind("Connectors/8Pin (", 0) == 0;
    }

    struct Extra { std::string name, id; };

    // Sockets the model has and the base part lacks, each with an ID the game knows and the base part leaves free.
    inline std::vector<Extra> Missing(const std::vector<Socket>& targets, const std::vector<ConnectorDef>& sources, std::set<std::string> ids)
    {
        // Fixed cables only use drive IDs up to 125, so the ones above come first.
        static const std::array<const char*, 6> drives = { "131","132","125","124","123","122" };
        std::set<std::string> names;
        for (const auto& t : targets) names.insert(t.name);
        std::vector<Extra> result;
        auto take = [&](const std::string& name, const auto& pool)
        {
            for (const char* id : pool)
                if (ids.insert(id).second) { result.push_back({ name, id }); return; }
        };
        for (const auto& s : sources)
        {
            const bool eight = IsEight(s.name);
            if ((!eight && s.name.rfind("Connectors/6Pin (", 0) != 0) || !names.insert(s.name).second) continue;
            if (eight) take(s.name, EIGHTS); else take(s.name, drives);
        }
        return result;
    }

    // Reserve named sockets before using distance for numbered terminals.
    inline std::vector<int> Match(const std::vector<Socket>& targets,
                                  const std::vector<ConnectorDef>& sources, const float* shift)
    {
        std::vector<int> result(targets.size(), -1);
        std::vector<bool> used(sources.size());
        std::vector<std::tuple<bool,float,size_t,size_t>> candidates;
        if (targets.size() > 128 || sources.size() > 128) return result;
        for (size_t t = 0; t < targets.size(); ++t)
        for (size_t s = 0; s < sources.size(); ++s)
        {
            const auto& src = sources[s];
            const auto& dst = targets[t];
            bool generic = Generic(src.name);
            if (generic ? dst.name.rfind("Connectors/",0) != 0 : src.name != dst.name) continue;
            const float* point = src.hasContact ? src.contact : src.position;
            float cost = 0;
            for (int k = 0; k < 3; ++k)
            {
                float d = dst.point[k] - (point[k] + shift[k]);
                cost += d*d;
            }
            if (!std::isfinite(cost) || (generic && cost > .25f*.25f)) continue;
            candidates.emplace_back(generic,cost,t,s);
        }
        std::sort(candidates.begin(), candidates.end());
        for (auto [generic,cost,t,s] : candidates)
            if (result[t] < 0 && !used[s])
            {
                result[t] = int(s);
                used[s] = true;
            }
        return result;
    }
}
