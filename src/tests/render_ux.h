// Shared helpers for the tests-only windowless flow harness
// (test_render.exe --flows <dir>). Drives the real hit-tests, window-proc
// handlers and pure logic with fake state and captures one PNG per step.
// No window is shown or created, no OS input is injected, no audio/COM/
// endpoints/registry or user files are touched (all data paths are faked).
#pragma once

#include <windows.h>
#include <algorithm>
#include <gdiplus.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "render_text_guard.h"

namespace ux {

// Lossless PNG writer (GDI+ PNG encoder): real DEFLATE compression in a valid
// PNG, same RGB pixels as the old stored-block writer. Input BGRA, top-down.
inline bool write_png(const std::wstring& path, int w, int h, const uint8_t* bgra)
{
    const int stride = w * 4;
    if (w <= 0 || h <= 0 || !bgra)
        return false;
    static const bool gdi_ok = [] {
        Gdiplus::GdiplusStartupInput input;
        ULONG_PTR token = 0;
        return Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok;
    }();
    if (!gdi_ok)
        return false;
    std::vector<uint8_t> argb(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    for (int y = 0; y < h; ++y) {
        const uint8_t* src = bgra + static_cast<size_t>(y) * stride;
        uint8_t* dst = argb.data() + static_cast<size_t>(y) * w * 4;
        for (int x = 0; x < w; ++x) {
            dst[x * 4 + 0] = src[x * 4 + 0];
            dst[x * 4 + 1] = src[x * 4 + 1];
            dst[x * 4 + 2] = src[x * 4 + 2];
            dst[x * 4 + 3] = 255; // opaque: the old PNG was 24-bit RGB
        }
    }
    Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, argb.data());
    if (bmp.GetLastStatus() != Gdiplus::Ok)
        return false;
    static const CLSID png_clsid = { 0x557cf406, 0x1a04, 0x11d3,
                                     { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
    return bmp.Save(path.c_str(), &png_clsid, nullptr) == Gdiplus::Ok;
}

struct Capture {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> bgra;
    bool ok = false;
    size_t colors = 0;
    size_t changed = 0;

    bool image_ok() const { return ok && colors >= 16 && changed * 50 >= (size_t)w * h; }
};

template <class Paint>
Capture capture(int w, int h, COLORREF bg, Paint paint)
{
    Capture c;
    c.w = w;
    c.h = h;
    HDC mem = CreateCompatibleDC(nullptr);
    if (!mem)
        return c;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib || !bits) {
        if (dib)
            DeleteObject(dib);
        DeleteDC(mem);
        return c;
    }
    HGDIOBJ old = SelectObject(mem, dib);
    HBRUSH br = CreateSolidBrush(bg);
    RECT rc = { 0, 0, w, h };
    FillRect(mem, &rc, br);
    DeleteObject(br);
    paint(mem);
    GdiFlush();
    c.bgra.assign((size_t)w * (size_t)h * 4, 0);
    const uint8_t* src = static_cast<const uint8_t*>(bits);
    std::memcpy(c.bgra.data(), src, c.bgra.size());
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    c.ok = true;
    const uint32_t bgc = *reinterpret_cast<const uint32_t*>(c.bgra.data());
    std::vector<uint32_t> seen;
    seen.reserve(256);
    for (size_t i = 0; i < (size_t)w * h; ++i) {
        const uint32_t v = reinterpret_cast<const uint32_t*>(c.bgra.data())[i];
        if (v != bgc)
            ++c.changed;
        bool found = false;
        for (uint32_t s : seen)
            if (s == v) {
                found = true;
                break;
            }
        if (!found && seen.size() < 64)
            seen.push_back(v);
    }
    c.colors = seen.size();
    return c;
}

inline uint32_t pixel_at(const Capture& c, int x, int y)
{
    if (!c.ok || x < 0 || y < 0 || x >= c.w || y >= c.h)
        return 0;
    uint32_t v = 0;
    std::memcpy(&v, c.bgra.data() + ((size_t)y * c.w + x) * 4, sizeof(v));
    return v;
}

inline bool pixel_matches(const Capture& c, int x, int y, COLORREF rgb)
{
    const uint32_t v = pixel_at(c, x, y);
    const uint32_t b = v & 0xFF, g = (v >> 8) & 0xFF, r = (v >> 16) & 0xFF;
    return r == GetRValue(rgb) && g == GetGValue(rgb) && b == GetBValue(rgb);
}

struct Report {
    std::wstring flow;
    std::wstring tag;
    std::wstring out_dir;
    int step_no = 0;
    int failures = 0;
    int pngs = 0;
    bool step_failed = false;
    std::vector<std::string> fails;

    Report(const std::wstring& f, const std::wstring& t, const std::wstring& out)
        : flow(f), tag(t), out_dir(out)
    {
    }

    void check(bool cond, const char* detail)
    {
        if (!cond) {
            step_failed = true;
            fails.push_back(detail && *detail ? detail : "check failed");
        }
    }

    // Runs body(), then captures paint(w,h) as one PNG. Optional text-guard
    // probes (in capture pixel coordinates when probe_scale == 1) fail the
    // step if a label did not rasterize, same contract as --render.
    template <class Body, class Paint, class ProbeFn>
    void step_impl(const wchar_t* desc, Body body, Paint paint, int w, int h, COLORREF bg,
                   ProbeFn probe_fn, float probe_scale)
    {
        ++step_no;
        step_failed = false;
        fails.clear();
        body();
        Capture cap = capture(w, h, bg, paint);
        const std::vector<RenderLabelProbe> probes = probe_fn();
        bool saved = false;
        if (!cap.image_ok()) {
            step_failed = true;
            fails.push_back("blank or failed render capture");
        } else if (!probes.empty()) {
            const RenderGuardResult guard =
                render_check_labels(reinterpret_cast<const uint32_t*>(cap.bgra.data()), cap.w,
                                    cap.h, probe_scale, probes.data(), probes.size());
            if (!guard.ok) {
                step_failed = true;
                std::string msg = "text probe \"";
                if (guard.failed_label) {
                    for (const wchar_t* p = guard.failed_label; *p; ++p)
                        msg.push_back((char)*p);
                }
                msg += "\" not rasterized";
                fails.push_back(msg);
            }
        }
        wchar_t num[16];
        swprintf_s(num, L"%02d", step_no);
        std::wstring path = out_dir + L"\\" + flow + L"_" + num + L"_" + tag + L".png";
        if (cap.ok) {
            saved = write_png(path, cap.w, cap.h, cap.bgra.data());
            if (!saved) {
                step_failed = true;
                fails.push_back("could not write step PNG");
            } else {
                ++pngs;
            }
        }
        if (step_failed) {
            ++failures;
            std::printf("FAIL %ls step %02d [%ls] %ls\n", flow.c_str(), step_no, tag.c_str(),
                        desc);
            for (const std::string& f : fails)
                std::printf("     - %s\n", f.c_str());
        } else {
            std::printf("PASS %ls step %02d [%ls] %ls\n", flow.c_str(), step_no, tag.c_str(),
                        desc);
        }
    }

    template <class Body, class Paint>
    void step(const wchar_t* desc, Body body, Paint paint, int w, int h, COLORREF bg,
              const std::vector<RenderLabelProbe>& probes = {}, float probe_scale = 1.0f)
    {
        step_impl(desc, body, paint, w, h, bg, [&]() { return probes; }, probe_scale);
    }

    // Probes evaluated after body(), for steps whose state/geometry changes.
    template <class Body, class Paint, class ProbeFn>
    void step_dynamic(const wchar_t* desc, Body body, Paint paint, int w, int h, COLORREF bg,
                      ProbeFn probe_fn, float probe_scale = 1.0f)
    {
        step_impl(desc, body, paint, w, h, bg, probe_fn, probe_scale);
    }

    // Step without a PNG capture (still numbered and asserted).
    template <class Body> void step_plain(const wchar_t* desc, Body body)
    {
        ++step_no;
        step_failed = false;
        fails.clear();
        body();
        if (step_failed) {
            ++failures;
            std::printf("FAIL %ls step %02d [%ls] %ls\n", flow.c_str(), step_no, tag.c_str(),
                        desc);
            for (const std::string& f : fails)
                std::printf("     - %s\n", f.c_str());
        } else {
            std::printf("PASS %ls step %02d [%ls] %ls\n", flow.c_str(), step_no, tag.c_str(),
                        desc);
        }
    }

    bool finish() const
    {
        std::printf("UX_FLOW %ls [%ls] steps=%d failures=%d pngs=%d %s\n", flow.c_str(),
                    tag.c_str(), step_no, failures, pngs, failures == 0 ? "OK" : "FAILED");
        return failures == 0;
    }
};

} // namespace ux

#define UX_EXPECT(r, cond, detail) (r).check((cond), (detail))
