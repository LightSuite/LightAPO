#pragma once

namespace lightapo {

// Resolution-aware UI scale shared by the main window and mixer: honors the
// monitor DPI, grows on 2K/4K screens at 100% scaling so layouts keep their
// designed share of a 1080p work area, and clamps down to fit smaller panels.
inline float fit_ui_scale(unsigned dpi, int work_width, int work_height,
                          int logical_width, int logical_height,
                          int fit_pad_width, int fit_pad_height)
{
    if (dpi == 0)
        dpi = 96;
    if (work_width <= 0 || work_height <= 0 || logical_width <= 0 || logical_height <= 0)
        return static_cast<float>(dpi) / 96.0f;

    const float monitor_scale = static_cast<float>(dpi) / 96.0f;
    const float resolution_scale = static_cast<float>(work_height) / 1040.0f;
    float scale = monitor_scale > resolution_scale ? monitor_scale : resolution_scale;

    const float max_width =
        static_cast<float>(work_width) / static_cast<float>(logical_width + fit_pad_width);
    const float max_height =
        static_cast<float>(work_height) / static_cast<float>(logical_height + fit_pad_height);
    if (scale > max_width)
        scale = max_width;
    if (scale > max_height)
        scale = max_height;
    return scale;
}

} // namespace lightapo
