// Installer render mode (tests executable only): unity-includes the real
// setup.cpp in its own TU so its statics (SetupState, layout_setup, paint_*)
// are reachable without touching production code. No window is created and
// no install/uninstall path runs; the only registry access is the theme
// read inside load_setup_theme(), with AppsUseLightTheme forced to the
// requested variant. paint_setup() itself needs a real HWND (BeginPaint),
// so the wrapper replicates its body on a DIBSection DC.
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>

static int g_rk_force_dark = -1;

static LSTATUS rk_reg_get_value(HKEY hkey, LPCWSTR lpSubKey, LPCWSTR lpValue, DWORD dwFlags,
                                LPDWORD pvReserved, PVOID pvData, LPDWORD pcbData)
{
    if (g_rk_force_dark >= 0 && lpValue && wcscmp(lpValue, L"AppsUseLightTheme") == 0 && pvData &&
        pcbData && *pcbData >= sizeof(DWORD)) {
        *static_cast<DWORD*>(pvData) = g_rk_force_dark ? 0 : 1;
        *pcbData = sizeof(DWORD);
        return ERROR_SUCCESS;
    }
    return (RegGetValueW)(hkey, lpSubKey, lpValue, dwFlags, pvReserved, pvData, pcbData);
}

#define RegGetValueW rk_reg_get_value
#define wWinMain rk_unused_setup_wmain
#include "../setup/setup.cpp"
#undef RegGetValueW
#undef wWinMain

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "render_text_guard.h"

namespace {

// Lossless PNG writer (GDI+ PNG encoder): real DEFLATE compression in a valid
// PNG, same RGB pixels as the old stored-block writer. Input BGRA, top-down.
bool rk_write_png(const std::wstring& path, int w, int h, const uint8_t* bgra)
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

} // namespace

