#pragma once

// Standalone regression/profile definitions (--ui-update-regression, latency,
// cold-settings-open and shared invariants). Authoring does not launch UI or AE.
namespace ui_update_checks {
// Keep an independent ID list: a missing field in the production handle reset list
// must not make the regression silently stop checking that control.
static constexpr std::array<int,19> settings_only_ids{{kRefreshId,kDictionaryId,kCountId,kHotkeyLabelId,
    kHotkeyComboId,kImportId,kExportId,kImeModeId,kLightThemeId,kExportLogId,kSlotRowKeyId,kResultDigitKeyId,
    kResultDigitHintId,kSlotRowCaptionId,kResultDigitCaptionId,kLibraryCaptionId,kImeCaptionId,kThemeCaptionId,kSlotRowHintId}};
static void assert_settings_absent() {
    assert(!g_state->settings_initialized);
    for (auto target : settings_control_targets()) assert(*target==nullptr);
    for (const int id : settings_only_ids) assert(GetDlgItem(g_state->window,id)==nullptr);
}
static void assert_settings_complete(bool hidden) {
    assert(g_state->settings_initialized);
    const auto targets=settings_control_targets();
    for (size_t index=0;index<targets.size();++index) {
        const HWND control=*targets[index];
        assert(IsWindow(control) && GetParent(control)==g_state->window);
        assert(GetDlgItem(g_state->window,settings_only_ids[index])==control);
        assert(reinterpret_cast<HFONT>(SendMessageW(control,WM_GETFONT,0,0))==g_state->font);
        if (hidden) assert(!(GetWindowLongPtrW(control,GWL_STYLE)&WS_VISIBLE));
    }
    assert(SendMessageW(g_state->hotkey_combo,CB_GETCOUNT,0,0)>=static_cast<LRESULT>(kHotkeyChoices.size()));
    const auto hotkey=SendMessageW(g_state->hotkey_combo,CB_GETCURSEL,0,0);assert(hotkey!=CB_ERR);
    wchar_t label[128]{};
    assert(SendMessageW(g_state->hotkey_combo,CB_GETLBTEXT,hotkey,reinterpret_cast<LPARAM>(label))!=CB_ERR);
    assert(std::wstring(label)==g_state->settings.hotkey); // includes nonstandard stored shortcut
    assert(SendMessageW(g_state->ime_mode_combo,CB_GETCOUNT,0,0)==4);
    assert(SendMessageW(g_state->ime_mode_combo,CB_GETCURSEL,0,0)==static_cast<int>(g_state->settings.ime_mode));
    assert(SendMessageW(g_state->light_theme,CB_GETCOUNT,0,0)==3);
    assert(SendMessageW(g_state->light_theme,CB_GETCURSEL,0,0)==static_cast<int>(g_state->settings.theme_mode));
    assert(SendMessageW(g_state->slot_row_key,CB_GETCOUNT,0,0)==static_cast<LRESULT>(kShortcutChoices.size()));
    assert(SendMessageW(g_state->result_digit_key,CB_GETCOUNT,0,0)==static_cast<LRESULT>(kShortcutChoices.size()));
    assert(SendMessageW(g_state->slot_row_key,CB_GETCURSEL,0,0)==(g_state->settings.show_slot_row?modifier_combo_index(g_state->settings.slot_row_modifier):0));
    assert(SendMessageW(g_state->result_digit_key,CB_GETCURSEL,0,0)==(g_state->settings.result_digit_shortcut?modifier_combo_index(g_state->settings.result_digit_modifier):0));
    for (const auto pair : {std::pair<HWND,bool>{g_state->slot_row_key,true},{g_state->result_digit_key,false}}) {
        for (size_t index=0;index<kShortcutChoices.size();++index) {
            wchar_t text[128]{};assert(SendMessageW(pair.first,CB_GETLBTEXT,index,reinterpret_cast<LPARAM>(text))!=CB_ERR);
            std::wstring expected=kShortcutChoices[index].label;
            const bool other_enabled=pair.second?g_state->settings.result_digit_shortcut:g_state->settings.show_slot_row;
            const auto& other_modifier=pair.second?g_state->settings.result_digit_modifier:g_state->settings.slot_row_modifier;
            if (index==1) expected=L"1–9 已保留给第一排（请选择修饰键）";
            else if (index>0 && other_enabled && other_modifier==kShortcutChoices[index].modifier) expected+=L"（已被另一组使用）";
            assert(std::wstring(text)==expected);
        }
    }
    size_t effects=0,presets=0;
    for (const auto& item:g_state->catalog) {effects+=item.item_type==L"effect";presets+=item.item_type==L"preset";}
    wchar_t expected_count[128]{},actual_count[128]{};
    swprintf_s(expected_count,L"%zu 个效果  ·  %zu 个预设",effects,presets);
    GetWindowTextW(g_state->count,actual_count,128);assert(std::wstring(actual_count)==expected_count);
    for (HWND combo:{g_state->hotkey_combo,g_state->ime_mode_combo,g_state->light_theme,g_state->slot_row_key,g_state->result_digit_key}) {
        DWORD_PTR data=0;assert(GetWindowSubclass(combo,combo_face_proc,0xB005,&data));
        COMBOBOXINFO info{sizeof(info)};assert(GetComboBoxInfo(combo,&info));
        assert(IsWindow(info.hwndList) && GetPropW(info.hwndList,L"XFXComboPopupThemed"));
    }
    for (HWND button:{g_state->refresh,g_state->dictionary,g_state->import_settings,g_state->export_settings,g_state->export_log_button})
        assert(g_state->button_hovers.find(button)!=g_state->button_hovers.end());
    for (HWND tool:{g_state->refresh,g_state->dictionary,g_state->hotkey_combo,g_state->import_settings,
                   g_state->export_settings,g_state->ime_mode_combo,g_state->light_theme,g_state->slot_row_key,g_state->result_digit_key}) {
        TOOLINFOW info{TTTOOLINFOW_V1_SIZE};info.hwnd=g_state->window;info.uId=reinterpret_cast<UINT_PTR>(tool);
        assert(SendMessageW(g_state->tooltip,TTM_GETTOOLINFOW,0,reinterpret_cast<LPARAM>(&info)));
        // GETTOOLINFO need not return an internal text pointer; GETTEXT requires
        // caller-owned storage. Check the registered tooltip's actual text.
        wchar_t tooltip_text[1024]{};info.lpszText=tooltip_text;
        SendMessageW(g_state->tooltip,TTM_GETTEXTW,std::size(tooltip_text),reinterpret_cast<LPARAM>(&info));
        assert(*tooltip_text);
    }
}
static void assert_primary_slots_absent() {
    assert(!g_state->primary_slots_initialized);
    for(size_t index=0;index<g_state->slot_buttons.size();++index) {
        assert(g_state->slot_buttons[index]==nullptr);
        assert(GetDlgItem(g_state->window,kSlotFirstId+static_cast<int>(index))==nullptr);
        assert(g_state->primary_slot_label_cache[index].empty());
        assert(g_state->tooltip_texts.find(700+index)==g_state->tooltip_texts.end());
    }
}
static void assert_primary_slots_complete(bool visible) {
    assert(g_state->primary_slots_initialized);
    for(size_t index=0;index<g_state->slot_buttons.size();++index) {
        const HWND button=g_state->slot_buttons[index];
        assert(IsWindow(button) && GetParent(button)==g_state->window);
        assert(GetDlgItem(g_state->window,kSlotFirstId+static_cast<int>(index))==button);
        const auto style=GetWindowLongPtrW(button,GWL_STYLE);
        assert((style&WS_TABSTOP) && (style&BS_TYPEMASK)==BS_OWNERDRAW);
        assert(((style&WS_VISIBLE)!=0)==visible);
        assert(reinterpret_cast<HFONT>(SendMessageW(button,WM_GETFONT,0,0))==g_state->font);
        const auto label=slot_display_label(static_cast<int>(index));
        std::vector<wchar_t> text(static_cast<size_t>(GetWindowTextLengthW(button))+1);
        GetWindowTextW(button,text.data(),static_cast<int>(text.size()));
        assert(std::wstring(text.data())==label && g_state->primary_slot_label_cache[index]==label);
        DWORD_PTR data=0;assert(GetWindowSubclass(button,button_hover_proc,kButtonHoverSubclassId,&data));
        assert(g_state->button_hovers.find(button)!=g_state->button_hovers.end());
        TOOLINFOW info{TTTOOLINFOW_V1_SIZE};info.hwnd=g_state->window;info.uId=reinterpret_cast<UINT_PTR>(button);
        assert(SendMessageW(g_state->tooltip,TTM_GETTOOLINFOW,0,reinterpret_cast<LPARAM>(&info)));
        wchar_t tooltip_text[1024]{};info.lpszText=tooltip_text;
        SendMessageW(g_state->tooltip,TTM_GETTEXTW,std::size(tooltip_text),reinterpret_cast<LPARAM>(&info));
        const auto expected=L"第一排快捷槽 "+std::to_wstring(index+1)+L"："+label+
            L" · 空槽点击绑定；有内容时单击应用，Shift+单击替换；右键更多";
        assert(std::wstring(tooltip_text)==expected);
    }
}
struct Counters {
    int search, layout, recreate, settings_write, trace_write;
};
static Counters counters() {
    return {g_test_search_count, g_test_layout_count, g_test_list_recreate_count,
        g_test_settings_write_count, g_test_trace_write_count};
}

struct ListMessages {
    HWND window;
    unsigned resets = 0, selections = 0;
    UINT selection_parent_message=0;
    static constexpr UINT_PTR subclass_id = 0x55495044;
    static LRESULT CALLBACK observe(HWND window, UINT message, WPARAM wp, LPARAM lp,
        UINT_PTR, DWORD_PTR data) {
        auto* self = reinterpret_cast<ListMessages*>(data);
        if (message == LB_RESETCONTENT) ++self->resets;
        static thread_local UINT active_message=0;
        const UINT caller_message=active_message;active_message=message;
        if(message==LB_SETCURSEL){++self->selections;self->selection_parent_message=caller_message;}
        const auto reply=DefSubclassProc(window,message,wp,lp);active_message=caller_message;return reply;
    }
    explicit ListMessages(HWND target) : window(target) {
        assert(SetWindowSubclass(window, observe, subclass_id, reinterpret_cast<DWORD_PTR>(this)));
    }
    ~ListMessages() {
        if (IsWindow(window)) RemoveWindowSubclass(window, observe, subclass_id);
    }
};

static std::vector<std::wstring> visible_keys() {
    std::vector<std::wstring> keys;
    const auto count = SendMessageW(g_state->results, LB_GETCOUNT, 0, 0);
    assert(count != LB_ERR);
    for (LRESULT row = 0; row < count; ++row) {
        const auto data = SendMessageW(g_state->results, LB_GETITEMDATA, row, 0);
        assert(data && data != LB_ERR);
        keys.push_back(item_key(*reinterpret_cast<const xfx::CatalogItem*>(data)));
    }
    return keys;
}
static void settle_surface() {
    pump();
    assert(RedrawWindow(g_state->window, nullptr, nullptr,
        RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW));
    pump();
    assert(!GetUpdateRect(g_state->window, nullptr, FALSE));
}
// Move only the fixture, never the user’s pointer, before taking counters.
static void place_test_window(HWND window) {
    POINT mouse{}; MONITORINFO info{sizeof(info)}; RECT box{};
    if (!GetCursorPos(&mouse) || !GetWindowRect(window, &box) ||
        !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info)) return;
    const auto& work = info.rcWork;
    const int x = mouse.x < work.left + (work.right - work.left) / 2
        ? (std::max)(work.left, work.right - (box.right - box.left)) : work.left;
    SetWindowPos(window, nullptr, x, work.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    pump();
}
static void check_settings_toggle() {
    assert(!g_state->settings_visible);
    const auto stored = g_state->settings;
    const HWND list = g_state->results;
    const auto keys = visible_keys();
    const auto selected = SendMessageW(list, LB_GETCURSEL, 0, 0);
    const auto top = SendMessageW(list, LB_GETTOPINDEX, 0, 0);
    const auto before = counters();
    ListMessages messages(list);
    for (int round = 0; round < 4; ++round) {
        for (bool opening : {true, false}) {
            const HWND toolbar[] = {g_state->search, g_state->filter, g_state->capture, g_state->preferences};
            RECT before_resize{}; GetClientRect(g_state->window, &before_resize);
            RECT toolbar_bounds[4]{};
            for (size_t i=0; i<std::size(toolbar); ++i) {
                assert(IsWindowVisible(toolbar[i]));
                GetWindowRect(toolbar[i], &toolbar_bounds[i]);
                MapWindowPoints(nullptr, g_state->window, reinterpret_cast<POINT*>(&toolbar_bounds[i]), 2);
                ValidateRect(toolbar[i], nullptr);
            }
            SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
            RECT after_resize{}; GetClientRect(g_state->window, &after_resize);
            assert(before_resize.bottom != after_resize.bottom);
            for (size_t i=0; i<std::size(toolbar); ++i) {
                RECT bounds{}; GetWindowRect(toolbar[i], &bounds);
                MapWindowPoints(nullptr, g_state->window, reinterpret_cast<POINT*>(&bounds), 2);
                assert(IsWindowVisible(toolbar[i]) && EqualRect(&bounds, &toolbar_bounds[i]));
                // Stationary native children must be queued by the production resize,
                // not by a test helper that repaints the entire window before capture.
                assert(GetUpdateRect(toolbar[i], nullptr, FALSE));
            }
            pump();
            assert(g_state->settings_visible == opening);
            if(opening) {
                assert_settings_complete(false);
                const auto selection=SendMessageW(list,LB_GETCURSEL,0,0);
                assert(!IsWindowVisible(list));
                SendMessageW(list,WM_MOUSEMOVE,0,MAKELPARAM(8,8));
                assert(SendMessageW(list,LB_GETCURSEL,0,0)==selection && !IsWindowVisible(list));
            }
            assert(!IsWindow(GetDlgItem(g_state->window, 1015))); // Deleted global grid/menu button.
            assert(g_state->results == list && visible_keys() == keys);
            if(SendMessageW(list,LB_GETCURSEL,0,0)!=selected)
                std::cerr<<"SETTINGS_SELECTION round="<<round<<" opening="<<opening<<" before="<<selected<<" after="<<SendMessageW(list,LB_GETCURSEL,0,0)<<" resets="<<messages.resets<<" selections="<<messages.selections<<" search_delta="<<(counters().search-before.search)<<" selection_parent_message="<<messages.selection_parent_message<<std::endl;
            assert(SendMessageW(list, LB_GETCURSEL, 0, 0) == selected);
            assert(SendMessageW(list, LB_GETTOPINDEX, 0, 0) == top);
            assert(g_state->settings == stored);
            const auto after = counters();
            assert(after.search == before.search);
            assert(after.recreate == before.recreate);
            assert(after.settings_write == before.settings_write);
        }
    }
    assert(messages.resets == 0 && messages.selections == 0);
    // Batch SWP_HIDEWINDOW must close an owned popup/capture just like ShowWindow.
    SendMessageW(g_state->window,WM_COMMAND,kPreferencesId,0);pump();
    SetFocus(g_state->ime_mode_combo);
    SendMessageW(g_state->ime_mode_combo,CB_SHOWDROPDOWN,TRUE,0);
    const HWND popup=combo_surface::window(g_state->ime_mode_combo);
    assert(IsWindowVisible(popup) && GetCapture()==popup);
    SendMessageW(g_state->window,WM_COMMAND,kPreferencesId,0);pump();
    assert(!IsWindow(popup) && !combo_surface::window(g_state->ime_mode_combo));
    assert(GetCapture()!=popup && GetFocus()!=g_state->ime_mode_combo);
    assert(g_state->results==list && visible_keys()==keys && g_state->settings==stored);
    assert(counters().settings_write==before.settings_write);
}

static void check_real_catalog(const std::vector<xfx::CatalogItem>& actual_catalog) {
    // The caller retains the production TSV loader result before later two-item
    // localization fixtures replace the dictionary. No synthetic catalog expansion.
    assert(actual_catalog.size() == 1203);
    place_test_window(g_state->window);
    assert(std::any_of(actual_catalog.begin(), actual_catalog.end(), [](const auto& item) {
        return item.match_name == "ADBE Gaussian Blur 2";
    }));
    assert(std::any_of(actual_catalog.begin(), actual_catalog.end(), [](const auto& item) {
        return item.match_name == "PEDG2";
    }));
    g_state->base_catalog = actual_catalog;
    rebuild_customized_catalog();
    assert(g_state->catalog.size() == actual_catalog.size());
    SendMessageW(g_state->filter, CB_SETCURSEL, 0, 0);
    SetWindowTextW(g_state->search, L"");
    populate_results();
    assert(shortcut_list_mode());
    assert(SendMessageW(g_state->results, LB_GETCOUNT, 0, 0) == 9);
    assert(!IsWindow(GetDlgItem(g_state->window, 1015)));
    check_settings_toggle(); // Empty-query homepage must retain the same horizontal list.

    SetWindowTextW(g_state->search, L"b");
    settle_surface();
    const HWND list = g_state->results;
    for (const auto* query : {L"bc", L"bcc"}) {
        assert(SendMessageW(list, LB_GETCOUNT, 0, 0) >= 8);
        RECT before_rect{}; assert(GetWindowRect(g_state->window, &before_rect));
        const auto before = counters();
        const int paints = g_test_window_paint_count, erases = g_test_window_erase_count;
        SetWindowTextW(g_state->search, query); // Real EDIT EN_CHANGE path, not a direct engine call.
        assert(!GetUpdateRect(g_state->window, nullptr, FALSE));
        pump();
        RECT after_rect{}; assert(GetWindowRect(g_state->window, &after_rect));
        assert(EqualRect(&before_rect, &after_rect));
        assert(SendMessageW(list, LB_GETCOUNT, 0, 0) >= 8);
        const auto after = counters();
        assert(after.search == before.search + 1);
        assert(after.layout == before.layout);
        assert(after.recreate == before.recreate && g_state->results == list);
        assert(after.settings_write == before.settings_write);
        assert(g_test_window_paint_count == paints && g_test_window_erase_count == erases);
        settle_surface();
    }

    // Case changes are a genuine EDIT change but preserve every row's stable
    // identity/order. Retain nonzero selection AND scroll; HWND equality alone
    // cannot detect an LB_RESETCONTENT / select-first regression.
    const auto keys = visible_keys();
    assert(keys.size() > 16);
    SendMessageW(list, LB_SETCURSEL, 12, 0);
    SendMessageW(list, LB_SETTOPINDEX, 8, 0);
    const auto selected = SendMessageW(list, LB_GETCURSEL, 0, 0);
    const auto top = SendMessageW(list, LB_GETTOPINDEX, 0, 0);
    assert(selected == 12 && top > 0);
    {
        ListMessages messages(list);
        SetWindowTextW(g_state->search, L"BCC");
        pump();
        assert(visible_keys() == keys);
        assert(SendMessageW(list, LB_GETCURSEL, 0, 0) == selected);
        assert(SendMessageW(list, LB_GETTOPINDEX, 0, 0) == top);
        populate_results(); // Explicit unchanged refresh must also avoid rebuilding rows.
        assert(visible_keys() == keys);
        assert(SendMessageW(list, LB_GETCURSEL, 0, 0) == selected);
        assert(SendMessageW(list, LB_GETTOPINDEX, 0, 0) == top);
        assert(messages.resets == 0 && messages.selections == 0);
    }
    check_settings_toggle(); // Also exercise a populated, scrolled results view.

    SetFocus(g_state->search);
    SendMessageW(g_state->search, EM_SETSEL, 0, -1);
    const auto before_char = counters();
    SendMessageW(g_state->search, WM_CHAR, L'x', 1);
    pump();
    wchar_t typed[16]{}; GetWindowTextW(g_state->search, typed, 16);
    assert(std::wstring(typed) == L"x");
    assert(counters().trace_write == before_char.trace_write);
    assert(counters().settings_write == before_char.settings_write);

    // Establish the persisted baseline OUTSIDE the measured close; closing must
    // not reinterpret hidden settings controls or rewrite the same model.
    persist_settings(g_state->settings);
    const auto saved = g_state->settings;
    assert(xfx::SettingsStore::load(g_test_settings_path) == saved);
    const auto read_settings_bytes = [] {
        std::ifstream input(g_test_settings_path, std::ios::binary);
        assert(input.good());
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    };
    const auto bytes = read_settings_bytes();
    const auto before_close = counters();
    SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(!IsWindow(g_state->window));
    assert(counters().settings_write == before_close.settings_write);
    assert(g_state->settings == saved && read_settings_bytes() == bytes);

    // A real unsaved model change (normally remember_recent after applying an
    // effect) writes exactly once on close, then the next open/close is a no-op.
    show_console();
    assert(IsWindow(g_state->window));
    g_state->settings.recent = {item_key(actual_catalog.back())};
    const auto changed = g_state->settings;
    assert(!(changed == saved));
    const auto before_changed_close = counters();
    SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(!IsWindow(g_state->window));
    assert(counters().settings_write == before_changed_close.settings_write + 1);
    assert(g_state->settings == changed && xfx::SettingsStore::load(g_test_settings_path) == changed);
    show_console();
    assert(g_state->settings == changed);
    const auto before_second_close = counters();
    SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(!IsWindow(g_state->window));
    assert(counters().settings_write == before_second_close.settings_write);

    // Fail an actual atomic settings save against an existing directory. The
    // dirty in-memory model and last successful snapshot must remain retryable.
    show_console();
    const auto path = g_test_settings_path;
    const auto snapshot = g_state->persisted_settings;
    const auto snapshot_path = g_state->persisted_settings_path;
    g_state->settings.recent.push_back(item_key(actual_catalog.front()));
    const auto pending = g_state->settings;
    const auto before_failure = counters();
    const HWND retry_window = g_state->window;
    const bool ime_session = g_state->ime_session_active;
    g_test_settings_path = path.parent_path();
    SendMessageW(retry_window, WM_CLOSE, 0, 0);
    g_test_settings_path = path; // Restore before asserting or retrying.
    assert(IsWindow(retry_window) && g_state->window == retry_window);
    assert(g_state->settings == pending && g_state->ime_session_active == ime_session);
    assert(g_state->persisted_settings == snapshot && g_state->persisted_settings_path == snapshot_path);
    assert(counters().settings_write == before_failure.settings_write);
    assert(xfx::SettingsStore::load(path) == changed);

    // Reproduce a successful apply's hidden-palette close without invoking AE.
    // A failed save must re-present the SAME dirty palette, not strand a live
    // but invisible HWND. show_console(true) may reacquire the IME session, so
    // the exact boolean equality asserted for visible failure above is not a
    // valid invariant for this presentation-recovery path.
    ShowWindow(retry_window, SW_HIDE);
    assert(!IsWindowVisible(retry_window));
    g_test_settings_path = path.parent_path();
    SendMessageW(retry_window, WM_CLOSE, 0, 0);
    g_test_settings_path = path;
    assert(IsWindow(retry_window) && g_state->window == retry_window);
    assert(IsWindowVisible(retry_window));
    assert(g_state->settings == pending);
    assert(g_state->persisted_settings == snapshot && g_state->persisted_settings_path == snapshot_path);
    assert(counters().settings_write == before_failure.settings_write);
    assert(xfx::SettingsStore::load(path) == changed);

    SendMessageW(retry_window, WM_CLOSE, 0, 0);
    assert(!IsWindow(retry_window));
    assert(counters().settings_write == before_failure.settings_write + 1);
    assert(g_state->settings == pending && xfx::SettingsStore::load(path) == pending);
    assert(g_state->persisted_settings && *g_state->persisted_settings == pending);
    show_console();
    SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(!IsWindow(g_state->window));
    assert(counters().settings_write == before_failure.settings_write + 1);

    // A missing file is not a successful persistence snapshot. Loading defaults
    // must allow the first real save, then deduplicate subsequent saves/close.
    const auto missing_path = path.parent_path() / L"missing-first-write.ini";
    assert(!fs::exists(missing_path));
    g_test_settings_path = missing_path;
    show_console(false); // No visible first-run palette or IME session needed.
    assert(IsWindow(g_state->window) && !g_state->persisted_settings);
    const auto before_first_write = counters();
    save_settings();
    assert(counters().settings_write == before_first_write.settings_write + 1);
    assert(fs::is_regular_file(missing_path));
    assert(xfx::SettingsStore::load(missing_path) == g_state->settings);
    save_settings();
    SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(!IsWindow(g_state->window));
    assert(counters().settings_write == before_first_write.settings_write + 1);
    g_test_settings_path = path;
    show_console(false);
    SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(g_state->settings == pending);
    std::cout << "PASS UI update counters and real AE catalog: 1401 source rows/1203 discoverable effects; "
        "no global grid entry, settings view-only, same-size search no parent layout/paint, "
        "unchanged rows preserve selection/scroll, WM_CHAR no trace write, unchanged close no write, "
        "changed close saves once, failed close retains retryable window/model/IME/snapshot, missing file first save once\n";
}
// Warm native-window latency profile, intentionally separate from correctness
// regression. Nothing below has been sampled merely by adding this source.
static BOOL CALLBACK pending_paint(HWND child, LPARAM data) {
    if (IsWindowVisible(child) && GetUpdateRect(child, nullptr, FALSE))
        *reinterpret_cast<bool*>(data) = true;
    return TRUE;
}
static bool has_pending_paint(HWND window) {
    if (!IsWindow(window) || !IsWindowVisible(window)) return false;
    bool pending = GetUpdateRect(window, nullptr, FALSE) != FALSE;
    EnumChildWindows(window, pending_paint, reinterpret_cast<LPARAM>(&pending));
    return pending;
}
template<typename Operation>
static decltype(auto) frame_step(const char* name,Operation operation) {
    if(g_test_cpu_profile_enabled){TestPhase phase(name);return operation();}
    return operation();
}
static void complete_visible_frame(HWND popup = nullptr) {
    // Drain natural invalidations, not RDW_INVALIDATE/PrintWindow: forcing a new
    // repaint here would both inflate timings and conceal an unpainted surface.
    for (int pass = 0; pass < 16; ++pass) {
        frame_step("frame-pump",[]{pump();});
        frame_step("frame-redraw",[&]{
            if(IsWindow(g_state->window))RedrawWindow(g_state->window,nullptr,nullptr,RDW_UPDATENOW|RDW_ALLCHILDREN);
            if(IsWindow(popup))RedrawWindow(popup,nullptr,nullptr,RDW_UPDATENOW|RDW_ALLCHILDREN);
        });
        frame_step("frame-gdi-flush",[]{GdiFlush();});
        const bool pending=frame_step("frame-pending-check",[&]{return has_pending_paint(g_state->window)||has_pending_paint(popup);});
        if(!pending)return;
    }
    throw std::runtime_error("latency profile did not reach a painted frame within 16 pump passes");
}
static double performance_ms() {
    static const double frequency = [] {
        LARGE_INTEGER value{};
        if (!QueryPerformanceFrequency(&value)) throw std::runtime_error("performance frequency unavailable");
        return static_cast<double>(value.QuadPart);
    }();
    LARGE_INTEGER value{};
    if (!QueryPerformanceCounter(&value)) throw std::runtime_error("performance counter unavailable");
    return static_cast<double>(value.QuadPart) * 1000.0 / frequency;
}
struct LatencySamples {
    const char* name;
    double budget_ms;
    std::vector<double> samples;
    std::vector<double> thread_cpu;
    std::map<std::string,TestPhaseTotal> phases;
    std::map<std::string,TestCpuTotal> cpu_phases;
};
template<typename Operation>
static LatencySamples measure_warm(const char* name, double budget_ms, Operation operation) {
    constexpr int warmups = 5, sample_count = 30;
    LatencySamples result{name, budget_ms, {}};
    result.samples.reserve(sample_count);result.thread_cpu.reserve(sample_count);
    g_test_phase_totals.clear();g_test_cpu_totals.clear();g_test_profile_enabled=false;
    for (int iteration = -warmups; iteration < sample_count; ++iteration) {
        g_test_profile_enabled=false;
        complete_visible_frame(); // Discard pre-existing paint before the measured action.
        const auto before = counters();
        if(iteration==0) {
            // Discard warmup totals but retain allocated map nodes. Phase reports
            // now cover the same 30 timed operations, never pre-existing paints.
            for(auto& [name,total]:g_test_phase_totals)total={};
            for(auto& [name,total]:g_test_cpu_totals)total={};
        }
        g_test_profile_enabled=true;
        const double cpu_start=test_thread_cpu_ms(); // outside the unchanged QPC boundary
        const double start = performance_ms();
        operation();
        complete_visible_frame();
        const double elapsed = performance_ms() - start;
        g_test_profile_enabled=false;
        const double cpu_elapsed=test_thread_cpu_ms()-cpu_start; // QPC ended before this query
        // Do not write reports/logs or settings within the timed operations.
        assert(counters().settings_write == before.settings_write);
        assert(counters().trace_write == before.trace_write);
        if(iteration>=0){result.samples.push_back(elapsed);result.thread_cpu.push_back(cpu_elapsed);}
    }
    g_test_profile_enabled=false;
    assert(result.samples.size() == sample_count);
    result.phases=g_test_phase_totals;g_test_phase_totals.clear();
    result.cpu_phases=g_test_cpu_totals;g_test_cpu_totals.clear();
    return result;
}
static bool report_latency(const LatencySamples& result) {
    LARGE_INTEGER frequency{};QueryPerformanceFrequency(&frequency);
    for(const auto& [name,total]:result.phases)if(total.calls)std::cout<<"PHASE "<<result.name<<" "<<name<<" calls="<<total.calls<<" inclusive_total_ms="<<(1000.0*total.ticks/frequency.QuadPart)<<'\n';
    for(const auto& [name,total]:result.cpu_phases)if(total.calls)std::cout<<"CPU_PHASE "<<result.name<<" "<<name<<" calls="<<total.calls<<" inclusive_thread_cpu_ms="<<total.milliseconds<<'\n';
    assert(result.thread_cpu.size()==result.samples.size());
    double cpu_total=0,wall_total=0;
    for(size_t i=0;i<result.samples.size();++i){cpu_total+=result.thread_cpu[i];wall_total+=result.samples[i];}
    std::cout<<"CPU_TIMING "<<result.name<<" samples="<<result.samples.size()<<" thread_cpu_total_ms="<<cpu_total<<" wall_total_ms="<<wall_total<<" accounting=GetThreadTimes; difference may include OS-wait/preemption/other-threads, not proof of one cause\n";
    auto sorted = result.samples;
    std::sort(sorted.begin(), sorted.end());
    assert(sorted.size() >= 30);
    const double median = (sorted[(sorted.size() - 1) / 2] + sorted[sorted.size() / 2]) / 2.0;
    // Nearest-rank p95: ceil(.95*N)-1, including N=30 -> rank 29.
    const size_t p95_index = (95 * sorted.size() + 99) / 100 - 1;
    const double p95 = sorted[p95_index];
    std::cout << "LATENCY " << result.name << " warmups=5 samples=" << sorted.size()
        << " median_ms=" << median << " p95_ms=" << p95
        << " p95_budget_ms=" << result.budget_ms << " max_ms=" << sorted.back() << '\n';
    for (size_t index = 0; index < result.samples.size(); ++index) {
        const auto milliseconds = result.samples[index];
        if (milliseconds > 50.0)
            std::cout << "SLOW " << result.name << " sample=" << index + 1 << " ms=" << milliseconds
                << " over50=1 over100=" << (milliseconds > 100.0 ? 1 : 0)
                << " over_group_budget=" << (milliseconds > result.budget_ms ? 1 : 0)
                << " thread_cpu_ms="<<result.thread_cpu[index]<<'\n';
    }
    return median <= result.budget_ms && p95 <= result.budget_ms;
}
// The first query pays for all nine deferred primary buttons. Every iteration
// reconstructs a real home window outside timing; no hidden query/ensure warmup.
static bool profile_cold_search_open(const std::vector<xfx::CatalogItem>& actual_catalog) {
    assert(actual_catalog.size()==1203 && IsWindow(g_state->window));
    assert(std::any_of(actual_catalog.begin(),actual_catalog.end(),[](const auto& item){return item.match_name=="ADBE Gaussian Blur 2";}));
    assert(std::any_of(actual_catalog.begin(),actual_catalog.end(),[](const auto& item){return item.match_name=="PEDG2";}));
    const auto settings=g_state->settings;
    const auto settings_file=g_test_settings_path;
    g_state->base_catalog=actual_catalog;rebuild_customized_catalog();
    assert(g_state->catalog.size()==1203 && g_state->catalog_initialized);
    persist_settings(g_state->settings);
    const auto snapshot=g_state->persisted_settings;
    const auto snapshot_path=g_state->persisted_settings_path;
    const auto scans=g_test_catalog_scan_count;
    constexpr int warmups=5,sample_count=30;
    LatencySamples result{"cold-search-open-real1203-bcc-first-ensure9",50.0,{}};
    result.samples.reserve(sample_count);result.thread_cpu.reserve(sample_count);
    std::vector<double> warmup_samples;warmup_samples.reserve(warmups);
    g_test_phase_totals.clear();g_test_cpu_totals.clear();g_test_profile_enabled=false;
    for(int iteration=-warmups;iteration<sample_count;++iteration) {
        g_test_profile_enabled=false;
        const HWND previous=g_state->window;
        const auto previous_buttons=g_state->slot_buttons;
        SendMessageW(previous,WM_CLOSE,0,0);
        assert(!IsWindow(previous) && !g_state->window && g_state->paint_buffers.empty());
        for(HWND button:previous_buttons) assert(!button || !IsWindow(button));
        assert_primary_slots_absent();assert_settings_absent();
        const auto ensures=g_test_primary_ensure_count;
        const auto settings_ensures=g_test_settings_ensure_count;
        show_console();
        assert(IsWindowVisible(g_state->window) && !g_state->settings_visible);
        assert(g_test_primary_ensure_count==ensures && g_test_settings_ensure_count==settings_ensures);
        assert_primary_slots_absent();assert_settings_absent();
        assert(GetWindowTextLengthW(g_state->search)==0 && shortcut_list_mode());
        assert(SendMessageW(g_state->results,LB_GETCOUNT,0,0)==9);
        assert(g_state->catalog.size()==1203 && g_test_catalog_scan_count==scans);
        place_test_window(g_state->window);
        complete_visible_frame(); // only the real homepage is created/painted before timing
        const HWND window=g_state->window,home_list=g_state->results;
        const auto before=counters();
        if(iteration==0) {
            for(auto& [name,total]:g_test_phase_totals) total={};
            for(auto& [name,total]:g_test_cpu_totals) total={};
        }
        g_test_profile_enabled=true;
        const double cpu_start=test_thread_cpu_ms();
        const double start=performance_ms();
        SetWindowTextW(g_state->search,L"bcc"); // real first EN_CHANGE, never a direct engine substitute
        complete_visible_frame();
        const double elapsed=performance_ms()-start;
        g_test_profile_enabled=false;
        const double cpu_elapsed=test_thread_cpu_ms()-cpu_start;
        assert(g_state->window==window && IsWindowVisible(window) && !g_state->settings_visible);
        assert(g_test_primary_ensure_count==ensures+1 && g_test_settings_ensure_count==settings_ensures);
        assert_primary_slots_complete(true);assert_settings_absent();
        assert(!shortcut_list_mode() && !(GetWindowLongPtrW(g_state->results,GWL_STYLE)&LBS_MULTICOLUMN));
        assert(!IsWindow(home_list) && counters().recreate==before.recreate+1);
        assert(SendMessageW(g_state->results,LB_GETCOUNT,0,0)>16 && counters().search==before.search+1);
        assert(SendMessageW(g_state->results,LB_GETCURSEL,0,0)==0);
        assert(!has_pending_paint(window));
        assert(g_state->settings==settings && g_test_settings_path==settings_file);
        assert(g_state->persisted_settings==snapshot && g_state->persisted_settings_path==snapshot_path);
        assert(counters().settings_write==before.settings_write && counters().trace_write==before.trace_write);
        if(iteration>=0) {result.samples.push_back(elapsed);result.thread_cpu.push_back(cpu_elapsed);}
        else warmup_samples.push_back(elapsed);
    }
    assert(result.samples.size()==sample_count && warmup_samples.size()==warmups);
    result.phases=g_test_phase_totals;g_test_phase_totals.clear();
    result.cpu_phases=g_test_cpu_totals;g_test_cpu_totals.clear();
    assert(xfx::SettingsStore::load(settings_file)==settings);
    std::cout<<"COLD_SEARCH_OPEN real_catalog=1203 warmups=5 samples=30 main_window=real-destroy-and-rebuild-outside-timer "
        "boundary=first-EDIT-bcc-EN_CHANGE+ensure9+real-search-results+layout+natural-paint+GdiFlush p95_budget_ms=50; "
        "tradeoff=home-uses-nine-list-columns-first-nonhome-pays-nine-button-creation; AE-host/physical-scanout=UNMEASURED\n";
    for(size_t index=0;index<warmup_samples.size();++index)
        std::cout<<"SAMPLE cold-search-open warmup="<<index+1<<" ms="<<warmup_samples[index]<<'\n';
    for(size_t index=0;index<result.samples.size();++index)
        std::cout<<"SAMPLE cold-search-open sample="<<index+1<<" ms="<<result.samples[index]<<" thread_cpu_ms="<<result.thread_cpu[index]<<'\n';
    const bool within_budget=report_latency(result);
    if(!within_budget) std::cout<<"COLD_SEARCH_OPEN_BUDGET_ONLY_FAILURE complete_groups=1 warmups=5 samples_per_group=30 real_catalog=1203; all functional invariants completed; all raw samples retained\n";
    else std::cout<<"PASS cold first-search: nine real primary controls/labels/tooltips, 35 real main-window reconstructions, p95<=50ms\n";
    return within_budget;
}

// This is deliberately NOT measure_warm(settings-toggle): each of the 5 warmups
// and 30 samples gets a genuinely destroyed/rebuilt main HWND, with no settings
// ensure before the QPC boundary. Only main-window reconstruction is out of band.
static bool profile_cold_settings_open(const std::vector<xfx::CatalogItem>& actual_catalog) {
    assert(actual_catalog.size()==1203 && IsWindow(g_state->window));
    assert(std::any_of(actual_catalog.begin(),actual_catalog.end(),[](const auto& item){return item.match_name=="ADBE Gaussian Blur 2";}));
    assert(std::any_of(actual_catalog.begin(),actual_catalog.end(),[](const auto& item){return item.match_name=="PEDG2";}));
    const auto settings=g_state->settings;
    const auto settings_file=g_test_settings_path;
    g_state->base_catalog=actual_catalog;rebuild_customized_catalog();
    assert(g_state->catalog.size()==1203 && g_state->catalog_initialized);
    persist_settings(g_state->settings); // isolated baseline, never inside a sample
    const auto snapshot=g_state->persisted_settings;
    const auto snapshot_path=g_state->persisted_settings_path;
    const auto scans=g_test_catalog_scan_count;
    constexpr int warmups=5,sample_count=30;
    LatencySamples result{"cold-settings-open-real1203-first-ensure",50.0,{}};
    result.samples.reserve(sample_count);result.thread_cpu.reserve(sample_count);
    std::vector<double> warmup_samples;warmup_samples.reserve(warmups);
    g_test_phase_totals.clear();g_test_cpu_totals.clear();g_test_profile_enabled=false;
    for (int iteration=-warmups;iteration<sample_count;++iteration) {
        g_test_profile_enabled=false;
        const HWND previous=g_state->window;
        std::array<HWND,19> previous_controls{};
        const auto previous_targets=settings_control_targets();
        for (size_t index=0;index<previous_controls.size();++index) previous_controls[index]=*previous_targets[index];
        SendMessageW(previous,WM_CLOSE,0,0);
        assert(!IsWindow(previous) && !g_state->window && g_state->paint_buffers.empty());
        for (HWND control:previous_controls) assert(!control || !IsWindow(control));
        assert_settings_absent();
        const auto ensures=g_test_settings_ensure_count;
        const auto primary_ensures=g_test_primary_ensure_count;
        show_console();
        assert(IsWindowVisible(g_state->window) && !g_state->settings_visible);
        assert(g_test_settings_ensure_count==ensures && g_test_primary_ensure_count==primary_ensures);
        assert_settings_absent();assert_primary_slots_absent();
        assert(GetWindowTextLengthW(g_state->search)==0 && shortcut_list_mode());
        assert(g_state->catalog.size()==1203 && g_test_catalog_scan_count==scans);
        place_test_window(g_state->window);
        complete_visible_frame(); // homepage paint/reconstruction outside boundary, never pre-create settings
        const HWND window=g_state->window,list=g_state->results;
        const auto before=counters();
        if (iteration==0) {
            for (auto& [name,total]:g_test_phase_totals) total={};
            for (auto& [name,total]:g_test_cpu_totals) total={};
        }
        g_test_profile_enabled=true;
        const double cpu_start=test_thread_cpu_ms();
        const double start=performance_ms();
        SendMessageW(window,WM_COMMAND,kPreferencesId,0);
        complete_visible_frame(); // first ensure, sync, layout and first submitted GDI frame ALL timed
        const double elapsed=performance_ms()-start;
        g_test_profile_enabled=false;
        const double cpu_elapsed=test_thread_cpu_ms()-cpu_start;
        assert(g_state->window==window && IsWindowVisible(window) && g_state->settings_visible);
        assert(g_state->results==list && g_test_settings_ensure_count==ensures+1);
        assert(g_test_primary_ensure_count==primary_ensures);assert_primary_slots_absent();
        assert_settings_complete(false);
        assert(!has_pending_paint(window));
        assert(g_state->settings==settings && g_test_settings_path==settings_file);
        assert(g_state->persisted_settings==snapshot && g_state->persisted_settings_path==snapshot_path);
        assert(counters().settings_write==before.settings_write && counters().trace_write==before.trace_write);
        assert(counters().search==before.search && counters().recreate==before.recreate);
        if (iteration>=0) {result.samples.push_back(elapsed);result.thread_cpu.push_back(cpu_elapsed);}
        else warmup_samples.push_back(elapsed);
    }
    assert(result.samples.size()==sample_count && warmup_samples.size()==warmups);
    result.phases=g_test_phase_totals;g_test_phase_totals.clear();
    result.cpu_phases=g_test_cpu_totals;g_test_cpu_totals.clear();
    assert(xfx::SettingsStore::load(settings_file)==settings);
    // Every sample is retained, including slow/red ones; no retries, filtering,
    // best-of batches, reduced warmups or hidden pre-ensures are permitted.
    std::cout<<"COLD_SETTINGS_OPEN real_catalog=1203 warmups=5 samples=30 main_window=real-destroy-and-rebuild-outside-timer "
        "boundary=first-settings-command+ensure19+sync+layout+natural-paint+GdiFlush p95_budget_ms=50; "
        "tradeoff=homepage-omits-settings-HWNDs-first-settings-open-pays-creation; AE-host/physical-scanout=UNMEASURED\n";
    for (size_t index=0;index<warmup_samples.size();++index)
        std::cout<<"SAMPLE cold-settings-open warmup="<<index+1<<" ms="<<warmup_samples[index]<<'\n';
    for (size_t index=0;index<result.samples.size();++index)
        std::cout<<"SAMPLE cold-settings-open sample="<<index+1<<" ms="<<result.samples[index]<<" thread_cpu_ms="<<result.thread_cpu[index]<<'\n';
    const bool within_budget=report_latency(result);
    if (!within_budget) std::cout<<"COLD_SETTINGS_OPEN_BUDGET_ONLY_FAILURE complete_groups=1 warmups=5 samples_per_group=30 real_catalog=1203; all functional invariants completed; all raw samples retained\n";
    else std::cout<<"PASS cold settings first-open: all 19 controls/values themed, 35 real HWND reconstructions, p95<=50ms\n";
    return within_budget;
}
static void profile_real_catalog(const std::vector<xfx::CatalogItem>& actual_catalog) {
    assert(actual_catalog.size() == 1203 && IsWindow(g_state->window));
    const auto settings = g_state->settings;
    const auto settings_file = g_test_settings_path;
    const auto popup_override = g_test_popup_command;
    g_test_popup_command.reset(); // Never replace a real popup with the command shortcut.
    assert(!g_state->settings_visible);
    g_state->base_catalog = actual_catalog;
    rebuild_customized_catalog();
    assert(g_state->catalog.size() == 1203);
    SendMessageW(g_state->filter, CB_SETCURSEL, 0, 0);
    SetWindowTextW(g_state->search, L"bcc");
    populate_results();
    assert(SendMessageW(g_state->results, LB_GETCOUNT, 0, 0) > 16);
    persist_settings(g_state->settings); // Isolated fixture baseline, outside all timed samples.
    complete_visible_frame();
    std::vector<LatencySamples> results;
    bool use_bc = false;
    results.push_back(measure_warm("search-real1203-bc-bcc", 50.0, [&] {
        use_bc = !use_bc;
        SetWindowTextW(g_state->search, use_bc ? L"bc" : L"bcc");
        assert(SendMessageW(g_state->results, LB_GETCOUNT, 0, 0) > 16);
    }));
    results.push_back(measure_warm("settings-open-close-pair", 50.0, [] {
        SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
        assert(g_state->settings_visible);
        complete_visible_frame();
        SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
        assert(!g_state->settings_visible);
    }));
    results.push_back(measure_warm("owned-filter-popup-open-cancel", 50.0, [] {
        const HWND combo = g_state->filter;
        const auto selection = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        SetFocus(combo);
        SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
        const HWND popup = combo_surface::window(combo);
        assert(IsWindowVisible(popup));
        complete_visible_frame(popup);
        SendMessageW(combo, WM_KEYDOWN, VK_ESCAPE, 0);
        assert(!IsWindow(popup) && !combo_surface::window(combo));
        assert(GetCapture() != popup && SendMessageW(combo, CB_GETCURSEL, 0, 0) == selection);
    }));
    // Use the real owned settings popup/Return path, not a fabricated notification
    // or persist_settings call labelled as a user no-op commit.
    SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
    complete_visible_frame();
    results.push_back(measure_warm("settings-ime-original-value-popup-commit", 50.0, [] {
        const HWND combo = g_state->ime_mode_combo;
        const auto selection = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        SetFocus(combo);
        SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
        const HWND popup = combo_surface::window(combo);
        assert(IsWindowVisible(popup));
        complete_visible_frame(popup);
        SendMessageW(combo, WM_KEYDOWN, VK_RETURN, 0);
        assert(!IsWindow(popup) && !combo_surface::window(combo));
        assert(GetCapture() != popup && SendMessageW(combo, CB_GETCURSEL, 0, 0) == selection);
    }));
    SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
    complete_visible_frame();
    results.push_back(measure_warm("clean-close-plus-warm-reopen-pair", 100.0, [] {
        const HWND previous = g_state->window;
        SendMessageW(previous, WM_CLOSE, 0, 0);
        assert(!IsWindow(previous));
        show_console();
        assert(IsWindowVisible(g_state->window) && !g_state->settings_visible);
        // Reopened EDIT/list state is fresh. The next pair deliberately closes
        // that clean home state; no hidden stale search HWND is reused.
        assert(GetWindowTextLengthW(g_state->search) == 0);
        assert(shortcut_list_mode());
    }));
    assert(g_test_settings_path == settings_file && g_state->settings == settings);
    g_test_popup_command = popup_override;
    // Report only after EVERY measurement, keeping console/file I/O outside
    // measured intervals. These are native paint/GDI submission timings, not
    // physical scanout, AE-host timings, or a wall-clock cold-start benchmark.
    std::cout << "LATENCY cold-start=UNMEASURED; boundary=action+pump+natural-paint+GdiFlush; "
        "AE-host/physical-scanout=UNMEASURED; targets p95 search/settings/popup/noop<=50ms close+warm-reopen<=100ms\n";
    bool within_budget = true;
    for (const auto& result : results) within_budget = report_latency(result) && within_budget;
    if(!within_budget)std::cout<<"LATENCY_BUDGET_ONLY_FAILURE complete_groups=5 samples_per_group=30; all functional invariants completed"<<std::endl;
    assert(within_budget && "warm UI latency exceeded the approved p95 budget; inspect LATENCY/SLOW samples");
    if (!within_budget) throw std::runtime_error("warm UI latency budget exceeded");
}
} // namespace ui_update_checks
