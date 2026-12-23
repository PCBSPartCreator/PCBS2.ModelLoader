#pragma once
#include "model.h"
#include <algorithm>
#include <cmath>

namespace FanGeometry
{
    // Older PCBS1 manifests can assign a frame and a real rotor to the same Fan.
    // Scope these corrections to the exported hierarchy names, never to arbitrary GPU fans.
    inline bool IsHousing(const std::string& path)
    {
        return path == "model/FanCase_14" || path == "Model/MSH_FanCase" ||
               path == "Model/MSH_FAN_InWin_Saturn_ASN120/Case";
    }

    inline void Correct(Model& model)
    {
        if (!model.pcbs1Spin) return;
        bool changed = false;
        for (auto& r : model.renderers)
            if (r.fan >= 0 && IsHousing(r.source))
            {
                r.fan = -1;
                changed = true;
            }
        if (!changed) return;
        std::vector<int> mapping(model.fans.size(), -1);
        for (const auto& r : model.renderers)
            if (r.fan >= 0) mapping.at(r.fan) = 0;
        std::vector<FanDef> used;
        for (size_t i = 0; i < mapping.size(); ++i)
            if (mapping[i] == 0)
            {
                mapping[i] = static_cast<int>(used.size());
                used.push_back(model.fans[i]);
            }
        for (auto& r : model.renderers)
            if (r.fan >= 0) r.fan = mapping.at(r.fan);
        model.fans.swap(used);
    }

    inline float Radius(const RendererDef& r, const FanDef& fan, const float* p)
    {
        float v[3];
        Place(r.transform, p, v);
        return std::hypot(v[0] - fan.position[0], v[1] - fan.position[1]);
    }

    // Case fans in this export rotate in the part's XY plane.
    inline std::vector<float> Radii(const Model& model)
    {
        std::vector<float> result(model.fans.size(), 0);
        for (const auto& r : model.renderers)
            if (r.fan >= 0)
                for (const Piece& piece : r.pieces)
                    for (size_t i = 0; i + 2 < piece.positions.size(); i += 3)
                        result[r.fan] = (std::max)(result[r.fan],
                            Radius(r, model.fans[r.fan], &piece.positions[i]));
        return result;
    }

    // Trim only the optional translucent samples, preserving the original rotor.
    inline Piece OuterBand(const RendererDef& r, const FanDef& fan, const Piece& src, float radius)
    {
        if (!(radius > 0) || !std::isfinite(radius)) return {};
        std::vector<float> distance;
        for (size_t i = 0; i + 2 < src.positions.size(); i += 3)
            distance.push_back(Radius(r, fan, &src.positions[i]));
        if (distance.empty() || *std::max_element(distance.begin(), distance.end()) < .90f * radius)
            return {};
        Piece band;
        const float cutoff = .42f * radius;
        for (size_t i = 0; i + 2 < src.triangles.size(); i += 3)
        {
            const int* tri = src.triangles.data() + i;
            if (distance.at(tri[0]) >= cutoff && distance.at(tri[1]) >= cutoff && distance.at(tri[2]) >= cutoff)
                band.triangles.insert(band.triangles.end(), tri, tri + 3);
        }
        if (!band.triangles.empty())
        {
            band.positions = src.positions;
            band.normals = src.normals;
            band.tangents = src.tangents;
            band.uvs = src.uvs;
        }
        return band;
    }
}
