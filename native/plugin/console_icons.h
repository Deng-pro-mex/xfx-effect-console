#pragma once
#include <iterator>
#include "../src/ui_shapes.h"

// Compact, DPI-independent GDI+ paths. No installed icon font or file lookup.
namespace xfx::icons {

// GitHub Octicons mark-github-24, converted to absolute cubic segments.
// https://github.com/primer/octicons/blob/main/icons/mark-github-24.svg
// Copyright (c) 2026 GitHub Inc. MIT; see installer third-party notices.
inline void github(Gdiplus::Graphics& g, Gdiplus::Color ink) {
    static const Gdiplus::PointF points[] = {
        {10.2260f, 17.2840f},
        {7.2610f, 16.9240f}, {5.1720f, 14.7910f}, {5.1720f, 12.0280f},
        {5.1720f, 10.9050f}, {5.5760f, 9.6920f}, {6.2500f, 8.8840f},
        {5.9580f, 8.1430f}, {6.0030f, 6.5700f}, {6.3400f, 5.9190f},
        {7.2380f, 5.8070f}, {8.4510f, 6.2790f}, {9.1700f, 6.9290f},
        {10.0230f, 6.6600f}, {10.9220f, 6.5250f}, {12.0230f, 6.5250f},
        {13.1230f, 6.5250f}, {14.0220f, 6.6600f}, {14.8300f, 6.9070f},
        {15.5260f, 6.2780f}, {16.7620f, 5.8070f}, {17.6600f, 5.9190f},
        {17.9750f, 6.5250f}, {18.0200f, 8.0980f}, {17.7270f, 8.8610f},
        {18.4470f, 9.7150f}, {18.8280f, 10.8610f}, {18.8280f, 12.0280f},
        {18.8280f, 14.7910f}, {16.7390f, 16.8800f}, {13.7300f, 17.2620f},
        {14.4930f, 17.7560f}, {15.0100f, 18.8340f}, {15.0100f, 20.0690f},
        {15.0100f, 20.0690f}, {15.0100f, 22.4050f}, {15.0100f, 22.4050f},
        {15.0100f, 23.0790f}, {15.5710f, 23.4610f}, {16.2450f, 23.1910f},
        {20.3110f, 21.6410f}, {23.5000f, 17.5760f}, {23.5000f, 12.5450f},
        {23.5000f, 6.1880f}, {18.3340f, 1.0000f}, {11.9780f, 1.0000f},
        {5.6200f, 1.0000f}, {0.5000f, 6.1880f}, {0.5000f, 12.5450f},
        {0.5000f, 17.5310f}, {3.6670f, 21.6650f}, {7.9350f, 23.2140f},
        {8.5410f, 23.4390f}, {9.1250f, 23.0340f}, {9.1250f, 22.4280f},
        {9.1250f, 22.4280f}, {9.1250f, 20.6300f}, {9.1250f, 20.6300f},
        {8.7833f, 20.7728f}, {8.4173f, 20.8489f}, {8.0470f, 20.8540f},
        {6.5640f, 20.8540f}, {5.6880f, 20.0460f}, {5.0600f, 18.5410f},
        {4.8130f, 17.9340f}, {4.5430f, 17.5750f}, {4.0260f, 17.5080f},
        {3.7560f, 17.4850f}, {3.6670f, 17.3730f}, {3.6670f, 17.2380f},
        {3.6670f, 16.9680f}, {4.1170f, 16.7670f}, {4.5650f, 16.7670f},
        {5.2170f, 16.7670f}, {5.7780f, 17.1710f}, {6.3620f, 18.0020f},
        {6.8120f, 18.6530f}, {7.2830f, 18.9450f}, {7.8450f, 18.9450f},
        {8.4060f, 18.9450f}, {8.7650f, 18.7430f}, {9.2820f, 18.2260f},
        {9.6640f, 17.8450f}, {9.9560f, 17.5080f}, {10.2260f, 17.2830f},
    };
    Gdiplus::GraphicsPath path;
    path.AddBeziers(points, static_cast<INT>(std::size(points)));
    path.CloseFigure();
    Gdiplus::SolidBrush brush(ink);
    const auto saved = g.Save();
    constexpr float unit = 14.f / 24.f;
    g.ScaleTransform(unit, unit);
    g.TranslateTransform(-12.0f, -12.0f);
    g.FillPath(&brush, &path);
    g.Restore(saved);
}

enum class Tool { Capture, Settings, Update, GitHub, Search, Chevron, Check, Pin, Favorite, Add };

// One 16-unit drawing grid. Host button padding, row height and hit targets
// must not change the visual weight. Only the display DPI scales the strokes.
inline void draw_at(HDC dc, float cx, float cy, Tool kind, COLORREF ink, int dpi, bool active = false) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.TranslateTransform(cx, cy);
    const float scale = (dpi > 0 ? dpi : 96) / 96.f;
    g.ScaleTransform(scale, scale);
    const auto color = ui_color(ink);
    Gdiplus::Pen pen(color, kUiIconStroke);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    using Gdiplus::PointF;
    switch (kind) {
    case Tool::Search:
        g.DrawEllipse(&pen, -6.75f, -6.75f, 10.5f, 10.5f);
        g.DrawLine(&pen, 2.25f, 2.25f, 6.75f, 6.75f);
        break;
    case Tool::Capture: {
        Gdiplus::GraphicsPath frame;
        frame.AddArc(-7.f, -4.f, 4.f, 4.f, 180.f, 90.f);
        const PointF top[]{{-5,-4}, {-3.5f,-4}, {-2.25f,-6}, {2.25f,-6}, {3.5f,-4}, {5,-4}};
        frame.AddLines(top, static_cast<INT>(std::size(top)));
        frame.AddArc(3.f, -4.f, 4.f, 4.f, 270.f, 90.f);
        frame.AddArc(3.f, 2.f, 4.f, 4.f, 0.f, 90.f);
        frame.AddArc(-7.f, 2.f, 4.f, 4.f, 90.f, 90.f);
        frame.CloseFigure();
        g.DrawPath(&pen, &frame);
        g.DrawEllipse(&pen, -2.5f, -1.5f, 5.f, 5.f);
        break;
    }
    case Tool::Settings:
        for (float sign : {-1.f, 1.f}) {
            const float x = sign * 3.f, y = sign * 3.5f;
            g.DrawLine(&pen, -7.f, y, x - 2.25f, y);
            g.DrawLine(&pen, x + 2.25f, y, 7.f, y);
            g.DrawEllipse(&pen, x - 2.25f, y - 2.25f, 4.5f, 4.5f);
        }
        break;
    case Tool::Chevron: {
        const PointF v[]{{-3.5f,-1.75f}, {0,1.75f}, {3.5f,-1.75f}};
        g.DrawLines(&pen, v, 3);
        break;
    }
    case Tool::Check: {
        const PointF tick[]{{-3.5f,0}, {-1,2.5f}, {3.5f,-2.5f}};
        g.DrawLines(&pen, tick, 3);
        break;
    }
    case Tool::Pin:
    case Tool::Favorite: {
        // State is visible even on the blue selection, where both use white ink.
        const bool pin = kind == Tool::Pin;
        const PointF tack[]{{-4,-6}, {4,-6}, {2.5f,-4}, {2.5f,0}, {5,2}, {-5,2}, {-2.5f,0}, {-2.5f,-4}};
        const PointF star[]{{0,-7}, {2.2f,-2.5f}, {7,-1.8f}, {3.5f,1.65f}, {4.3f,6.5f},
                            {0,4.2f}, {-4.3f,6.5f}, {-3.5f,1.65f}, {-7,-1.8f}, {-2.2f,-2.5f}};
        if (pin) g.RotateTransform(40.f);
        const auto* path = pin ? tack : star;
        const int count = static_cast<int>(pin ? std::size(tack) : std::size(star));
        if (active) {
            Gdiplus::SolidBrush fill(color);
            g.FillPolygon(&fill, path, count);
        }
        g.DrawPolygon(&pen, path, count);
        if (pin) g.DrawLine(&pen, 0.f, 2.f, 0.f, 7.5f);
        break;
    }
    case Tool::Add: {
        // Fill the outlined stroke: a GDI+ pen on a straight axis can snap
        // to one device pixel even when the requested width is 1.4 (125%).
        constexpr float span = 5.5f, d = kUiIconStroke, r = d * .5f;
        Gdiplus::GraphicsPath cross(Gdiplus::FillModeWinding);
        cross.AddArc(-span-r, -r, d, d, 90.f, 180.f);
        cross.AddArc( span-r, -r, d, d, 270.f, 180.f);
        cross.CloseFigure();
        cross.AddArc(-r, -span-r, d, d, 180.f, 180.f);
        cross.AddArc(-r,  span-r, d, d, 0.f, 180.f);
        cross.CloseFigure();
        Gdiplus::SolidBrush fill(color);
        g.FillPath(&fill, &cross);
        break;
    }
    case Tool::Update: {
        g.DrawArc(&pen, -6.f, -6.f, 12.f, 12.f, 14.f, 316.f);
        const PointF tip[]{{5.25f,-7}, {5.25f,-3}, {1.25f,-3}};
        g.DrawLines(&pen, tip, 3);
        break;
    }
    case Tool::GitHub:
        github(g, color); // Official silhouette, slightly inset to balance the lighter outlines.
        break;
    }
}

inline void draw(HDC dc, const RECT& rect, Tool kind, COLORREF ink, int dpi, bool active = false) {
    if (IsRectEmpty(&rect)) return;
    draw_at(dc, (rect.left + rect.right) * .5f, (rect.top + rect.bottom) * .5f, kind, ink, dpi, active);
}

} // namespace xfx::icons
