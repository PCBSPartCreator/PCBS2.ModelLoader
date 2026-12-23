#pragma once
#include <cmath>

namespace FanMotion
{
    // Adds the turn from "before" to "now" to "turned", made longer or shorter by the factor. All rotations x, y, z, w.
    inline void Scaled(const float* before, const float* now, float factor, float* turned)
    {
        auto times = [](const float* a, const float* b, float* out)
        {
            out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
            out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
            out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
            out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
        };
        const float back[4] = { -before[0], -before[1], -before[2], before[3] };
        float step[4], sum[4];
        times(now, back, step);
        const float sign = step[3] < 0 ? -1.0f : 1.0f;      // the short way round
        const float length = std::sqrt(step[0] * step[0] + step[1] * step[1] + step[2] * step[2]);
        if (!(length > 1e-6f)) return;
        const float half = std::atan2(length, sign * step[3]) * factor, s = sign * std::sin(half) / length;
        const float longer[4] = { step[0] * s, step[1] * s, step[2] * s, std::cos(half) };
        times(longer, turned, sum);
        const float size = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2] + sum[3] * sum[3]);
        for (int i = 0; i < 4; ++i) turned[i] = sum[i] / size;      // rounding would add up over hours
    }

    constexpr float opacity = 0.075f;

    // Keep the original rotor at all speeds. Ease in the two samples beyond 25%.
    inline float Degrees(float speed, float nominal)
    {
        if (!(nominal > 0) || !std::isfinite(speed) || !std::isfinite(nominal)) return 0;
        const float ratio = std::fabs(speed) / nominal;
        if (ratio <= .25f) return 0;
        if (ratio >= 1) return 4;
        const float t = (ratio - .25f) / .75f;
        return 4 * t * t * (3 - 2 * t);
    }
}
