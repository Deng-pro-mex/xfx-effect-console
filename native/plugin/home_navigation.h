#pragma once

// Visual order is top row 0..8, bottom row 9..17. The binding editor uses
// the opposite order; only translate at the point where editing actually starts.
constexpr UINT_PTR kRecentHoldTimer = 0xB01A;
constexpr UINT kRecentHoldMs = 250;
constexpr auto kHomeHelp = L"↓ 第二排  ·  按住 Tab 看最近使用";
constexpr auto kRecentHelp = L"按住 Tab 看最近使用";
constexpr auto kInputHelp = L"数字输入";
constexpr auto kResultHelp = L"Enter 应用";
const xfx::CatalogItem* catalog_item_by_key(const std::wstring& key);
xfx::ScriptReply execute_item(const xfx::CatalogItem& item, std::uint64_t request_id);
std::wstring slot_row_display_label(int slot);
void protect_result_selection();
void cycle_filter();
void describe_results(const wchar_t* query, const std::wstring& filter, bool home);

bool recent_visible() { return g_state->home.tab == HomeNavigation::Tab::Recent; }

void invalidate_home_cursor(int cell) {
    if (cell >= 9) {
        const HWND button = g_state->slot_row_buttons[cell - 9];
        if (button) InvalidateRect(button, nullptr, FALSE);
    } else if (cell >= 0 && g_state->results) {
        RECT rect{};
        if (SendMessageW(g_state->results, LB_GETITEMRECT, cell, reinterpret_cast<LPARAM>(&rect)) != LB_ERR)
            InvalidateRect(g_state->results, &rect, FALSE);
    }
}

void home_cursor(int next, bool navigated) {
    auto& home = g_state->home;
    const int old = home.cursor;
    home.cursor = next;
    home.navigated = navigated;
    if (next == old) return;
    if (navigated && next >= 0 && next < 9 && !recent_visible() &&
        SendMessageW(g_state->results, LB_GETCURSEL, 0, 0) != next)
        SendMessageW(g_state->results, LB_SETCURSEL, next, 0);
    invalidate_home_cursor(old);
    invalidate_home_cursor(next);
}

void describe_home_cell(int cell) {
    if (recent_visible()) {
        const auto* item = catalog_item_by_key(g_state->home.recent[cell]);
        set_status(item ? L"最近使用  ·  " + item_display_label(*item) : L"最近使用  ·  空");
    } else {
        const auto& key = (cell < 9 ? g_state->settings.slots : g_state->settings.row_slots)[cell % 9];
        const auto name = key.empty() ? L"Enter 绑定" :
            cell < 9 ? slot_display_label(cell) : slot_row_display_label(cell - 9);
        const auto position = std::wstring(cell < 9 ? L"第一排 " : L"第二排 ") + std::to_wstring(cell % 9 + 1);
        set_status(position + L"  ·  " + name);
    }
}

void leave_number_input() {
    if (!g_state->home.text_entry) return;
    g_state->home.text_entry = false;
    if (g_state->results) InvalidateRect(g_state->results, nullptr, FALSE);
}

void refresh_home_faces() {
    if (g_state->results) InvalidateRect(g_state->results, nullptr, FALSE);
    for (HWND button : g_state->slot_row_buttons) if (button) InvalidateRect(button, nullptr, FALSE);
    protect_result_selection();
    // Button tips describe editing, which is never available in the read-only view.
    if (g_state->tooltip) SendMessageW(g_state->tooltip, TTM_ACTIVATE, !recent_visible(), 0);
    update_result_tooltip(ResultAction::None, -1, true);
}

void cancel_recent_press() {
    auto& home = g_state->home;
    const int pressed = std::exchange(home.pressed, -1);
    if (pressed < 0) return;
    const HWND source = pressed < 9 ? g_state->results : g_state->slot_row_buttons[pressed - 9];
    if (source && GetCapture() == source) ReleaseCapture();
}

