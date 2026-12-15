// Included before PluginState. Reuse memory surfaces across paints, never host HDCs.
#pragma once
struct PaintBuffer {
    HDC memory=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ original=nullptr;
    int width=0,height=0;
    bool busy=false;
    bool needs_clear=true; // survives failed SaveDC/clip setup and idle-owner handoff
    struct Face { RECT rect; std::wstring text; };
    std::optional<Face> face; // only static buttons and closed dropdowns
    PaintBuffer()=default;
    PaintBuffer(const PaintBuffer&)=delete;
    PaintBuffer& operator=(const PaintBuffer&)=delete;
    ~PaintBuffer(){reset();}
    void reset() {
        face.reset();
        if(memory && original)SelectObject(memory,original);
        if(bitmap)DeleteObject(bitmap);
        if(memory)DeleteDC(memory);
        memory=nullptr;bitmap=nullptr;original=nullptr;width=height=0;needs_clear=true;
    }
    bool ensure(HDC target,int requested_width,int requested_height) {
        if(memory && width>=requested_width && height>=requested_height)return true;
        // High-water size avoids reallocating for alternating small dirty regions.
        requested_width=(std::max)(width,requested_width);
        requested_height=(std::max)(height,requested_height);
        // Allocate a complete replacement first; an allocation failure retains the old cache.
        HDC next=CreateCompatibleDC(target);
        HBITMAP next_bitmap=next?CreateCompatibleBitmap(target,requested_width,requested_height):nullptr;
        if(!next || !next_bitmap){if(next_bitmap)DeleteObject(next_bitmap);if(next)DeleteDC(next);return false;}
        const auto next_original=SelectObject(next,next_bitmap);
        if(!next_original || next_original==HGDI_ERROR){DeleteObject(next_bitmap);DeleteDC(next);return false;}
#ifdef XFX_CONSOLE_TEST
        ++g_test_paint_buffer_allocations;
#endif
        reset();memory=next;bitmap=next_bitmap;original=next_original;width=requested_width;height=requested_height;
        return true;
    }
};
