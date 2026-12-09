// Plugin-owned dropdown surface. Native ComboBox stays the data/selection model;
// its ComboLBox is never shown, avoiding a second, system-animated paint owner.
#pragma once
namespace combo_surface {
constexpr wchar_t property[]=L"XFXOwnedComboSurface";
constexpr wchar_t klass[]=L"XFXOwnedComboSurfaceWindow";
struct State {
    HWND combo{}, window{};
    std::vector<std::wstring> labels;
    int selected=0, opened_selection=CB_ERR, top=0, rows=0, row_height=26, padding=4, wheel=0;
    bool closing=false, pressed=false, managed=false;
};
HWND window(HWND combo){return reinterpret_cast<HWND>(GetPropW(combo,property));}
State* state(HWND popup){return reinterpret_cast<State*>(GetWindowLongPtrW(popup,GWLP_USERDATA));}
void notify(HWND combo,int code) {
    if(IsWindow(combo))SendMessageW(GetParent(combo),WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(combo),code),reinterpret_cast<LPARAM>(combo));
}
void close(HWND popup,bool commit,bool notifications=true) {
    if(!IsWindow(popup))return;
    auto* s=state(popup);if(!s || s->closing)return;
    s->closing=true;const HWND combo=s->combo;const int selected=s->selected;
    const bool changed=commit && selected!=s->opened_selection;
    if(window(combo)==popup)RemovePropW(combo,property);
    // ReleaseCapture/DestroyWindow can reenter close or destroy either HWND. Never
    // dereference State after releasing capture, and publish only after closing.
    if(GetCapture()==popup)ReleaseCapture();
    if(IsWindow(popup))ShowWindow(popup,SW_HIDE);
    if(IsWindow(popup))DestroyWindow(popup);
    if(!IsWindow(combo))return;
    bool published=false;
    if(changed && SendMessageW(combo,CB_GETCURSEL,0,0)!=selected && IsWindow(combo))
        published=SendMessageW(combo,CB_SETCURSEL,selected,0)!=CB_ERR;
    // Returning to the opening value is a no-op, not a settings write/rebuild.
    // Keep the end/close notifications even when no selection was published.
    if(notifications) {
        if(published)notify(combo,CBN_SELCHANGE);
        notify(combo,commit?CBN_SELENDOK:CBN_SELENDCANCEL);
        notify(combo,CBN_CLOSEUP);
    }
    if(IsWindow(combo))InvalidateRect(combo,nullptr,FALSE);
}
void select(State& s,int index) {
    s.selected=(std::max)(0,(std::min)(index,static_cast<int>(s.labels.size())-1));
    if(s.selected<s.top)s.top=s.selected;
    if(s.selected>=s.top+s.rows)s.top=s.selected-s.rows+1;
    InvalidateRect(s.window,nullptr,FALSE);
}
int hit(const State& s,POINT point) {
    RECT r{};GetClientRect(s.window,&r);
    if(point.x<s.padding || point.x>=r.right-s.padding || point.y<s.padding || point.y>=r.bottom-s.padding)return -1;
    const int index=s.top+(point.y-s.padding)/s.row_height;
    return index>=0 && index<static_cast<int>(s.labels.size())?index:-1;
}
void paint(State& s,HDC dc) {
    RECT box{};GetClientRect(s.window,&box);
    FillRect(dc,&box,g_state->input_brush);
    xfx::paint_round_rect(dc,box,colors().input,static_cast<float>(ui_px(6)),colors().divider);
    const int saved=SaveDC(dc);SelectObject(dc,g_state->font);SetBkMode(dc,TRANSPARENT);
    for(int visible=0;visible<s.rows;++visible) {
        const int index=s.top+visible;if(index>=static_cast<int>(s.labels.size()))break;
        RECT row{s.padding,s.padding+visible*s.row_height,box.right-s.padding,s.padding+(visible+1)*s.row_height};
        const bool selected=index==s.selected;
        if(selected)xfx::paint_round_rect(dc,row,colors().selected,static_cast<float>(ui_px(4)),std::nullopt);
        row.left+=ui_px(8);row.right-=ui_px(10);
        SetTextColor(dc,selected?colors().selected_text:colors().text);
        DrawTextW(dc,s.labels[index].c_str(),-1,&row,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    }
    // Quiet scroll thumb, not a system-white nonclient scrollbar.
    if(s.labels.size()>static_cast<size_t>(s.rows)) {
        const int track=box.bottom-2*s.padding;
        const int height=(std::max)(ui_px(12),track*s.rows/static_cast<int>(s.labels.size()));
        const int y=s.padding+(track-height)*s.top/(static_cast<int>(s.labels.size())-s.rows);
        RECT thumb{box.right-ui_px(4),y,box.right-ui_px(2),y+height};
        xfx::paint_round_rect(dc,thumb,colors().muted,1.0f,std::nullopt);
    }
    if(saved)RestoreDC(dc,saved);
}
bool key(HWND popup,WPARAM vk) {
    auto* s=state(popup);if(!s)return false;
    switch(vk) {
    case VK_ESCAPE:case VK_F4:close(popup,false);return true;
    case VK_RETURN:case VK_SPACE:close(popup,true);return true;
    case VK_TAB:close(popup,false);return false;
    case VK_DOWN:select(*s,s->selected+1);return true;
    case VK_UP:select(*s,s->selected-1);return true;
    case VK_HOME:select(*s,0);return true;
    case VK_END:select(*s,static_cast<int>(s->labels.size())-1);return true;
    case VK_NEXT:select(*s,s->selected+s->rows);return true;
    case VK_PRIOR:select(*s,s->selected-s->rows);return true;
    }
    return false;
}
LRESULT CALLBACK proc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    if(message==WM_NCCREATE) {
        auto* s=static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        s->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));return TRUE;
    }
    auto* s=state(hwnd);if(!s)return DefWindowProcW(hwnd,message,wp,lp);
    switch(message) {
    case WM_NCDESTROY: {
        if(window(s->combo)==hwnd)RemovePropW(s->combo,property);
        release_paint_surface(hwnd);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);if(s->managed)delete s;return DefWindowProcW(hwnd,message,wp,lp);
    }
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};HDC target=BeginPaint(hwnd,&ps);RECT r{};GetClientRect(hwnd,&r);
        {BufferedSurface frame(target,r,hwnd);paint(*s,frame.dc());}
        EndPaint(hwnd,&ps);return 0;
    }
    case WM_PRINTCLIENT:paint(*s,reinterpret_cast<HDC>(wp));return 0;
    case WM_KEYDOWN:case WM_SYSKEYDOWN:if(key(hwnd,wp))return 0;break;
    case WM_MOUSEMOVE: {
        const int row=hit(*s,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        if(row>=0 && row!=s->selected)select(*s,row);return 0;
    }
    case WM_LBUTTONDOWN:case WM_RBUTTONDOWN: {
        const int row=hit(*s,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        if(row<0){close(hwnd,false);return 0;}s->pressed=true;select(*s,row);return 0;
    }
    case WM_LBUTTONUP: {
        const int row=hit(*s,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        // Opening mouse-up outside the popup must not immediately close it.
        if(row>=0){select(*s,row);close(hwnd,true);}else if(s->pressed)close(hwnd,false);return 0;
    }
    case WM_MOUSEWHEEL: {
        s->wheel+=GET_WHEEL_DELTA_WPARAM(wp);
        while(std::abs(s->wheel)>=WHEEL_DELTA) {
            const int direction=s->wheel>0?-1:1;s->wheel+=direction*WHEEL_DELTA;
            s->top=(std::max)(0,(std::min)(s->top+direction*3,static_cast<int>(s->labels.size())-s->rows));
        }
        InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_CAPTURECHANGED:if(!s->closing)close(hwnd,false);return 0;
    case WM_CANCELMODE:case WM_CLOSE:close(hwnd,false);return 0;
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}
bool open(HWND combo) {
    if(window(combo))return true;
    if(!IsWindowVisible(combo)||!IsWindowEnabled(combo))return false;
    auto s=std::make_unique<State>();s->combo=combo;
    const int count=static_cast<int>(SendMessageW(combo,CB_GETCOUNT,0,0));if(count<=0)return false;
    for(int i=0;i<count;++i) {
        const int length=static_cast<int>(SendMessageW(combo,CB_GETLBTEXTLEN,i,0));if(length<0 || length>32768)return false;
        std::wstring label(static_cast<size_t>(length)+1,L'\0');SendMessageW(combo,CB_GETLBTEXT,i,reinterpret_cast<LPARAM>(label.data()));label.resize(length);s->labels.push_back(std::move(label));
    }
    s->opened_selection=static_cast<int>(SendMessageW(combo,CB_GETCURSEL,0,0));
    s->selected=(std::max)(0,s->opened_selection);
    s->row_height=ui_px(28);s->padding=ui_px(4);
    RECT face{};GetWindowRect(combo,&face);MONITORINFO monitor{sizeof(monitor)};
    if(!GetMonitorInfoW(MonitorFromWindow(combo,MONITOR_DEFAULTTONEAREST),&monitor))return false;
    const int available=(std::max)(static_cast<int>(monitor.rcWork.bottom-face.bottom),static_cast<int>(face.top-monitor.rcWork.top));
    s->rows=(std::max)(1,(std::min)({count,10,(available-2*s->padding)/s->row_height}));
    const int height=s->rows*s->row_height+2*s->padding;
    const int width=(std::min)(static_cast<int>(face.right-face.left),static_cast<int>(monitor.rcWork.right-monitor.rcWork.left));
    const int x=(std::max)(static_cast<int>(monitor.rcWork.left),(std::min)(static_cast<int>(face.left),static_cast<int>(monitor.rcWork.right)-width));
    const int y=face.bottom+height<=monitor.rcWork.bottom?face.bottom:(std::max)(monitor.rcWork.top,face.top-height);
    s->top=(std::max)(0,(std::min)(s->selected-s->rows+1,count-s->rows));
    WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=klass;
    // No CS_DROPSHADOW, system background brush, native frame, or animation owner.
    RegisterClassExW(&wc);
    HWND popup=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,klass,L"选项",WS_POPUP,x,y,width,height,GetParent(combo),nullptr,wc.hInstance,s.get());
    if(!popup)return false;
    s->managed=true;s.release();
    if(!SetPropW(combo,property,popup)){DestroyWindow(popup);return false;}
    HRGN region=CreateRoundRectRgn(0,0,width+1,height+1,ui_px(12),ui_px(12));if(region && !SetWindowRgn(popup,region,FALSE))DeleteObject(region);
    // First complete client paint is prepared before revealing this surface.
    InvalidateRect(popup,nullptr,FALSE);SendMessageW(popup,WM_PAINT,0,0);
    ShowWindow(popup,SW_SHOWNOACTIVATE);UpdateWindow(popup);SetCapture(popup);notify(combo,CBN_DROPDOWN);return true;
}
} // namespace combo_surface