int run_setup_render_one(const wchar_t* out_dir, const wchar_t* name, int dark, int dpi)
{
    g_rk_force_dark = dark;
    SetupState st;
    st.dpi = dpi;
    st.cw = st.s(560);
    st.ch = st.s(424);
    st.theme = load_setup_theme();
    st.fonts = make_setup_fonts(dpi);
    if (!st.fonts.title || !st.fonts.body || !st.fonts.button) {
        std::printf("RENDER_FAIL setup fonts\n");
        return 1;
    }
    st.icon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    st.install_dir = L"C:\\Program Files\\LightAPO";
    st.devices = { { L"{00000000-0000-0000-0000-000000000001}", L"Speakers (Realtek Audio)",
                     L"Realtek" } };

    if (wcscmp(name, L"options") == 0) {
        st.page = SetupPage::InstallOptions;
    } else if (wcscmp(name, L"uninstall-done") == 0) {
        st.uninstall = true;
        st.page = SetupPage::UninstallDone;
        st.install_ok = true;
        st.headline = L"LightAPO was uninstalled.";
        st.status = L"Version 1.4.1 was removed from this computer.";
    } else if (wcscmp(name, L"target") == 0) {
        st.page = SetupPage::Target;
        st.devices = { { L"{00000000-0000-0000-0000-000000000001}", L"Speakers (Realtek Audio)",
                         L"Realtek" },
                       { L"{00000000-0000-0000-0000-000000000002}",
                         L"Headphones With An Extremely Long Device Name For Testing",
                         L"Realtek High Definition Audio" },
                       { L"{00000000-0000-0000-0000-000000000003}", L"USB Audio Device",
                         L"Generic USB" } };
        st.target_guid = st.devices[0].guid;
    } else if (wcscmp(name, L"done") == 0) {
        st.page = SetupPage::Done;
        st.install_ok = true;
        st.headline = L"LightAPO installed";
        st.status = L"Version 1.4.1 was installed to C:\\Program Files\\LightAPO.";
    } else if (wcscmp(name, L"uninstall") == 0) {
        st.uninstall = true;
        st.page = SetupPage::UninstallConfirm;
        st.opt_remove_data = true;
    } else if (wcscmp(name, L"error") == 0) {
        st.page = SetupPage::Done;
        st.install_ok = false;
        st.status_error = true;
        st.headline = L"Installation failed";
        st.status =
            L"LightAPO could not be installed. Close other audio applications and try again. "
            L"If the problem persists, copy the diagnostics report from the main window.";
    } else {
        std::printf("RENDER_FAIL setup unknown case\n");
        return 1;
    }

    const int w = st.cw;
    const int h = st.ch;
    HDC mem = CreateCompatibleDC(nullptr);
    if (!mem)
        return 1;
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
        DeleteDC(mem);
        return 1;
    }
    HGDIOBJ old = SelectObject(mem, dib);
    HBRUSH bg = CreateSolidBrush(st.theme.bg);
    RECT rc = { 0, 0, w, h };
    FillRect(mem, &rc, bg);
    DeleteObject(bg);
    layout_setup(st);
    std::vector<RenderLabelProbe> probes;
    auto add_px = [&](const wchar_t* label, int l, int t, int r, int b) {
        probes.push_back(RenderLabelProbe{ label, (float)l, (float)t, (float)r, (float)b });
    };
    auto add_logical = [&](const wchar_t* label, int l, int t, int r, int b) {
        add_px(label, st.s(l), st.s(t), st.s(r), st.s(b));
    };
    add_logical(L"title", 82, 22, 320, 48);
    add_px(L"primary button", st.rc_primary.left + st.s(6), st.rc_primary.top + st.s(6),
           st.rc_primary.right - st.s(6), st.rc_primary.bottom - st.s(6));
    if (st.page == SetupPage::InstallOptions)
        add_logical(L"install location", 24, 187, 200, 203);
    else if (st.page == SetupPage::Target)
        add_logical(L"injection target", 24, 111, 220, 127);
    else if (st.page == SetupPage::UninstallConfirm)
        add_logical(L"kept note", 24, 198, 330, 216);
    else
        add_logical(L"headline", 24, 92, 400, 118);
    paint_header(mem, st);
    switch (st.page) {
    case SetupPage::InstallOptions:
        paint_install_options(mem, st);
        break;
    case SetupPage::Target:
        paint_target(mem, st);
        break;
    case SetupPage::Done:
    case SetupPage::UninstallDone:
        paint_info_page(mem, st);
        break;
    case SetupPage::UninstallConfirm:
        paint_uninstall_confirm(mem, st);
        break;
    default:
        break;
    }
    SelectObject(mem, old);

    size_t changed = 0;
    const uint32_t bgc = reinterpret_cast<const uint32_t*>(bits)[0];
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    for (size_t i = 0; i < total; ++i)
        if (reinterpret_cast<const uint32_t*>(bits)[i] != bgc)
            ++changed;
    bool ok = changed * 50 >= total;
    const RenderGuardResult guard =
        ok ? render_check_labels(reinterpret_cast<const uint32_t*>(bits), w, h, 1.0f,
                                 probes.data(), probes.size())
           : RenderGuardResult{};
    if (!guard.ok) {
        std::printf("RENDER_FAIL text probe installer/%ls: label \"%ls\" not rasterized "
                    "(ink=%zu min=%zu idx=%zu)\n",
                    name, guard.failed_label ? guard.failed_label : L"?", guard.ink, guard.min_ink,
                    guard.failed_index);
        ok = false;
    }
    const std::wstring path = std::wstring(out_dir) + L"\\installer_" + name +
                              (dark ? L"_dark" : L"_light") +
                              (dpi == 144 ? L"-144.png" : L"-96.png");
    ok = ok && rk_write_png(path, w, h, reinterpret_cast<const uint8_t*>(bits));
    DeleteObject(dib);
    DeleteDC(mem);
    std::printf(ok ? "RENDER_OK %ls\n" : "RENDER_FAIL installer %ls\n", path.c_str());
    return ok ? 0 : 1;
}
