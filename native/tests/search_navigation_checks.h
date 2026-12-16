#pragma once

// Native messages on this isolated window only; no AE calls or pointer injection.
static void check_search_navigation(const std::vector<xfx::CatalogItem>& catalog, const fs::path& output) {
    using namespace ui_update_checks;
    assert(catalog.size() == 1203);
    g_state->base_catalog = catalog;
    rebuild_customized_catalog();
    const HWND edit = g_state->search;
    const HWND window = g_state->window;
    place_test_window(window);
    const auto type = [&](const wchar_t* query) { assert(SetWindowTextW(edit, query)); };
    const auto key = [&](UINT code, UINT modifiers = 0, LPARAM flags = 0) {
        g_test_keyboard_modifiers = modifiers;
        SendMessageW(edit, WM_KEYDOWN, code, flags);
        g_test_keyboard_modifiers.reset();
    };
    const auto settings = [&] { SendMessageW(window, WM_COMMAND, kPreferencesId, 0); };
    const auto selected = [] { return SendMessageW(g_state->results, LB_GETCURSEL, 0, 0); };
    const auto top = [] { return SendMessageW(g_state->results, LB_GETTOPINDEX, 0, 0); };
    const auto selected_key = [&] { return item_key(*g_state->displayed_results.at(selected())); };
    const auto preview = [&](const wchar_t* name) {
        complete_visible_frame();
        if (!output.empty()) save_test_preview(window, output / name);
    };
    g_pending_applies.clear();
    SetFocus(edit);
    type(L"bcc");
    const auto list = g_state->results;
    assert(GetWindowLongPtrW(list, GWL_STYLE) & LBS_NODATA);
    const auto expected = g_state->engine->search(L"bcc");
    assert(expected.size() > 16 && expected.size() == g_state->displayed_results.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        const auto data = SendMessageW(list, LB_GETITEMDATA, i, 0);
        assert(data && data != LB_ERR && *reinterpret_cast<const xfx::CatalogItem*>(data) == expected[i].item);
    }
    assert(SendMessageW(list, LB_GETITEMDATA, expected.size(), 0) == LB_ERR);
    assert(selected() == 0);
    key(VK_DOWN); assert(selected() == 1 && GetFocus() == edit);
    key(VK_UP); assert(selected() == 0);
    key(VK_NEXT); assert(selected() > 1 && GetFocus() == edit);
    key(VK_PRIOR); assert(selected() == 0);
    key('F', MOD_CONTROL);
    DWORD start = 1, end = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    assert(start == 0 && end == 3);
    key(VK_TAB, MOD_SHIFT); assert(filter_name() == L"最近" && !g_state->last_result_rows);
    for (const auto& group : {g_state->slot_buttons, g_state->slot_row_buttons, g_state->layer_style_buttons})
        for (HWND button : group) assert(!IsWindowVisible(button));
    RECT empty{}; GetClientRect(window, &empty);
    assert(std::abs(empty.bottom - ui_px(56 + kResultHeight + kFooterHeight)) <= 1);
    preview(L"search-empty.png");
    key(VK_TAB); assert(filter_name() == L"全部" && selected() == 0);
    key(VK_TAB); assert(filter_name() == L"效果");
    SendMessageW(list, LB_SETCURSEL, 12, 0);
    SendMessageW(list, LB_SETTOPINDEX, 8, 0);
    const auto previous = selected_key();
    preview(L"search-results.png");
    // Open settings on a scrolled, filtered result; leave Management by both exits.
    const auto searches_before = g_test_search_count;
    for (const bool escape : {false, true}) {
        SendMessageW(g_state->preferences, BM_CLICK, 0, 0);
        assert(GetFocus() == g_state->general_tab && !IsWindowVisible(list));
        SendMessageW(g_state->manage_tab, BM_CLICK, 0, 0);
        assert(GetFocus() == g_state->manage_tab && IsWindowVisible(g_state->refresh));
        if (escape) SendMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
        else SendMessageW(g_state->preferences, BM_CLICK, 0, 0);
        complete_visible_frame();
        assert(!g_state->settings_visible && GetFocus() == edit && IsWindowVisible(list));
        assert(filter_name() == L"效果" && GetWindowTextLengthW(edit) == 3 && g_state->results == list);
        assert(top() == 8 && selected() == 12 && selected_key() == previous);
        assert(g_test_search_count == searches_before && g_pending_applies.empty());
    }
    std::cout << "PASS empty list height and scrolled selection after Back and Esc from Management\n";
    // Force the same stationary-pointer WM_MOUSEMOVE Windows posts after a resize.
    POINT anchor{20, 8}; ClientToScreen(list, &anchor);
    g_state->stationary_pointer = anchor;
    SendMessageW(list, WM_MOUSEMOVE, 0, MAKELPARAM(20, 8));
    assert(selected() == 12 && top() == 8);
    SendMessageW(list, WM_MOUSEMOVE, 0, MAKELPARAM(21, 9)); // slight jitter
    assert(selected() == 12);
    SendMessageW(list, WM_MOUSEMOVE, 0, MAKELPARAM(20, ui_px(kResultHeight) + 8));
    assert(selected() == 9); // moving to another row still previews it
    SendMessageW(list, LB_SETCURSEL, 12, 0);
    protect_result_selection();
    begin_slot_replacement(9);
    assert(g_state->result_tooltip.find(L"点击绑定") != std::wstring::npos);
    assert(top() == 8 && selected_key() == previous && GetWindowTextLengthW(edit) == 3);
    type(L"glow");
    preview(L"slot-picker.png");
    key(VK_ESCAPE);
    assert(g_state->result_tooltip.find(L"左键应用") != std::wstring::npos);
    assert(filter_name() == L"效果" && GetWindowTextLengthW(edit) == 3 && selected_key() == previous);
    assert(top() == 8 && selected() == 12 && g_state->settings.slots[0].empty());
    begin_slot_replacement(9);
    type(L"ADBE Glo2");
    const auto picked = selected_key();
    key(VK_RETURN);
    assert(g_state->settings.slots[0] == picked && g_state->replacement_slot < 0);
    assert(selected_key() == previous && top() == 8 && filter_name() == L"效果");
    assert(g_pending_applies.empty());
    undo_slot_edit();
    assert(g_state->settings.slots[0].empty() && selected_key() == previous);
    // Reordering must keep the same item, not an index that now means something else.
    begin_slot_replacement(9);
    toggle_pinned(previous); assert(selected() == 0 && selected_key() == previous);
    key(VK_ESCAPE);
    assert(g_state->replacement_slot == -1 && selected() == 0 && selected_key() == previous);
    toggle_pinned(previous); assert(selected_key() == previous);
    toggle_favorite_key(previous); assert(selected_key() == previous);
    key(VK_TAB); key(VK_TAB);
    assert(filter_name() == L"收藏" && selected_key() == previous && g_state->last_result_rows == 1);
    toggle_favorite_key(previous);
    assert(!g_state->last_result_rows && selected() == LB_ERR);
    key(VK_RETURN); assert(g_pending_applies.empty());
    const auto searches = g_test_search_count;
    key(VK_ESCAPE); key(VK_ESCAPE, 0, 1L << 30);
    assert(g_test_search_count == searches + 1 && !GetWindowTextLengthW(edit) && filter_name() == L"收藏");
    key(VK_ESCAPE); assert(shortcut_list_mode() && IsWindow(window));
    key(VK_RETURN); assert(g_state->replacement_slot == 9);
    key(VK_ESCAPE); assert(shortcut_list_mode() && g_pending_applies.empty());
    key('3'); assert(g_state->replacement_slot == 11 && g_pending_applies.empty());
    key(VK_ESCAPE); assert(shortcut_list_mode());
    key('2', MOD_CONTROL); assert(g_state->replacement_slot < 0 && g_pending_applies.empty());
    key(VK_DOWN); key(VK_RIGHT); key(VK_RETURN);
    assert(g_state->replacement_slot == 1 && g_pending_applies.empty());
    key(VK_ESCAPE); assert(shortcut_list_mode());
    type(L"bcc");
    g_state->search_composing = true;
    key(VK_RETURN); key(VK_ESCAPE);
    g_state->search_composing = false;
    assert(GetWindowTextLengthW(edit) == 3 && g_pending_applies.empty());
    settings(); assert(g_state->settings_visible);
    wchar_t status[256]{}; GetWindowTextW(g_state->status, status, 256);
    assert(wcsstr(status, L"返回搜索") && !wcsstr(status, L"Enter 应用"));
    preview(L"search-settings.png");
    key(VK_RETURN); assert(!g_state->settings_visible && g_pending_applies.empty());
    GetWindowTextW(g_state->status, status, 256);
    assert(wcsstr(status, L"命中") && wcsstr(status, L"Enter 应用"));
    settings(); type(L"blur");
    assert(!g_state->settings_visible && g_state->last_result_rows && GetFocus() == edit);
    key(VK_DOWN);
    const auto chosen = selected_key();
    key(VK_RETURN); key(VK_RETURN, 0, 1L << 30);
    assert(g_pending_applies.size() == 1 && g_pending_applies.front().item_key == chosen);
    g_pending_applies.clear();
    SetFocus(g_state->results);
    SendMessageW(g_state->results, WM_CHAR, L'x', 0);
    assert(GetFocus() == edit && GetWindowTextLengthW(edit) == 5);
    type(L"bcc");
    SendMessageW(g_state->results, LB_SETTOPINDEX, 5, 0);
    assert(top() == 5 && g_state->last_result_rows >= 16);
    key(VK_RETURN); assert(g_pending_applies.empty() && selected() == 5);
    SendMessageW(g_state->results, WM_VSCROLL, MAKEWPARAM(SB_PAGEDOWN, 0), 0);
    assert(top() > 5 && selected() == top());
    SendMessageW(g_state->results, LB_SETTOPINDEX, 5, 0);
    key('9', MOD_ALT); assert(g_pending_applies.empty());
    key('2');
    assert(g_pending_applies.size() == 1 && g_pending_applies.front().item_key == item_key(expected[6].item));
    g_pending_applies.clear();
    // Replace the index while Settings still owns a hidden view. Old rows must stay readable
    // until the next publication, then disappear (including the cached query).
    settings();
    std::weak_ptr<const xfx::SearchEngine> prior = g_state->engine;
    g_state->base_catalog = g_test_catalog;
    rebuild_customized_catalog();
    assert(!prior.expired() && !execute_selected() && !visible_keys().empty());
    settings();
    assert(prior.expired() && !g_state->last_result_rows && g_pending_applies.empty());
    type(L"g");
    assert(g_state->last_result_rows == 2);
    type(L"gaussian");
    assert(g_state->last_result_rows == 1 && selected_key() == L"ADBE Gaussian Blur 2");
    type(L"glow");
    assert(g_state->last_result_rows == 1 && selected_key() == L"ADBE Glo2");
    g_state->settings.slots[0] = L"ADBE Gaussian Blur 2";
    g_state->settings.row_slots[0] = L"ADBE Glo2";
    assert(slot_cell_label(0) == L"高斯模糊" && slot_row_cell_label(0) == L"发光");
    g_state->settings.slot_labels[0] = L"柔化一键";
    type(L"");
    assert(slot_cell_label(0) == L"柔化一键" && slot_cell_label(1) == L"空");
    preview(L"search-home.png");
    std::cout << "PASS virtual rows, navigation, IME, Esc, scrolled slots, no hidden apply, rank and catalog invalidation\n";
}
