#pragma once

// Only the fixture receives these messages. No AE project or system input.
static void check_home_navigation(const std::vector<xfx::CatalogItem>& catalog, const fs::path& output) {
    using namespace ui_update_checks;
    g_state->base_catalog = catalog;
    rebuild_customized_catalog();
    const HWND edit = g_state->search, window = g_state->window;
    place_test_window(window);
    SetFocus(edit);
    g_test_keyboard_modifiers = 0;
    auto& settings = g_state->settings;
    settings.show_slot_row = settings.result_digit_shortcut = true;
    settings.slots[0] = item_key(catalog.at(0));
    settings.row_slots[0] = item_key(catalog.at(1));
    settings.row_slots[1] = item_key(catalog.at(2));
    populate_results();
    const auto key = [&](WPARAM k, LPARAM flags = 0) { SendMessageW(edit, WM_KEYDOWN, k, flags); };
    const auto one = [](const std::wstring& expected) {
        assert(g_pending_applies.size() == 1 && g_pending_applies.front().item_key == expected);
        g_pending_applies.clear();
    };
    assert(shortcut_list_mode() && g_pending_applies.empty());
    key(VK_RETURN); one(settings.slots[0]);
    key(VK_DOWN); key(VK_RETURN); one(settings.row_slots[0]);
    key(VK_RIGHT); key(VK_RETURN); one(settings.row_slots[1]);
    assert(GetFocus() == edit);
    std::cout << "PASS home grid first cell and second row navigation\n";
    const auto preview = [&](const wchar_t* name) {
        complete_visible_frame();
        if (!output.empty()) save_test_preview(window, output / name);
    };
    const auto tab_up = [&] { SendMessageW(edit, WM_KEYUP, VK_TAB, 0); };
    const auto hold = [&] {
        key(VK_TAB);
        assert(g_state->home.tab == HomeNavigation::Tab::Pending && shortcut_list_mode());
        // Force expiry, rather than depending on idle-time scheduling under load.
        g_state->home.started -= kRecentHoldMs;
        SendMessageW(window, WM_TIMER, kRecentHoldTimer, 0);
        assert(recent_visible() && shortcut_list_mode());
    };
    const auto digit = [&](int n, bool repeat = false) {
        const auto flags = MAKELPARAM(1, n + 1) | (repeat ? (1L << 30) : 0);
        key('0' + n, flags);
        SendMessageW(edit, WM_CHAR, '0' + n, flags);
    };
    key(VK_LEFT); key(VK_LEFT); assert(g_state->home.cursor == 9);
    key(VK_UP); key(VK_UP); assert(g_state->home.cursor == 0);
    for (int i=0; i<11; ++i) key(VK_RIGHT);
    assert(g_state->home.cursor == 8); key(VK_DOWN); assert(g_state->home.cursor == 17);
    key(VK_ESCAPE); assert(GetFocus() == edit && g_state->home.text_entry);
    digit(3); SendMessageW(edit, WM_CHAR, L'D', 0);
    wchar_t text[64]{}; GetWindowTextW(edit, text, 64);
    assert(std::wstring_view(text) == L"3D" && g_pending_applies.empty());
    key(VK_ESCAPE); assert(shortcut_list_mode() && g_state->home.cursor == 0);
    digit(1); digit(1,true); one(settings.slots[0]);
    SendMessageW(edit, WM_KEYUP, '1', 0);
    digit(9); digit(9, true);
    assert(g_state->replacement_slot == 17 && !GetWindowTextLengthW(edit));
    SendMessageW(edit, WM_KEYUP, '9', 0);
    key(VK_ESCAPE); assert(shortcut_list_mode() && g_pending_applies.empty());
    assert(!GetWindowTextLengthW(edit));
    key(VK_DOWN);
    preview(L"second-row.png");
    settings.recent = {L"missing", item_key(catalog.at(3)), item_key(catalog.at(3))};
    for (int i=4; i<23; ++i) settings.recent.push_back(item_key(catalog.at(i)));
    const auto pinned = settings.slots, row = settings.row_slots;
    const auto writes = g_test_settings_write_count;
    const auto searches = g_test_search_count;
    const auto layouts = g_test_layout_count;
    // One real timer path in addition to deterministic boundary tests.
    key(VK_TAB); key(VK_TAB, 1L << 30);
    pump_for(340);
    assert(recent_visible() && shortcut_list_mode() && g_state->home.cursor == 0);
    const auto history = g_state->home.recent;
    for (int i=0; i<18; ++i) assert(history[i] == item_key(catalog.at(i + 3)));
    preview(L"recent-grid.png");
    settings.recent.clear(); // previous apply finished; the grid stays frozen until release
    digit(1); digit(1, true); one(history[0]);
    for (int n=2; n<=9; ++n) { digit(n); one(history[n - 1]); }
    key(VK_DOWN); key(VK_RETURN); one(history[9]);
    key(VK_RIGHT); key(VK_RETURN); one(history[10]);
    RECT rect{}; const auto list = g_state->results;
    assert(SendMessageW(list, LB_GETITEMRECT, 2, reinterpret_cast<LPARAM>(&rect)) != LB_ERR);
    const auto point = MAKELPARAM(rect.left+5, rect.top+8);
    SendMessageW(list, WM_LBUTTONDOWN, MK_LBUTTON, point);
    SendMessageW(list, WM_LBUTTONUP, 0, point); one(history[2]);
    const HWND bottom = g_state->slot_row_buttons[8];
    SendMessageW(bottom, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5,8));
    SendMessageW(bottom, WM_LBUTTONUP, 0, MAKELPARAM(5,8)); one(history[17]);
    SendMessageW(list, WM_LBUTTONDOWN, MK_LBUTTON, point);
    tab_up(); SendMessageW(list, WM_LBUTTONUP, 0, point);
    assert(!recent_visible() && !GetCapture() && g_pending_applies.empty());
    assert(g_state->home.cursor == 9 && shortcut_list_mode() && !g_state->result_drag_armed);
    key(VK_RETURN); one(row[0]);
    hold(); key(VK_RETURN); digit(1);
    assert(g_pending_applies.empty() && g_state->replacement_slot == -1);
    SendMessageW(bottom, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5,8));
    tab_up(); SendMessageW(bottom, WM_LBUTTONUP, 0, MAKELPARAM(5,8));
    assert(!recent_visible() && !GetCapture() && g_state->replacement_slot == -1);
    hold(); key(VK_ESCAPE); tab_up();
    assert(!recent_visible() && g_state->home.cursor == 9);
    hold(); SendMessageW(window, WM_ACTIVATE, WA_INACTIVE, 0); tab_up();
    assert(!recent_visible() && shortcut_list_mode() && !g_state->settings_visible);
    assert(settings.slots == pinned && settings.row_slots == row && g_pending_applies.empty());
    assert(g_test_settings_write_count == writes && g_test_search_count == searches && g_test_layout_count == layouts);
    std::cout << "PASS 250ms hold, dedup, 18 stable slots, arrows, clicks, cancel/focus loss, no binding/write/search/layout\n";
    settings.show_slot_row = false; layout_controls(window);
    key(VK_UP); key(VK_DOWN); assert(g_state->home.cursor == 0);
    hold(); key(VK_DOWN); assert(g_state->home.cursor == 0); tab_up();
    settings.show_slot_row = true; layout_controls(window);
    key(VK_TAB); SendMessageW(window, WM_TIMER, kRecentHoldTimer, 0);
    assert(!recent_visible() && shortcut_list_mode());
    key(VK_ESCAPE); tab_up(); assert(shortcut_list_mode());
    key(VK_TAB); tab_up(); assert(filter_name() == L"效果");
    key(VK_ESCAPE); assert(shortcut_list_mode());
    SendMessageW(edit, WM_IME_STARTCOMPOSITION, 0, 0);
    key('1'); key(VK_RETURN); key(VK_TAB); tab_up();
    assert(g_pending_applies.empty() && !recent_visible() && shortcut_list_mode());
    SendMessageW(edit, WM_IME_ENDCOMPOSITION, 0, 0);
    key(VK_NUMPAD3, 0x00510001); SendMessageW(edit, WM_CHAR, L'3', 0x00510001);
    assert(GetWindowTextLengthW(edit) == 1 && g_pending_applies.empty());
    SetWindowTextW(edit, L"bcc");
    const HWND results = g_state->results;
    assert(!shortcut_list_mode() && g_state->displayed_results.size() > 20);
    SendMessageW(results, LB_SETTOPINDEX, 4, 0);
    preview(L"numbered-results.png");
    for (int n=1; n<=9; ++n) {
        const auto expected = item_key(*g_state->displayed_results.at(n+3));
        digit(n); digit(n,true); one(expected);
        assert(GetWindowTextLengthW(edit) == 3);
    }
    SetWindowTextW(edit, L"zzzz-no-result-zzzz");
    assert(!g_state->last_result_rows); digit(1); key(VK_RETURN);
    assert(g_pending_applies.empty() && g_state->replacement_slot == -1);
    key(VK_ESCAPE);
    SendMessageW(g_state->filter, CB_SETCURSEL, 3, 0); populate_results();
    assert(!shortcut_list_mode() && !GetWindowTextLengthW(edit));
    digit(1); assert(g_pending_applies.empty() && g_state->replacement_slot == -1);
    key(VK_ESCAPE);
    SendMessageW(edit, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
    SendMessageW(edit, WM_LBUTTONUP, 0, MAKELPARAM(3, 4));
    digit(3); assert(GetWindowTextLengthW(edit) == 1 && g_pending_applies.empty());
    key(VK_ESCAPE);
    g_test_keyboard_modifiers = MOD_CONTROL; key('F'); g_test_keyboard_modifiers = 0;
    digit(1); assert(GetWindowTextLengthW(edit) == 1 && g_pending_applies.empty());
    key(VK_ESCAPE);
    hold(); SendMessageW(window, WM_COMMAND, kPreferencesId, 0); tab_up();
    assert(g_state->settings_visible && !recent_visible() && filter_name() == L"全部");
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0);
    key(VK_TAB); SetWindowTextW(edit, L"bcc"); tab_up();
    assert(!recent_visible() && filter_name() == L"全部"); key(VK_ESCAPE);
    settings.result_digit_shortcut = false;
    digit(1); one(pinned[0]);
    SetWindowTextW(edit, L"bcc"); SendMessageW(edit, EM_SETSEL, 3, 3);
    digit(1); GetWindowTextW(edit, text, 64);
    assert(std::wstring_view(text) == L"bcc1" && g_pending_applies.empty());
    std::cout << "PASS 1-9 visible results, empty search/filter, IME, keypad, Ctrl+F, click, switch and autorepeat\n";

    // A search can appear under a stationary pointer. Hidden tools must not fire.
    const auto list2 = g_state->results;
    const auto click = [&](int row, int action) {
        RECT r{};
        assert(SendMessageW(list2, LB_GETITEMRECT, row, reinterpret_cast<LPARAM>(&r)) != LB_ERR);
        const auto at = MAKELPARAM(r.right - ui_px(kResultActionWidth) * (5 - 2 * action) / 2, (r.top + r.bottom) / 2);
        SendMessageW(list2, WM_LBUTTONDOWN, MK_LBUTTON, at);
        SendMessageW(list2, WM_LBUTTONUP, 0, at);
        assert(!g_state->result_click_pending && g_pending_applies.empty());
    };
    settings.result_digit_shortcut = true;
    settings.favorites.clear(); settings.pinned.clear();
    SetWindowTextW(edit, L"bcc");
    assert(!g_state->mixed_results && !IsWindowVisible(g_state->version_label));
    const auto initial = settings;
    const auto saved = g_test_settings_write_count;
    for (int i = 0; i < 3; ++i) {
        SendMessageW(list2, LB_SETCURSEL, 0, 0);
        click(1, i);
        assert(SendMessageW(list2, LB_GETCURSEL, 0, 0) == 1);
        assert(settings == initial && saved == g_test_settings_write_count);
    }
    const auto favorite = item_key(*g_state->displayed_results.at(1));
    click(1, 1);
    assert(contains_key(settings.favorites, favorite));
    // Favoriting changes the order. Track the selected item, not its old screen row.
    const auto ranked = SendMessageW(list2, LB_GETCURSEL, 0, 0);
    assert(ranked >= 0 && ranked < 9 && item_key(*g_state->displayed_results.at(ranked)) == favorite);
    SendMessageW(list2, LB_SETCURSEL, ranked == 2 ? 3 : 2, 0);
    preview(L"result-actions.png");
    click(static_cast<int>(ranked), 1); // The visible star works without a hover first.
    assert(settings.favorites.empty() && settings.slots == initial.slots);
    std::cout << "PASS blank action area selects only; visible star toggles on and off\n";

    auto preset = catalog.front();
    preset.item_type = L"preset"; preset.source = "preset"; preset.category = L"预设";
    preset.display_name = L"BCC Bloom"; preset.file_path = L"fixture-only.ffx"; preset.match_name.clear();
    g_state->base_catalog = {preset, *g_state->displayed_results.at(0)};
    rebuild_customized_catalog(); populate_results();
    assert(g_state->mixed_results && g_state->displayed_results.size() == 2);
    preview(L"mixed-results.png");
    key(VK_TAB); tab_up();
    assert(filter_name() == L"效果" && !g_state->mixed_results && g_state->displayed_results.size() == 1);
    key(VK_TAB); tab_up();
    assert(filter_name() == L"预设" && !g_state->mixed_results && g_state->displayed_results.size() == 1);
    set_theme_mode(xfx::ThemeMode::Light);
    key(VK_ESCAPE); key(VK_ESCAPE);
    g_state->base_catalog = catalog; rebuild_customized_catalog();
    SetWindowTextW(edit, L"bcc");
    assert(g_state->last_result_rows > 9 && !g_state->mixed_results);
    preview(L"search-light.png");
    std::cout << "PASS type labels reserved for mixed searches\n";
}
