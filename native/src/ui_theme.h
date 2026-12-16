#pragma once

#include <windows.h>
#include "settings.h"
#include <optional>
#include <cmath>

namespace xfx {

inline constexpr wchar_t kPreferredUiFont[] = L"Noto Sans SC";
inline constexpr wchar_t kFallbackUiFont[] = L"Microsoft YaHei UI";
const wchar_t* ui_font_family() noexcept;
inline constexpr int kUiBodyPixels = 13;
inline constexpr int kUiCaptionPixels = 12;
inline constexpr float kUiCellPixels = 12.25f;
inline constexpr float kUiShortcutPixels = 9.5f;
inline constexpr int kUiCellInset = 2;
inline constexpr int kUiCellRadius = 4;

// Native EDIT owns its text, caret, selection and IME. Use the same family
// as DirectWrite without introducing RGB subpixel fringes in memory DCs.
inline HFONT make_ui_font(int pixels, int dpi) noexcept {
    return CreateFontW(-MulDiv(pixels, dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH, ui_font_family());
}
inline constexpr int kUiIconPixels = 16;
inline constexpr float kUiIconStroke = 1.125f;

// COLORREF values are ready for GDI. Palettes own no GDI/AE resources.
struct ThemeColors {
    COLORREF background;
    COLORREF surface;
    COLORREF input;
    COLORREF text;
    COLORREF muted;
    COLORREF selected;
    COLORREF selected_text;
    COLORREF divider;
    COLORREF button;
    COLORREF button_pressed;
    COLORREF icon;
    COLORREF effect_badge;
    COLORREF preset_badge;
    COLORREF disabled;
    COLORREF accent;
    COLORREF success;
    COLORREF error;
    COLORREF search;
    COLORREF hint;
    COLORREF quiet;
};

// false preserves the existing dark theme; returned palettes have static lifetime.
const ThemeColors& theme_colors(bool light_theme) noexcept;
bool is_light_background(COLORREF background) noexcept;
// WCAG helpers, exposed so the tests can assert the same budget the palette is built to.
double relative_luminance(COLORREF colour) noexcept;
double contrast_ratio(COLORREF first, COLORREF second) noexcept;
bool palette_is_readable(const ThemeColors& colours) noexcept;
ThemeColors resolve_theme(ThemeMode mode, std::optional<COLORREF> host_background = {}) noexcept;

} // namespace xfx