void end_home_tab() {
    auto& home = g_state->home;
    if (home.tab == HomeNavigation::Tab::Up) return;
    KillTimer(g_state->window, kRecentHoldTimer);
    const bool recent = recent_visible();
    home.tab = HomeNavigation::Tab::Up;
    if (!recent) return;
    cancel_recent_press();
    home.cursor = home.saved_cursor;
    home.navigated = home.saved_navigation;
    home.text_entry = home.saved_text_entry;
    refresh_home_faces();
    if (!g_state->settings_visible && shortcut_list_mode()) describe_results(L"", L"全部", true);
}

void enter_number_input() {
    if (g_state->settings_visible || g_state->replacement_slot >= 0 || g_state->search_composing) return;
    end_home_tab();
    g_state->home.text_entry = true;
    if (shortcut_list_mode()) home_cursor(-1, false);
    if (g_state->results) InvalidateRect(g_state->results, nullptr, FALSE);
    set_status(kInputHelp);
}

void start_recent_view() {
    auto& home = g_state->home;
    if (home.tab != HomeNavigation::Tab::Pending) return;
    // A queued timer from a previous press must not turn a tap into a hold.
    const auto elapsed = GetTickCount64() - home.started;
    if (elapsed < kRecentHoldMs) {
        SetTimer(g_state->window, kRecentHoldTimer, kRecentHoldMs - static_cast<UINT>(elapsed), nullptr);
        return;
    }
    KillTimer(g_state->window, kRecentHoldTimer);
    if (!digit_shortcut_allowed() || !shortcut_list_mode() || current_modifiers() || GetCapture()) {
        end_home_tab(); return;
    }
    // Snapshot keys, never pointers or the user’s bindings. A completed apply may
    // reorder history or refresh the catalog while Tab is still down.
    home.recent.fill({});
    size_t count = 0;
    for (const auto& key : g_state->settings.recent) {
        if (key.empty() || !catalog_item_by_key(key) ||
            std::find(home.recent.begin(), home.recent.begin() + count, key) != home.recent.begin() + count) continue;
        home.recent[count++] = key;
        if (count == home.recent.size()) break;
    }
    home.saved_cursor = home.cursor;
    home.saved_navigation = home.navigated;
    home.saved_text_entry = home.text_entry;
    home.tab = HomeNavigation::Tab::Recent;
    home.cursor = 0; home.navigated = home.text_entry = false;
    refresh_home_faces();
    set_status(count ? L"最近使用  ·  松开 Tab 返回" : L"暂无最近使用  ·  松开 Tab 返回");
}

bool home_tab_down(LPARAM flags) {
    if (!digit_shortcut_allowed() || !shortcut_list_mode() || current_modifiers()) return false;
    if ((flags & (1L << 30)) || GetCapture()) return true;
    end_home_tab();
    g_state->home.started = GetTickCount64();
    if (!SetTimer(g_state->window, kRecentHoldTimer, kRecentHoldMs, nullptr)) return false;
    g_state->home.tab = HomeNavigation::Tab::Pending;
    return true;
}

bool home_tab_up(UINT message, WPARAM key) {
    if (key != VK_TAB || (message != WM_KEYUP && message != WM_SYSKEYUP) ||
        g_state->home.tab == HomeNavigation::Tab::Up) return false;
    const bool tap = !recent_visible() && GetTickCount64() - g_state->home.started < kRecentHoldMs;
    end_home_tab();
    if (tap && digit_shortcut_allowed() && shortcut_list_mode() && !current_modifiers()) cycle_filter();
    return true;
}

void apply_home_cell(int cell) {
    if (cell < 0 || cell >= 18 || (cell >= 9 && !g_state->settings.show_slot_row) ||
        !digit_shortcut_allowed() || !shortcut_list_mode() || g_state->home.pressed >= 0) return;
    if (recent_visible()) {
        const auto& key = g_state->home.recent[cell];
        if (const auto* item = catalog_item_by_key(key)) execute_item(*item, 0);
        else set_status(key.empty() ? L"这一格没有最近使用记录" : L"该项目已失效");
    } else if (cell < 9) {
        if (g_state->settings.slots[cell].empty()) begin_slot_replacement(cell + 9);
        else execute_slot(cell);
    } else {
        if (g_state->settings.row_slots[cell - 9].empty()) begin_slot_replacement(cell - 9);
        else execute_row_slot(cell - 9);
    }
}

