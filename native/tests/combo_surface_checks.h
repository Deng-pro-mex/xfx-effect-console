#pragma once
namespace owned_combo_checks {
struct Trace {
    HWND combo{}, parent{}, popup{};
    int set_selection=0;
    bool closed_before_notify=true;
    std::vector<int> codes;
    static LRESULT CALLBACK combo_proc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto& trace=*reinterpret_cast<Trace*>(data);
        if(message==CB_SETCURSEL)++trace.set_selection;
        return DefSubclassProc(hwnd,message,wp,lp);
    }
    static LRESULT CALLBACK parent_proc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto& trace=*reinterpret_cast<Trace*>(data);
        if(message==WM_COMMAND && reinterpret_cast<HWND>(lp)==trace.combo) {
            const int code=HIWORD(wp);
            const bool ending=code==CBN_SELCHANGE || code==CBN_SELENDOK || code==CBN_SELENDCANCEL || code==CBN_CLOSEUP;
            if(code==CBN_DROPDOWN || ending)trace.codes.push_back(code);
            if(code==CBN_DROPDOWN)trace.popup=combo_surface::window(trace.combo);
            if(ending) {
                trace.closed_before_notify=trace.closed_before_notify && !IsWindow(trace.popup) && !combo_surface::window(trace.combo);
                // A handler closing the old surface again must not republish anything.
                combo_surface::close(trace.popup,true);
            }
        }
        return DefSubclassProc(hwnd,message,wp,lp);
    }
    explicit Trace(HWND control):combo(control),parent(GetParent(control)) {
        const auto id=reinterpret_cast<UINT_PTR>(this);
        interaction_require(SetWindowSubclass(combo,combo_proc,id,reinterpret_cast<DWORD_PTR>(this))!=FALSE,"could not observe combo selection writes");
        interaction_require(SetWindowSubclass(parent,parent_proc,id,reinterpret_cast<DWORD_PTR>(this))!=FALSE,"could not observe combo notifications");
    }
    ~Trace() {
        const auto id=reinterpret_cast<UINT_PTR>(this);
        if(IsWindow(combo))RemoveWindowSubclass(combo,combo_proc,id);
        if(IsWindow(parent))RemoveWindowSubclass(parent,parent_proc,id);
    }
    void reset(){set_selection=0;codes.clear();popup=nullptr;closed_before_notify=true;}
    void require_end(bool commit,bool changed) const {
        const std::vector<int> expected=changed
            ?std::vector<int>{CBN_DROPDOWN,CBN_SELCHANGE,CBN_SELENDOK,CBN_CLOSEUP}
            :std::vector<int>{CBN_DROPDOWN,commit?CBN_SELENDOK:CBN_SELENDCANCEL,CBN_CLOSEUP};
        if (codes != expected) {
            std::cerr << "combo=" << GetDlgCtrlID(combo) << " commit=" << commit << " changed=" << changed << " codes:";
            for (int code : codes) std::cerr << " " << code;
            std::cerr << "\n";
        }
        interaction_require(codes==expected,"owned combo notification order/count changed");
        interaction_require(closed_before_notify,"owned combo notified before its popup was destroyed");
    }
};
static void choose(HWND combo,int index) {
    SendMessageW(combo,WM_KEYDOWN,VK_HOME,0);
    for (int i = 1; i <= index; ++i) {
        SendMessageW(combo, WM_KEYDOWN, VK_DOWN, 0);
    }
}
} // namespace owned_combo_checks
static void check_owned_combo_surfaces(const fs::path& directory) {
    assert(ensure_settings_controls(g_state->window)); // initialize before the HWND initializer-list is evaluated
    const auto saved=g_state->settings;
    for(bool light:{false,true}) {
        set_light_theme(light);
        for(HWND combo:{g_state->filter,g_state->light_theme,g_state->outside_combo,g_state->ime_mode_combo,g_state->hotkey_combo,g_state->slot_row_key,g_state->result_digit_key}) {
            const bool settings=combo!=g_state->filter;
            if(g_state->settings_visible!=settings){SendMessageW(g_state->window,WM_COMMAND,kPreferencesId,0);pump();}
            const auto original=SendMessageW(combo,CB_GETCURSEL,0,0);
            interaction_require(original>=0,"owned combo fixture has no original selection");
            const int count=static_cast<int>(SendMessageW(combo,CB_GETCOUNT,0,0));
            owned_combo_checks::Trace trace(combo);
            // Enter, navigate away/back then Enter, and mouse commit of the original
            // row must neither rewrite the native model nor trigger a settings save.
            for(int mode=0;mode<3;++mode) {
                SetFocus(combo);trace.reset();const auto writes=g_test_settings_write_count;
                SendMessageW(combo,CB_SHOWDROPDOWN,TRUE,0);
                const HWND popup=combo_surface::window(combo);
                interaction_require(IsWindowVisible(popup),"no-op commit popup did not open");
                interaction_require(combo_surface::state(popup)->opened_selection==original,"opening selection was not captured");
                if(mode==1) {
                    owned_combo_checks::choose(combo,(static_cast<int>(original)+1)%count);
                    owned_combo_checks::choose(combo,static_cast<int>(original));
                }
                if(mode==2) {
                    const auto* s=combo_surface::state(popup);
                    const LPARAM point=MAKELPARAM(s->padding+ui_px(8),s->padding+(s->selected-s->top)*s->row_height+s->row_height/2);
                    SendMessageW(popup,WM_LBUTTONDOWN,MK_LBUTTON,point);SendMessageW(popup,WM_LBUTTONUP,0,point);
                } else SendMessageW(combo,WM_KEYDOWN,VK_RETURN,0);
                interaction_require(!IsWindow(popup) && !combo_surface::window(combo) && GetCapture()!=popup,"no-op commit left an owned popup or capture");
                interaction_require(SendMessageW(combo,CB_GETCURSEL,0,0)==original && trace.set_selection==0,"original-value commit rewrote the native selection");
                interaction_require(g_test_settings_write_count==writes,"original-value commit saved settings");
                trace.require_end(true,false);
            }
            for(int cycle=0;cycle<6;++cycle) {
                SetFocus(combo);trace.reset();const auto writes=g_test_settings_write_count;
                if(cycle%3==0)SendMessageW(combo,CB_SHOWDROPDOWN,TRUE,0);
                else if(cycle%3==1)SendMessageW(combo,WM_KEYDOWN,VK_F4,0);
                else SendMessageW(combo,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(10,10));
                const HWND popup=combo_surface::window(combo);
                interaction_require(IsWindowVisible(popup),"plugin dropdown did not open");
                COMBOBOXINFO native{sizeof(native)};GetComboBoxInfo(combo,&native);
                interaction_require(!IsWindowVisible(native.hwndList),"native animated ComboLBox still visible");
                interaction_require(popup_checks::rounded(popup),"owned popup missing rounded region");
                // No forced NCPAINT/UpdateWindow before sampling. The open contract owns first paint.
                HDC dc=GetDC(popup);RECT r{};GetClientRect(popup,&r);
                const COLORREF pixel=GetPixel(dc,r.right/2,ui_px(2));ReleaseDC(popup,dc);
                interaction_require(pixel==colors().input,"first popup frame was not fully themed");
                if(cycle==0 && combo==g_state->hotkey_combo)save_test_preview(popup,directory/(light?L"owned-dropdown-light.png":L"owned-dropdown-dark.png"));
                SendMessageW(combo,WM_KEYDOWN,VK_DOWN,0);
                if(cycle%2)SendMessageW(popup,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(-10,-10));
                else SendMessageW(combo,WM_KEYDOWN,VK_ESCAPE,0);
                interaction_require(!IsWindow(popup) && !SendMessageW(combo,CB_GETDROPPEDSTATE,0,0),"popup close left a visible window");
                interaction_require(GetCapture()!=popup && SendMessageW(combo,CB_GETCURSEL,0,0)==original,"cancel changed selection or leaked capture");
                interaction_require(trace.set_selection==0 && g_test_settings_write_count==writes,"cancel rewrote selection or saved settings");
                trace.require_end(false,false);
                pump();
            }
        }
    }
    // A real settings change must still reach the native model and save once.
    if(!g_state->settings_visible)SendMessageW(g_state->window,WM_COMMAND,kPreferencesId,0);
    {
        const HWND combo=g_state->ime_mode_combo;SetFocus(combo);
        const int original=static_cast<int>(SendMessageW(combo,CB_GETCURSEL,0,0));
        const int count=static_cast<int>(SendMessageW(combo,CB_GETCOUNT,0,0));
        interaction_require(original>=0 && count>1,"changed-selection fixture is incomplete");
        owned_combo_checks::Trace trace(combo);
        for(int target:{(original+1)%count,original}) {
            trace.reset();const auto writes=g_test_settings_write_count;
            SendMessageW(combo,CB_SHOWDROPDOWN,TRUE,0);
            interaction_require(IsWindowVisible(combo_surface::window(combo)),"changed-selection popup did not open");
            owned_combo_checks::choose(combo,target);SendMessageW(combo,WM_KEYDOWN,VK_RETURN,0);
            interaction_require(trace.set_selection==1 && SendMessageW(combo,CB_GETCURSEL,0,0)==target,"real commit did not publish exactly one native selection write");
            interaction_require(static_cast<int>(g_state->settings.ime_mode)==target && g_test_settings_write_count==writes+1,"real commit did not save the changed setting once");
            trace.require_end(true,true);
        }
    }
    if(g_state->settings_visible)SendMessageW(g_state->window,WM_COMMAND,kPreferencesId,0);
    SetFocus(g_state->filter);SendMessageW(g_state->filter,CB_SHOWDROPDOWN,TRUE,0);
    SendMessageW(g_state->filter,WM_KEYDOWN,VK_HOME,0);SendMessageW(g_state->filter,WM_KEYDOWN,VK_DOWN,0);SendMessageW(g_state->filter,WM_KEYDOWN,VK_RETURN,0);
    interaction_require(SendMessageW(g_state->filter,CB_GETCURSEL,0,0)==1,"keyboard commit did not publish selection");
    SendMessageW(g_state->filter,WM_SYSKEYDOWN,VK_DOWN,0);
    interaction_require(combo_surface::window(g_state->filter)!=nullptr,"Alt+Down failed to open");
    SendMessageW(g_state->filter,WM_SYSKEYDOWN,VK_UP,0);
    interaction_require(!combo_surface::window(g_state->filter),"Alt+Up failed to close");
    SendMessageW(g_state->filter,WM_KEYDOWN,VK_SPACE,0);SendMessageW(g_state->filter,WM_CHAR,VK_SPACE,0);
    interaction_require(combo_surface::window(g_state->filter)!=nullptr,"translated Space closed or reopened popup");
    SendMessageW(g_state->filter,WM_KEYDOWN,VK_RETURN,0);SendMessageW(g_state->filter,WM_CHAR,VK_RETURN,0);
    interaction_require(!combo_surface::window(g_state->filter),"translated Enter reopened popup");
    g_state->settings=saved;xfx::SettingsStore::save(g_test_settings_path,saved);
    std::cout<<"PASS owned popup checks: 84 themed cancel cycles, 42 original-value commits without native selection/settings writes, changed selection saves once, ordered end/close notifications and reentrant close; compositor/AE physical input not verified\n";
}
