#pragma once
#include "ui_theme.h"
#include <dwrite_1.h>
#include <wrl/implements.h>
#include <algorithm>
#include <array>
#include <string_view>

#pragma comment(lib, "dwrite.lib")

namespace xfx {

enum class TextRole { Body, Caption, Cell, Shortcut };

// Render directly into a reusable memory bitmap. Binding a new Direct2D DC
// for every number and label costs more than searching the entire catalog.
class PanelText {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Rasterizer final : Microsoft::WRL::RuntimeClass<
        Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IDWriteTextRenderer> {
        Ptr<IDWriteBitmapRenderTarget1> bitmap;
        Ptr<IDWriteRenderingParams> params;
        COLORREF ink{};

        HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* value) override {
            *value = FALSE; return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* transform) override {
            return bitmap->GetCurrentTransform(transform);
        }
        HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* scale) override {
            *scale = 1.f; return S_OK;
        }
        HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mode,
                const DWRITE_GLYPH_RUN* run, const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override {
            return bitmap->DrawGlyphRun(x, y, mode, run, params.Get(), ink);
        }
        HRESULT STDMETHODCALLTYPE DrawInlineObject(void* context, FLOAT x, FLOAT y, IDWriteInlineObject* sign,
                BOOL sideways, BOOL rtl, IUnknown* effect) override {
            // DirectWrite supplies the ellipsis for clipped names.
            return sign->Draw(context, this, x, y, sideways, rtl, effect);
        }
        HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override {
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) override {
            return E_NOTIMPL;
        }
    };
    Ptr<IDWriteFactory> write_;
    Ptr<Rasterizer> raster_;
    std::array<Ptr<IDWriteTextFormat>, 4> formats_;
    bool ready_ = false;

    // Scrolling and selection repaint the same short labels many times. Keep
    // layout only (not pixels, colours or HWNDs), per panel and per DPI.
    struct Line {
        Ptr<IDWriteTextLayout> layout;
        int w{}, h{};
        TextRole role{};
        UINT align{};
        wchar_t label[96]{};
    };
    std::array<Line, 64> lines_{};
    size_t next_{};

    Ptr<IDWriteTextLayout> line_for(const wchar_t* label, int w, int h, TextRole role, UINT align) noexcept {
        const std::wstring_view key(label);
        const bool cacheable = key.size() < std::size(lines_[0].label);
        if (cacheable) {
            for (const auto& line : lines_) {
                if (!line.layout) break;
                if (line.role == role && line.align == align && line.w == w && line.h == h && key == line.label)
                    return line.layout;
            }
        }
        Ptr<IDWriteTextLayout> layout;
        const auto alignment = align == DT_CENTER ? DWRITE_TEXT_ALIGNMENT_CENTER :
                               align == DT_RIGHT ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING;
        if (FAILED(write_->CreateTextLayout(label, static_cast<UINT32>(key.size()), formats_[static_cast<size_t>(role)].Get(),
                                             float(w), float(h), &layout)) || FAILED(layout->SetTextAlignment(alignment))) return {};
        if (cacheable) {
            auto& line = lines_[next_++ % lines_.size()];
            line.layout = layout; line.role = role; line.align = align; line.w = w; line.h = h;
            std::copy_n(label, key.size() + 1, line.label);
        }
        return layout;
    }

    bool ensure_bitmap(int w, int h) noexcept {
        // No HWND/DC is retained. Bound the per-panel scratch image to 4 MiB.
        if (w > 4096 || h > 256) return false;
        auto& bitmap = raster_->bitmap;
        if (!bitmap) {
            Ptr<IDWriteGdiInterop> interop;
            Ptr<IDWriteBitmapRenderTarget> target;
            if (FAILED(write_->GetGdiInterop(&interop)) ||
                FAILED(interop->CreateBitmapRenderTarget(nullptr, w, h, &target)) ||
                FAILED(target.As(&bitmap)) || FAILED(bitmap->SetPixelsPerDip(1.f)) ||
                FAILED(bitmap->SetTextAntialiasMode(DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE))) {
                bitmap.Reset(); return false;
            }
        }
        SIZE size{};
        if (FAILED(bitmap->GetSize(&size))) return false;
        if (w <= size.cx && h <= size.cy) return true;
        return SUCCEEDED(bitmap->Resize((std::max<LONG>)(size.cx, w), (std::max<LONG>)(size.cy, h)));
    }

public:
    explicit PanelText(int dpi, const wchar_t* family = ui_font_family()) noexcept {
        raster_ = Microsoft::WRL::Make<Rasterizer>();
        if (!raster_ || FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                   reinterpret_cast<IUnknown**>(write_.GetAddressOf()))) ||
            FAILED(write_->CreateCustomRenderingParams(1.8f, .25f, 0.f, DWRITE_PIXEL_GEOMETRY_FLAT,
                   DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &raster_->params))) return;

        // Physical pixels throughout. Fractional advances must survive 125/175% scaling.
        constexpr float sizes[]{kUiBodyPixels, kUiCaptionPixels, kUiCellPixels, kUiShortcutPixels};
        const DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        for (size_t i = 0; i < formats_.size(); ++i) {
            auto& format = formats_[i];
            Ptr<IDWriteInlineObject> ellipsis;
            if (FAILED(write_->CreateTextFormat(family, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                       DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sizes[i] * (dpi / 96.f), L"zh-CN", &format)) ||
                FAILED(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) ||
                FAILED(format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER)) ||
                FAILED(write_->CreateEllipsisTrimmingSign(format.Get(), &ellipsis)) ||
                FAILED(format->SetTrimming(&trim, ellipsis.Get()))) return;
        }
        ready_ = true;
    }

    int width(const wchar_t* text, TextRole role = TextRole::Body) const noexcept {
        if (!ready_ || !text || !*text) return 0;
        Ptr<IDWriteTextLayout> layout;
        DWRITE_TEXT_METRICS m{};
        if (FAILED(write_->CreateTextLayout(text, lstrlenW(text), formats_[static_cast<size_t>(role)].Get(),
                                            65536.f, 4096.f, &layout)) || FAILED(layout->GetMetrics(&m))) return 0;
        return static_cast<int>(std::ceil(m.widthIncludingTrailingWhitespace));
    }

    bool draw(HDC dc, const wchar_t* text, const RECT& bounds, COLORREF color,
              TextRole role = TextRole::Body, UINT align = DT_LEFT) noexcept {
        if (!text || !*text || IsRectEmpty(&bounds)) return true;
        const int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
        if (!ready_ || !ensure_bitmap(w, h)) return false;
        const auto layout = line_for(text, w, h, role, align);
        if (!layout) return false;
        const HDC memory = raster_->bitmap->GetMemoryDC();
        if (!BitBlt(memory, 0, 0, w, h, dc, bounds.left, bounds.top, SRCCOPY)) return false;
        raster_->ink = color;
        if (FAILED(layout->Draw(nullptr, raster_.Get(), 0, 0))) return false;
        return BitBlt(dc, bounds.left, bounds.top, w, h, memory, 0, 0, SRCCOPY) != FALSE;
    }
};

} // namespace xfx
