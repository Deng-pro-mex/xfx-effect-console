#pragma once
namespace actual_menu_checks {
static std::vector<std::wstring> labels;
static bool rounded=false,nested=false;
static int ticks=0;
static bool sampled=false;
static fs::path screenshot;
static void CALLBACK sample(HWND,UINT,UINT_PTR timer,DWORD) {
    if(sampled)return;
    if(++ticks>100){KillTimer(nullptr,timer);EndMenu();return;}
    HWND popup{};
    EnumThreadWindows(GetCurrentThreadId(),[](HWND hwnd,LPARAM result)->BOOL {
        wchar_t name[32]{};if(IsWindowVisible(hwnd)&&GetClassNameW(hwnd,name,32)&&wcscmp(name,L"#32768")==0){*reinterpret_cast<HWND*>(result)=hwnd;return FALSE;}return TRUE;
    },reinterpret_cast<LPARAM>(&popup));
    if(!popup)return;
    MENUBARINFO bar{sizeof(bar)};if(!GetMenuBarInfo(popup,OBJID_CLIENT,0,&bar))return;
    // save_test_preview pumps messages: disarm before capture and reject reentry.
    sampled=true;KillTimer(nullptr,timer);
    rounded=popup_checks::rounded(popup);
    for(int i=0;i<GetMenuItemCount(bar.hMenu);++i) {
        wchar_t text[256]{};MENUITEMINFOW item{sizeof(item)};item.fMask=MIIM_STRING|MIIM_SUBMENU|MIIM_STATE|MIIM_FTYPE;item.dwTypeData=text;item.cch=255;
        GetMenuItemInfoW(bar.hMenu,i,TRUE,&item);
        if(!(item.fType&MFT_SEPARATOR) && !(item.fState&MFS_DISABLED))labels.push_back(text);
        nested|=item.hSubMenu!=nullptr;
    }
    if(!screenshot.empty())save_test_preview(popup,screenshot);
    KillTimer(nullptr,timer);EndMenu();
}
}
static void check_actual_context_menus(const fs::path& directory) {
    using namespace actual_menu_checks;
    const auto saved=g_state->settings;g_state->settings.show_slot_row=true;
    SetWindowTextW(g_state->search,L"fg");populate_results();SendMessageW(g_state->results,LB_SETCURSEL,0,0);
    for(bool light:{false,true})for(int kind=0;kind<5;++kind) {
        set_light_theme(light);labels.clear();rounded=false;nested=false;ticks=0;sampled=false;
        screenshot=directory/(L"actual-menu-"+std::to_wstring(kind)+(light?L"-light.png":L"-dark.png"));
        const auto timer=SetTimer(nullptr,0,15,sample);interaction_require(timer!=0,"context probe timer failed");
        POINT point{};GetCursorPos(&point);RECT window{};GetWindowRect(g_state->window,&window);point={window.left+30,window.top+70};
        if(kind<2){g_state->settings.slots[0]=kind?L"":L"ADBE Glo2";show_slot_menu(0,point);}
        else if(kind<4){g_state->settings.row_slots[0]=kind==3?L"":L"ADBE Glo2";show_slot_row_menu(0);}
        else show_result_menu(g_state->results,MAKELPARAM(-1,-1));
        KillTimer(nullptr,timer);
        interaction_require(rounded && !nested,"actual context menu is square or still nested");
        if(kind==0 || kind==2)interaction_require(labels==std::vector<std::wstring>{L"替换…",L"备注…",L"清空"},"occupied slot actions differ between rows");
        if(kind==1 || kind==3)interaction_require(labels==std::vector<std::wstring>{L"绑定…"},"empty slot menu is not a single bind action");
        if(kind==4)for(const auto& label:labels)interaction_require(label.find(L"绑定")==std::wstring::npos,"result menu still exposes nested binding");
    }
    g_state->settings=saved;populate_results();std::cout<<"PASS actual primary/secondary occupied/empty and keyboard result menus, dark/light, no nested binding, rounded production windows\n";
}
