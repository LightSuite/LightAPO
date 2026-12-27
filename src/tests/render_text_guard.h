// Tests-only per-image text rasterization guard for the render harness.
// Every PNG declares the label rectangles that must contain glyphs; each
// rectangle is inspected for pixels that differ from its dominant fill
// color. A rectangle with no ink fails that single PNG loudly. Pure pixel
// inspection, no system access.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

struct RenderLabelProbe {
    const wchar_t* label; // diagnostic name printed on failure
    float l, t, r, b;     // rectangle; logical 96-DPI units scaled by `scale`
};

struct RenderGuardResult {
    bool ok = true;
    const wchar_t* failed_label = nullptr;
    size_t failed_index = 0;
    size_t ink = 0;
    size_t min_ink = 0;
};

inline size_t render_rect_ink(const uint32_t* bits, int w, int h, int x0, int y0, int x1,
                              int y1)
{
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > w)
        x1 = w;
    if (y1 > h)
        y1 = h;
    if (x1 <= x0 || y1 <= y0)
        return 0;
    std::unordered_map<uint32_t, int> hist;
    hist.reserve(64);
    for (int y = y0; y < y1; ++y) {
        const uint32_t* row = bits + static_cast<size_t>(y) * w;
        for (int x = x0; x < x1; ++x)
            ++hist[row[x]];
    }
    uint32_t dominant = 0;
    int best = -1;
    for (const auto& kv : hist) {
        if (kv.second > best) {
            best = kv.second;
            dominant = kv.first;
        }
    }
    const int d0 = dominant & 0xFF;
    const int d1 = (dominant >> 8) & 0xFF;
    const int d2 = (dominant >> 16) & 0xFF;
    size_t ink = 0;
    for (int y = y0; y < y1; ++y) {
        const uint32_t* row = bits + static_cast<size_t>(y) * w;
        for (int x = x0; x < x1; ++x) {
            const uint32_t v = row[x];
            const int c0 = v & 0xFF;
            const int c1 = (v >> 8) & 0xFF;
            const int c2 = (v >> 16) & 0xFF;
            const int diff = (std::max)({ std::abs(c0 - d0), std::abs(c1 - d1), std::abs(c2 - d2) });
            if (diff > 24)
                ++ink;
        }
    }
    return ink;
}

inline RenderGuardResult render_check_labels(const uint32_t* bits, int w, int h, float scale,
                                             const RenderLabelProbe* probes, size_t count)
{
    RenderGuardResult result;
    result.min_ink = static_cast<size_t>(
        (std::max)(12.0, static_cast<double>(std::lround(10.0 * scale * scale))));
    for (size_t i = 0; i < count; ++i) {
        const RenderLabelProbe& p = probes[i];
        const int x0 = static_cast<int>(std::lround(p.l * scale));
        const int y0 = static_cast<int>(std::lround(p.t * scale));
        const int x1 = static_cast<int>(std::lround(p.r * scale));
        const int y1 = static_cast<int>(std::lround(p.b * scale));
        const size_t ink = render_rect_ink(bits, w, h, x0, y0, x1, y1);
        if (ink < result.min_ink) {
            result.ok = false;
            result.failed_label = p.label;
            result.failed_index = i;
            result.ink = ink;
            return result;
        }
    }
    return result;
}
