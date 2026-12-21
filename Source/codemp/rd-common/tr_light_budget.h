/* Per-scene, local-only dynamic-light selection for OBP heavy firefights.
 * Keeps nearby/strong authored lights instead of the first N submitted.
 * The remaining light effects (bolts, sprites, Force electricity) are intact.
 * No allocations, stable original order, and O(N) expected selection time. */
#pragma once
#include <algorithm>
#include <cmath>

template <typename Light>
static inline int R_OBP_SelectSceneLights(Light *lights, int count,
                                         const float viewOrigin[3], int maxLights)
{
    if (!lights || !viewOrigin || count <= 0) return 0;
    if (maxLights <= 0 || count <= maxLights) return count;
    if (count > OBP_RENDER_MAX_LIGHTS) count = OBP_RENDER_MAX_LIGHTS;
    if (maxLights > count) return count;
    struct Candidate { float importance; int index; };
    Candidate candidates[OBP_RENDER_MAX_LIGHTS];
    for (int i = 0; i < count; ++i) {
        const float dx = lights[i].origin[0] - viewOrigin[0];
        const float dy = lights[i].origin[1] - viewOrigin[1];
        const float dz = lights[i].origin[2] - viewOrigin[2];
        const float radius = std::max(1.0f, lights[i].radius);
        const float energy = std::max(lights[i].color[0],
                            std::max(lights[i].color[1], lights[i].color[2]));
        // Bounded score is monotonic with distance and effect brightness; a
        // nearby small Force/weapon light can beat a far high-radius cosmetic.
        const float d2 = dx*dx + dy*dy + dz*dz;
        float value = energy * radius * radius / (d2 + radius * radius);
        if (!std::isfinite(value)) value = 0.0f;
        candidates[i] = {value, i};
    }
    std::nth_element(candidates, candidates + maxLights, candidates + count,
        [](const Candidate &a, const Candidate &b) {
            return a.importance == b.importance ? a.index < b.index
                                               : a.importance > b.importance;
        });
    unsigned char keep[OBP_RENDER_MAX_LIGHTS] = {};
    for (int i = 0; i < maxLights; ++i) keep[candidates[i].index] = 1;
    int out = 0;
    for (int i = 0; i < count; ++i)
        if (keep[i]) { if (out != i) lights[out] = lights[i]; ++out; }
    return out;
}

/* Camera-local adaptive light limit; preserves small-scene rendering and the
 * explicit maximum. Dynamic light contribution is much more expensive than
 * a visible bolt core during 512-shooter volleys. Zero keeps all lights. */
static inline int R_OBP_AdaptiveLightLimit(int configured, int submissions, bool enabled)
{
    if(configured<=0 || !enabled || submissions<=256) return configured;
    int adaptive = submissions>=448 ? 128 : submissions>=320 ? 160 : 192;
    return std::min(configured, adaptive);
}
