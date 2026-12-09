#pragma once

namespace popup_checks {
struct Probe { HMENU root{}, child{}; HWND root_window{}, child_window{}; int ticks=0; bool root_round=false,child_round=false,repaired=false; fs::path screenshot; };
static Probe probe;
static HWND find_menu(HMENU menu) {
    struct Search {HMENU menu; HWND window{};} search{menu};
    EnumThreadWindows(GetCurrentThreadId(),[](HWND hwnd,LPARAM raw)->BOOL {
        auto* s=reinterpret_cast<Search*>(raw);MENUBARINFO info{sizeof(info)};wchar_t name[32]{};
        if(IsWindowVisible(hwnd)&&GetClassNameW(hwnd,name,32)&&wcscmp(name,L"#32768")==0&&
            GetMenuBarInfo(hwnd,OBJID_CLIENT,0,&info)&&info.hMenu==s->menu){s->window=hwnd;return FALSE;}return TRUE;
    },reinterpret_cast<LPARAM>(&search));return search.window;
}
static bool rounded(HWND hwnd) {
    HRGN r=CreateRectRgn(0,0,0,0);RECT b{};
    const bool ok=hwnd&&GetWindowRect(hwnd,&b)&&GetWindowRgn(hwnd,r)!=ERROR&&
        !PtInRegion(r,0,0)&&PtInRegion(r,(b.right-b.left)/2,(b.bottom-b.top)/2);
    DeleteObject(r);return ok;
}
static void CALLBACK sample_menu(HWND,UINT,UINT_PTR timer,DWORD) {
    if(++probe.ticks>100){KillTimer(nullptr,timer);EndMenu();return;}
    if(!probe.root_window) {
        probe.root_window=find_menu(probe.root);if(!probe.root_window)return;
        probe.root_round=rounded(probe.root_window);
        RECT b{};GetWindowRect(probe.root_window,&b);
        SetWindowRgn(probe.root_window,CreateRectRgn(0,0,b.right-b.left,b.bottom-b.top),FALSE);
        WINDOWPOS pos{probe.root_window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER};
        SendMessageW(probe.root_window,WM_WINDOWPOSCHANGED,0,reinterpret_cast<LPARAM>(&pos));
        probe.repaired=rounded(probe.root_window);
        SetWindowPos(probe.root_window,nullptr,0,0,b.right-b.left+18,b.bottom-b.top+4,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        probe.repaired=probe.repaired&&rounded(probe.root_window);
        PostMessageW(probe.root_window,WM_KEYDOWN,VK_DOWN,0);PostMessageW(probe.root_window,WM_KEYDOWN,VK_RIGHT,0);
        return;
    }
    probe.child_window=find_menu(probe.child);
    if(probe.child_window){
        probe.child_round=rounded(probe.child_window);
        if(!probe.screenshot.empty())save_test_preview(probe.child_window,probe.screenshot);
        KillTimer(nullptr,timer);EndMenu();
    }
}
}
static void check_production_popup_frames(const fs::path& directory) {
    using namespace popup_checks;
    HMENU root=CreatePopupMenu(),child=CreatePopupMenu();
    AppendMenuW(child,MF_STRING,51,L"整行绑定到第 1 格");AppendMenuW(child,MF_STRING,52,L"整行绑定到第 2 格");
    AppendMenuW(root,MF_POPUP,reinterpret_cast<UINT_PTR>(child),L"绑定到第一排快捷槽");AppendMenuW(root,MF_STRING,60,L"取消置顶排序");
    probe={};probe.root=root;probe.child=child;probe.screenshot=directory/L"rounded-context-child.png";
    const auto timer=SetTimer(nullptr,0,15,sample_menu);interaction_require(timer!=0,"menu probe timer failed");
    RECT owner{};GetWindowRect(g_state->window,&owner);
    xfx::track_themed_popup(root,TPM_RETURNCMD|TPM_NONOTIFY,owner.left+30,owner.top+40,g_state->window,colors(),g_state->font);
    KillTimer(nullptr,timer);DestroyMenu(root);
    interaction_require(probe.root_round,"production TPM_NONOTIFY root popup remained square");
    interaction_require(probe.repaired,"same-bounds rectangular region was incorrectly cached as rounded");
    interaction_require(probe.child_round,"production submenu was not rounded without WM_INITMENUPOPUP");
    std::cout<<"PASS production popup root/submenu rounding and same-bounds region repair\n";
}
static void check_rapid_combo_frames(const fs::path& directory) {
    assert(ensure_settings_controls(g_state->window)); // snapshot only real HWNDs, never null lazy fields
    set_light_theme(false);
    for(HWND combo:{g_state->filter,g_state->light_theme,g_state->ime_mode_combo,g_state->hotkey_combo,g_state->slot_row_key,g_state->result_digit_key}) {
        const bool want_settings=combo!=g_state->filter;
        if(g_state->settings_visible!=want_settings){SendMessageW(g_state->window,WM_COMMAND,kPreferencesId,0);pump_for(240);}
        for(int cycle=0;cycle<8;++cycle){
            SendMessageW(combo,CB_SHOWDROPDOWN,TRUE,0);pump();
            COMBOBOXINFO info{sizeof(info)};interaction_require(GetComboBoxInfo(combo,&info)!=FALSE,"missing combo list");
            interaction_require(!IsWindowVisible(info.hwndList),"system-animated list unexpectedly visible");
            info.hwndList=combo_surface::window(combo);
            interaction_require(IsWindowVisible(info.hwndList)!=FALSE,"dropdown failed to open");
            RECT window{};GetWindowRect(info.hwndList,&window);HRGN region=CreateRectRgn(0,0,0,0);
            interaction_require(GetWindowRgn(info.hwndList,region)!=ERROR&&!PtInRegion(region,0,0),"popup window frame is not rounded");DeleteObject(region);
            HDC dc=GetWindowDC(info.hwndList);const auto edge=GetPixel(dc,1,(window.bottom-window.top)/2);ReleaseDC(info.hwndList,dc);
            interaction_require(edge!=CLR_INVALID && !(GetRValue(edge)>220&&GetGValue(edge)>220&&GetBValue(edge)>220),"native white nonclient frame leaked into dark popup");
            if(cycle==0&&combo==g_state->hotkey_combo)save_test_preview(info.hwndList,directory/L"rapid-dropdown-dark.png");
            SendMessageW(combo,CB_SHOWDROPDOWN,FALSE,0);pump();
            interaction_require(!SendMessageW(combo,CB_GETDROPPEDSTATE,0,0),"dropdown failed to close");
        }
    }
    std::cout<<"PASS 48 rapid owned combo cycles: six controls, visible rows, themed edges and rounded window bounds without forced repaint\n";
}
