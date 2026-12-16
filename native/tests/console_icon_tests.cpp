// Memory-only rendering test. No windows, AE SDK, project, input or screen capture.
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include "../src/layer_styles.h"
#include "../plugin/console_icons.h"
#include "../src/ui_text.h"

namespace {
using xfx::icons::Tool;
using xfx::TextRole;
void require(bool ok, const char* what) { if (!ok) throw std::runtime_error(what); }

struct Surface {
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap{};
    HGDIOBJ old{};
    Surface(int width, int height) {
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
        void* pixels = nullptr;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        require(dc && bitmap && pixels, "DIB allocation");
        old = SelectObject(dc, bitmap);
    }
    ~Surface() { SelectObject(dc, old); DeleteObject(bitmap); DeleteDC(dc); }
};

// Measure foreground, not the button border or a caption below a missing icon.
unsigned long long mark(HDC dc, RECT r, COLORREF base, int minimum, int icon = -1) {
    int count = 0;
    unsigned long long hash = 14695981039346656037ULL;
    for (int y = r.top; y < r.bottom; ++y) for (int x = r.left; x < r.right; ++x) {
        const auto p = GetPixel(dc, x, y);
        require(p != CLR_INVALID, "out of bounds");
        const bool ink = std::abs(int(GetRValue(p)) - GetRValue(base)) > 32;
        if (ink) ++count;
        hash = (hash ^ static_cast<unsigned>(ink)) * 1099511628211ULL;
    }
    if (count < minimum) std::cerr << "shape=" << icon << " ink=" << count << " minimum=" << minimum << "\n";
    require(count >= minimum, "missing glyph or text");
    return hash;
}

// A centred one-pixel cross can cover one or two columns at 125%. Sum the
// fractional coverage instead of counting every partly lit pixel as a full one.
void check_plus_weight(HDC dc, RECT r, const xfx::ThemeColors& c, int dpi) {
    double area = 0;
    const double contrast = std::abs(int(GetRValue(c.icon)) - GetRValue(c.button));
    for (int y = r.top; y < r.bottom; ++y) for (int x = r.left; x < r.right; ++x)
        area += std::abs(int(GetRValue(GetPixel(dc, x, y))) - GetRValue(c.button)) / contrast;
    area *= 96.0 * 96.0 / (dpi * dpi);
    std::cout << "Cross at " << dpi << "dpi: " << area << " px^2\n";
    require(area >= 20 && area <= 29, "cross weight outside regular text range");
}

// A neutral label may contain grey coverage, never RGB subpixel colour.
// Also reject a monochrome "fix" that simply turns font smoothing off.
void check_coverage(HDC dc, HFONT font, const wchar_t* text, bool light, xfx::PanelText* panel = nullptr,
                    TextRole role = TextRole::Body) {
    RECT box{0, 0, 222, 42};
    const int paper = light ? 245 : 32, ink = light ? 37 : 208;
    SetDCBrushColor(dc, RGB(paper, paper, paper));
    FillRect(dc, &box, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    auto prev = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(ink, ink, ink));
    if (panel) require(panel->draw(dc, text, box, GetTextColor(dc), role, DT_CENTER), "panel rendering failed");
    else DrawTextW(dc, text, -1, &box, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, prev);
    std::set<int> levels;
    int colour = 0;
    for (int y = 0; y < box.bottom; ++y) for (int x = 0; x < box.right; ++x) {
        const auto c = GetPixel(dc, x, y);
        require(c != CLR_INVALID, "missing text surface");
        if (GetRValue(c) != GetGValue(c) || GetBValue(c) != GetGValue(c)) ++colour;
        else if (GetGValue(c) != paper && GetGValue(c) != ink) levels.insert(GetGValue(c));
    }
    // Both engines can quantize to 16 steps. Check spacing as well as count:
    // a large first jump from the paper colour makes the stems look jagged.
    const auto minimum = panel ? 10u : 4u;
    if (colour || levels.size() < minimum) std::cerr << "colour=" << colour << " grey levels=" << levels.size() << "\n";
    require(!colour, "colour fringes in neutral text");
    require(levels.size() >= minimum, "aliased text: missing grey edge coverage");
    if (panel) {
        levels.insert(paper); levels.insert(ink);
        int last = *levels.begin();
        for (int value : levels) {
            require((value - last) * 4 <= std::abs(ink - paper), "abrupt step in glyph coverage");
            last = value;
        }
    }
}

// Fractional DPI can shift a stroke within one pixel. Compare the ink bounds
// and total coverage to an unconstrained render, not a binary pixel hash.
int check_cell_fit(HDC dc, xfx::PanelText& panel, TextRole role, const wchar_t* text, int w, int h) {
    const RECT bounds{12, 12, 12 + w, 12 + h};
    RECT wide = bounds; InflateRect(&wide, 10, 10);
    struct Ink { int coverage{}; RECT box{INT_MAX, INT_MAX, 0, 0}; };
    const auto render = [&](const RECT& r) {
        FillRect(dc, &wide, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        require(panel.draw(dc, text, r, RGB(255,255,255), role, DT_CENTER), "cannot draw grid text");
        Ink ink;
        for (LONG y = wide.top; y < wide.bottom; ++y) for (LONG x = wide.left; x < wide.right; ++x) {
            const auto c = GetPixel(dc, x, y);
            require(c != CLR_INVALID, "invalid cell surface");
            if (!c) continue;
            require(PtInRect(&r, {x,y}), "label escaped the cell");
            ink.coverage += GetRValue(c);
            if (GetRValue(c) <= 32) continue;
            ink.box.left = std::min(ink.box.left, x); ink.box.right = std::max(ink.box.right, x);
            ink.box.top = std::min(ink.box.top, y); ink.box.bottom = std::max(ink.box.bottom, y);
        }
        require(ink.coverage > 0 && ink.box.left != INT_MAX, "missing grid label");
        return ink;
    };
    const auto ref = render(wide), actual = render(bounds);
    require(std::abs(actual.coverage - ref.coverage) <= ref.coverage / 50 &&
        std::abs(ref.box.left - actual.box.left) <= 1 && std::abs(ref.box.right - actual.box.right) <= 1 &&
        std::abs(ref.box.top - actual.box.top) <= 1 && std::abs(ref.box.bottom - actual.box.bottom) <= 1,
        "clipped grid text or premature ellipsis");
    return actual.box.bottom - actual.box.top + 1;
}

// Changing selection, alignment or width must not replay old colour or placement.
void check_reuse(HDC dc, xfx::PanelText& panel, int dpi) {
    const int unit = MulDiv(20, dpi, 96);
    const auto first_ink = [&](int width, UINT align, int ink) {
        RECT bounds{3, 3, 3 + width, 3 + 2 * unit};
        const int bg = 255 - ink;
        SetDCBrushColor(dc, RGB(bg, bg, bg));
        FillRect(dc, &bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        require(panel.draw(dc, L"B1", bounds, RGB(ink, ink, ink), TextRole::Body, align), "repeated label failed");
        int first = bounds.right;
        for (int y = bounds.top; y < bounds.bottom; ++y) {
            for (int x = bounds.left; x < bounds.right; ++x) {
                const auto c = GetPixel(dc, x, y);
                require(c != CLR_INVALID, "invalid reused text surface");
                if (std::abs(GetRValue(c) - bg) > 64) first = std::min(first, x);
            }
        }
        require(first < bounds.right, "missing text on a changed background");
        return first - bounds.left;
    };
    const int left = first_ink(4 * unit, DT_LEFT, 255);
    const int right = first_ink(4 * unit, DT_RIGHT, 255);
    require(left < unit / 4 && right > 3 * unit, "reused the wrong alignment");
    require(first_ink(5 * unit, DT_RIGHT, 255) == right + unit, "reused a stale width");
    require(std::abs(first_ink(4 * unit, DT_LEFT, 0) - left) <= 1, "stale selection/text colour");
}

void check(int width, int dpi, const wchar_t* preview) {
    const auto px = [dpi](int n) { return MulDiv(n, dpi, 96); };
    Surface surface(px(width), px(176));
    auto dc = surface.dc;
    const auto font = [dpi](int pixels) { return xfx::make_ui_font(pixels, dpi); };
    const auto body = font(xfx::kUiBodyPixels), cell = font(xfx::kUiCaptionPixels);
    require(body && cell, "font allocation");
    xfx::PanelText panel(dpi);
    const int w = px(width - 16) / 9 - 2 * px(xfx::kUiCellInset);
    check_cell_fit(dc, panel, TextRole::Cell, L"浮雕", w, px(28));
    const RECT face{px(9), px(7), px(9) + w, px(7) + px(40) - 2 * px(xfx::kUiCellInset)};
    const auto corner = xfx::shortcut_corner(face, dpi);
    require(corner.left == face.left && corner.top == face.top &&
            corner.right <= face.left + w / 2 && corner.bottom <= (face.top + face.bottom) / 2,
            "digit is not in the top left quarter");
    for (wchar_t digit = L'1'; digit <= L'9'; ++digit) {
        const wchar_t text[]{digit, 0};
        const int digit_height = check_cell_fit(dc, panel, TextRole::Shortcut, text, corner.right - corner.left, corner.bottom - corner.top);
        const int name_height = check_cell_fit(dc, panel, TextRole::Cell, text, px(16), px(16));
        require(digit_height >= px(6) && digit_height < name_height,
                "shortcut should be readable but smaller than a name");
    }
    const int h = px(40) - 2 * px(xfx::kUiCellInset) - px(12);
    check_cell_fit(dc, panel, TextRole::Cell, width == 520 ? L"高斯模糊" : L"发光", w - 2 * px(1), h);
    const auto prev = SelectObject(dc, cell);
    SIZE count{}; constexpr auto sample = L"1401 个效果  ·  10000 个预设";
    require(GetTextExtentPoint32W(dc, sample, lstrlenW(sample), &count) &&
        count.cx <= px(168) && count.cy <= px(18), "clipped library count");
    SelectObject(dc, prev);
    // Exercise both the selected local face and the Windows fallback without
    // switching the machine font. Use real layout bounds after a surface resize.
    xfx::PanelText fallback(dpi, xfx::kFallbackUiFont);
    for (auto* face_text : {&panel, &fallback}) {
        check_reuse(dc, *face_text, dpi);
        check_cell_fit(dc, *face_text, TextRole::Caption, sample, px(168), px(18));
        check_cell_fit(dc, *face_text, TextRole::Body, L"面板快捷键", px(80), px(28));
        check_cell_fit(dc, *face_text, TextRole::Body, L"管理与更新", px(84), px(30));
        check_cell_fit(dc, *face_text, TextRole::Shortcut, L"9", px(14), px(14));
        const int expected = face_text->width(L"高斯模糊", TextRole::Cell);
        require(expected > 0 && expected <= px(50), "four CJK glyphs should fit a full-width slot");
        RECT clipped{10, 12, 10 + px(42), 12 + px(28)};
        require(face_text->draw(dc, L"很长的名称（BCC+ Blur Dissolve）", clipped, RGB(210,210,210)),
                "inline ellipsis failed");
    }
    for (bool light : {false, true}) {
        check_coverage(dc, body, L"高斯模糊 发光", light); // native edit
        check_coverage(dc, body, L"面板快捷键 Esc", light, &panel);
        check_coverage(dc, body, L"面板快捷键 Esc", light, &fallback);
        check_coverage(dc, cell, L"投影 内影 描边", light, &panel, TextRole::Cell);
        check_coverage(dc, cell, L"第一排 搜索", light, &panel, TextRole::Caption);
        check_coverage(dc, cell, L"123456789", light, &panel, TextRole::Shortcut);
    }
    const auto old = SelectObject(dc, body);
    for (int row = 0; row < 2; ++row) {
        const auto c = xfx::theme_colors(row != 0);
        const int top = row * 88;
        const auto rect = [&](int x, int y, int w, int h) {
            return RECT{px(x), px(top + y), px(x) + px(w), px(top + y) + px(h)};
        };
        auto all = rect(0, 0, width, 88);
        SetDCBrushColor(dc, c.background);
        FillRect(dc, &all, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        const auto face = [&](RECT r) { xfx::paint_round_rect(dc, r, c.button, dpi / 24.f, c.divider); };
        std::set<unsigned long long> shapes;
        SelectObject(dc, cell);
        for (int i = 0; i < 9; ++i) {
            const int stride = px(width - 16) / 9;
            const int x = (px(width) - 9 * stride) / 2 + i * stride;
            const int pad = px(xfx::kUiCellInset);
            RECT r{x + pad, px(top + 4), x + stride - pad, px(top + 32)};
            xfx::paint_round_rect(dc, r, c.surface, static_cast<float>(px(xfx::kUiCellRadius)));
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, c.text);
            const auto* label = xfx::layer_styles[i].short_label;
            SIZE size{};
            require(GetTextExtentPoint32W(dc, label, lstrlenW(label), &size) &&
                    size.cx + px(4) <= r.right - r.left && size.cy < r.bottom - r.top, "clipped style caption");
            require(panel.draw(dc, label, r, c.text, TextRole::Cell, DT_CENTER), "style rendering failed");
            InflateRect(&r, -px(3), -px(3));
            shapes.insert(mark(dc, r, c.surface, 20));
        }
        require(shapes.size() == 9, "duplicate style caption");
        shapes.clear();
        struct Sample { Tool kind; bool active = false; };
        constexpr Sample samples[] = {
            {Tool::Search}, {Tool::Capture}, {Tool::Settings}, {Tool::Chevron}, {Tool::Check},
            {Tool::Pin}, {Tool::Pin, true}, {Tool::Favorite}, {Tool::Favorite, true},
            {Tool::Add}, {Tool::Update}, {Tool::GitHub}
        };
        constexpr int count = static_cast<int>(std::size(samples));
        for (int i = 0; i < count; ++i) {
            auto r = rect((width - 28 * count) / 2 + 1 + 28 * i, 36, 26, 26);
            face(r);
            const auto [kind, active] = samples[i];
            xfx::icons::draw(dc, r, kind, c.icon, dpi, active);
            // Neither the rounded border nor the neighbouring icons count as ink.
            InflateRect(&r, -px(3), -px(3));
            const int minimum = kind == Tool::Chevron || kind == Tool::Check ? 8 : 24;
            if (kind == Tool::Add) check_plus_weight(dc, r, c, dpi);
            shapes.insert(mark(dc, r, c.button, minimum * dpi * dpi / (96*96), i));
            const int radius = px(xfx::kUiIconPixels / 2) + 1;
            for (int y = r.top; y < r.bottom; ++y) for (int x = r.left; x < r.right; ++x) {
                if (std::abs(2*x+1-r.left-r.right) <= 2*radius &&
                    std::abs(2*y+1-r.top-r.bottom) <= 2*radius) continue;
                require(GetPixel(dc, x, y) == c.button, "glyph exceeds shared grid");
            }
        }
        require(shapes.size() == count, "duplicate icon or indistinguishable active state");
        // Keep the home footer clear of build and update controls.
        auto label = rect(8, 64, width - 16, 22);
        FillRect(dc, &label, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        require(panel.draw(dc, L"↓ 第二排  ·  按住 Tab 看最近使用", label, c.muted, TextRole::Caption),
                "footer rendering failed");
    }
    SelectObject(dc, old); DeleteObject(body); DeleteObject(cell);
    if (preview) {
        GdiFlush();
        Gdiplus::Bitmap bitmap(surface.bitmap, nullptr);
        CLSID png{}; CLSIDFromString(L"{557cf406-1a04-11d3-9a73-0000f81ef32e}", &png);
        require(bitmap.Save(preview, &png) == Gdiplus::Ok, "cannot save render");
    }
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    ULONG_PTR token{}; Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return 2;
    int result = 0;
    try {
        for (const int width : {360, 520}) for (const int dpi : {96, 120, 144, 168, 192}) {
            const int index = width == 520 ? 1 : 2;
            check(width, dpi, dpi == 144 && index < argc ? argv[index] : nullptr);
            std::cout << "PASS dark/light: nine corner digits, nine distinct compact style labels, ten icons and two active states at "
                      << width << "px / " << dpi << "dpi\n";
        }
    } catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << "\n"; result = 1; }
    Gdiplus::GdiplusShutdown(token);
    return result;
}