bool navigate_home(WPARAM key, LPARAM flags) {
    if (key != VK_RETURN && key != VK_UP && key != VK_DOWN && key != VK_LEFT && key != VK_RIGHT) return false;
    if (!shortcut_list_mode() || !digit_shortcut_allowed() || current_modifiers()) return false;
    auto& home = g_state->home;
    if (key == VK_RETURN) {
        if (!(flags & (1L << 30)) && home.tab != HomeNavigation::Tab::Pending) apply_home_cell(home.cursor);
        return true;
    }
    if (home.text_entry && (key == VK_LEFT || key == VK_RIGHT)) return false;
    const int cell = home.cursor;
    int next = cell;
    if (cell < 0) next = 0;
    else if (key == VK_DOWN && cell < 9 && g_state->settings.show_slot_row) next += 9;
    else if (key == VK_UP && cell >= 9) next -= 9;
    else if (key == VK_RIGHT && cell % 9 != 8) ++next;
    else if (key == VK_LEFT && cell % 9 != 0) --next;
    leave_number_input();
    protect_result_selection();
    home_cursor(next, true);
    describe_home_cell(next);
    return true;
}

// While peeking, neither the underlying LISTBOX nor a binding button may own
// the press. A Tab release during a click must not apply the restored cell.
bool recent_pointer(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (!recent_visible()) return false;
    if (message == WM_CAPTURECHANGED || message == WM_CANCELMODE) { cancel_recent_press(); return false; }
    if (message == WM_CONTEXTMENU || message == WM_RBUTTONDOWN || message == WM_RBUTTONUP ||
        message == WM_LBUTTONDBLCLK || message == WM_MOUSEWHEEL) return true;
    if (message != WM_LBUTTONDOWN && message != WM_LBUTTONUP && message != WM_MOUSEMOVE) return false;
    const POINT point{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    RECT bounds{}; GetClientRect(hwnd, &bounds);
    int cell = -1;
    if (PtInRect(&bounds, point)) {
        if (hwnd == g_state->results) {
            const auto hit = SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lp);
            if (!HIWORD(hit) && LOWORD(hit) < 9) cell = LOWORD(hit);
        } else cell = 9 + GetDlgCtrlID(hwnd) - kSlotRowFirstId;
    }
    if (message == WM_LBUTTONDOWN && cell >= 0) {
        g_state->home.pressed = cell; SetCapture(hwnd);
    } else if (message == WM_LBUTTONUP) {
        const bool apply = cell >= 0 && g_state->home.pressed == cell && GetCapture() == hwnd;
        cancel_recent_press();
        if (apply) apply_home_cell(cell);
    } else if (message == WM_MOUSEMOVE && cell >= 0 && !(wp & MK_LBUTTON)) {
        POINT screen = point; ClientToScreen(hwnd, &screen);
        if (const auto anchor = g_state->stationary_pointer; anchor &&
            std::abs(screen.x - anchor->x) <= ui_px(2) && std::abs(screen.y - anchor->y) <= ui_px(2)) return true;
        g_state->stationary_pointer.reset();
        if (g_state->home.cursor != cell) {
            home_cursor(cell, true);
            describe_home_cell(cell);
        }
    }
    return true;
}

bool handle_slot_button(HWND hwnd, UINT message, WPARAM key, LPARAM flags) {
    if (home_tab_up(message, key)) return true;
    if (message == WM_KILLFOCUS || message == WM_CANCELMODE) end_home_tab();
    if (g_state->settings_visible || (message != WM_KEYDOWN && !recent_visible())) return false;
    if (message == WM_KEYDOWN && key == VK_TAB && home_tab_down(flags)) return true;
    const int id = GetDlgCtrlID(hwnd);
    if (id < kSlotRowFirstId || id >= kSlotRowFirstId + 9) return false;
    if (recent_visible() && recent_pointer(hwnd, message, key, flags)) return true;
    if (message == WM_KEYDOWN && !g_state->search_composing) {
        if (navigate_home(key, flags)) return true;
    }
    return false;
}
