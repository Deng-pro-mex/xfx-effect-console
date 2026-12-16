#pragma once

// A newly published list often slides under the pointer. That must not count
// as a decision to select a different row. A real move still previews a row.
void protect_result_selection() {
    POINT cursor{};
    if (GetCursorPos(&cursor)) g_state->stationary_pointer = cursor;
    else g_state->stationary_pointer.reset();
}

// Shared by the EDIT, result list, toolbar and the closed filter. The popup,
// text composition and modal windows always get first refusal.
void reveal_search_page() {
    if (g_state->settings_visible) SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
    if (GetFocus() != g_state->search) SetFocus(g_state->search);
}

void escape_palette(LPARAM flags) {
    if (!g_state || g_state->modal_depth || g_state->applying_item || g_state->search_composing ||
        (flags & (1L << 30))) return;
    guarded_callback([&]() -> LRESULT {
        if (g_state->home.tab != HomeNavigation::Tab::Up) { end_home_tab(); return 0; }
        if (cancel_slot_interaction()) return 0;
        if (g_state->settings_visible) { reveal_search_page(); return 0; }
        const HWND edit = g_state->search;
        if (GetWindowTextLengthW(edit)) {
            SetFocus(edit);
            SetWindowTextW(edit, L""); // EN_CHANGE publishes the only new view
        } else if (SendMessageW(g_state->filter, CB_GETCURSEL, 0, 0) > 0) {
            SetFocus(edit);
            SendMessageW(g_state->filter, CB_SETCURSEL, 0, 0);
            populate_results();
        } else if (g_state->home.navigated) {
            SetFocus(edit);
            enter_number_input();
        } else {
            PostMessageW(g_state->window, WM_CLOSE, 0, 0);
        }
        return 0;
    });
}

void cycle_filter() {
    const auto combo = g_state->filter;
    const auto total = SendMessageW(combo, CB_GETCOUNT, 0, 0);
    if (total <= 0) return;
    const auto selected = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    const int step = (current_modifiers() & MOD_SHIFT) ? -1 : 1;
    const auto next = selected < 0 ? 0 : (selected + step + total) % total;
    SendMessageW(combo, CB_SETCURSEL, next, 0);
    // Mouse and keyboard must resize to the same number of rows.
    SendMessageW(g_state->window, WM_COMMAND, MAKEWPARAM(kFilterId, CBN_SELCHANGE),
                 reinterpret_cast<LPARAM>(combo));
}

// A wheel/scrollbar move can hide the selected row. Keep the highlight in
// the viewport; Enter must never stage a different, off-screen effect.
bool select_visible_result(HWND list) {
    if (!IsWindowVisible(list) || shortcut_list_mode()) return false;
    const auto first = SendMessageW(list, LB_GETTOPINDEX, 0, 0);
    const auto count = SendMessageW(list, LB_GETCOUNT, 0, 0);
    const auto height = SendMessageW(list, LB_GETITEMHEIGHT, 0, 0);
    const auto selected = SendMessageW(list, LB_GETCURSEL, 0, 0);
    RECT client{};
    if (first < 0 || count <= first || height <= 0 || selected < 0 ||
        !GetClientRect(list, &client) || client.bottom < height) return false;
    const auto last = (std::min)(count, first + client.bottom / height) - 1;
    const auto next = std::clamp(selected, first, last);
    if (next == selected) return false;
    SendMessageW(list, LB_SETCURSEL, next, 0);
    return true;
}

bool result_navigation(WPARAM key, LPARAM flags, bool in_edit) {
    if (key == VK_ESCAPE) { escape_palette(flags); return true; }
    if (g_state->modal_depth || g_state->applying_item || g_state->result_click_pending ||
        g_state->result_drag_armed) return true;
    if (navigate_home(key, flags)) return true;
    if (key == VK_RETURN) {
        if (!(flags & (1L << 30))) {
            if (g_state->settings_visible) reveal_search_page();
            else if (select_visible_result(g_state->results)) {
                protect_result_selection();
                set_status(L"已定位到可见结果 · 再按 Enter 确认");
            } else execute_selected();
        }
        return true;
    }
    if (key == VK_TAB && !(current_modifiers() & ~MOD_SHIFT)) {
        if (home_tab_down(flags)) return true;
        if (!(flags & (1L << 30))) cycle_filter();
        return true;
    }
    if ((key == 'F' || key == 'A') && current_modifiers() == MOD_CONTROL) {
        reveal_search_page();
        if (key == 'F') enter_number_input();
        SendMessageW(g_state->search, EM_SETSEL, 0, -1);
        return true;
    }
    if (key != VK_DOWN && key != VK_UP && key != VK_NEXT && key != VK_PRIOR) return false;
    if (current_modifiers()) return false;
    if (g_state->settings_visible) { reveal_search_page(); return true; }
    protect_result_selection();
    const HWND list = g_state->results;
    if (shortcut_list_mode()) return true;
    if (g_state->home.text_entry) {
        leave_number_input();
        set_status(kResultHelp);
    }
    // Keep the caret/IME in the EDIT. Typing after an arrow refines the query.
    const auto count = SendMessageW(list, LB_GETCOUNT, 0, 0);
    if (count <= 0) return true;
    const auto current = SendMessageW(list, LB_GETCURSEL, 0, 0);
    if (!in_edit && key == VK_UP && current <= 0) { SetFocus(g_state->search); return true; }
    RECT bounds{}; GetClientRect(list, &bounds);
    const auto height = (std::max)(LRESULT{1}, SendMessageW(list, LB_GETITEMHEIGHT, 0, 0));
    const auto jump = (key == VK_NEXT || key == VK_PRIOR) ? (std::max)(LRESULT{1}, bounds.bottom / height) : 1;
    const auto next = std::clamp(current + (key == VK_DOWN || key == VK_NEXT ? jump : -jump), LRESULT{0}, count - 1);
    if (next != current) {
        SendMessageW(list, LB_SETCURSEL, next, 0);
        InvalidateRect(list, nullptr, FALSE); // scrolling renumbers visible shortcuts
    }
    return true;
}
