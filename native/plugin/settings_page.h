#pragma once

// The header replaces the search toolbar. Both tabs share the same height,
// so switching tabs never moves the window or the pointer target.
struct SettingsGrid {
    static constexpr int pad = 18, gap = 8, row = 30;
    static constexpr int extent = 248;
    int x, width, stride, group_gap, section;

    explicit SettingsGrid(int panel_width, int available = extent) {
        width = std::clamp(panel_width - 124, 1, 248);
        x = panel_width - pad - width;
        constexpr int extra = extent - 6 * row;
        const int spare = std::clamp(available - 6 * row, 0, extra);
        stride = row + spare * 10 / extra;
        group_gap = spare - 5 * (stride - row) - spare * 6 / extra;
        section = 58 + (std::clamp(available, 3 * 58, extent) - 3 * 58) * 3 / 8;
    }
    int field_y(int index) const { return index * stride + (index >= 3 ? group_gap : 0); }
};

int settings_field_width(int width) { return SettingsGrid(width).width; }

HWND settings_page_tab() { return g_state->management ? g_state->manage_tab : g_state->general_tab; }

template<class Move, class Show>
void layout_settings(int width, int available, const Move& move, const Show& show) {
    if (!g_state->settings_initialized) return;
    const bool open = g_state->settings_visible;
    if (!open && !(GetWindowLongPtrW(g_state->general_tab, GWL_STYLE) & WS_VISIBLE)) return;
    const bool manage = open && g_state->management;
    const auto put = [&](HWND child, bool visible, int x, int y, int w, int h) {
        if (visible) move(child, x, y, w, h);
        show(child, visible);
    };
    put(g_state->general_tab, open, 8, 8, 48, 34);
    put(g_state->manage_tab, open, 64, 8, 84, 34);
    const SettingsGrid grid(width, available);
    constexpr int pad = SettingsGrid::pad, gap = SettingsGrid::gap;
    const int inner = width - 2 * pad;
    const auto field = [&](int index, HWND label, HWND combo) {
        const int y = 56 + grid.field_y(index);
        put(label, open && !manage, pad, y, grid.x - pad - gap, SettingsGrid::row);
        put(combo, open && !manage, grid.x, y, grid.width, SettingsGrid::row);
    };
    field(0, g_state->hotkey_label, g_state->hotkey_combo);
    field(1, g_state->slot_row_caption, g_state->slot_row_key);
    field(2, g_state->result_digit_caption, g_state->result_digit_key);
    field(3, g_state->ime_caption, g_state->ime_mode_combo);
    field(4, g_state->theme_caption, g_state->light_theme);
    field(5, g_state->outside_caption, g_state->outside_combo);

    // Align maintenance actions in pairs; keep the release link next to Update.
    const int half = (inner - gap) / 2;
    const auto group = [&](int index, HWND title, HWND first, HWND second, HWND link = nullptr) {
        const int y = 56 + index * grid.section;
        const int right = pad + half + gap;
        put(title, manage, pad, y, 84, 20);
        put(first, manage, pad, y + 26, half, 32);
        put(second, manage, right, y + 26, inner - half - gap - (link ? 32 + gap : 0), 32);
        if (link) put(link, manage, width - pad - 32, y + 26, 32, 32);
    };
    group(0, g_state->library_caption, g_state->refresh, g_state->dictionary);
    put(g_state->count, manage, pad + 86, 56, inner - 86, 20);
    group(1, g_state->backup_caption, g_state->import_settings, g_state->export_settings);
    group(2, g_state->support_caption, g_state->export_log_button, g_state->update_button, g_state->github_button);
}

void paint_settings_header(const DRAWITEMSTRUCT& item) {
    const int saved = SaveDC(item.hDC);
    if (!saved) return;
    const bool active = item.hwndItem == settings_page_tab();
    const auto hover = g_state->button_hovers.find(item.hwndItem);
    const bool over = hover != g_state->button_hovers.end() && hover->second.hovered;
    const bool focus = (item.itemState & ODS_FOCUS) != 0;
    const auto& c = colors();
    RECT rect = item.rcItem;
    FillRect(item.hDC, &rect, g_state->background_brush);
    if (over || (focus && !active)) {
        RECT shade = rect; InflateRect(&shade, -1, -ui_px(3));
        xfx::paint_round_rect(item.hDC, shade, c.button, static_cast<float>(ui_px(5)), focus ? c.accent : c.button);
    }
    wchar_t label[32]{}; GetWindowTextW(item.hwndItem, label, 32);
    panel_label(item.hDC, label, rect, active || over || focus ? c.text : c.muted, DT_CENTER);
    if (active) {
        rect.top = rect.bottom - ui_px(2);
        rect.left += ui_px(10); rect.right -= ui_px(10);
        SetDCBrushColor(item.hDC, c.accent);
        FillRect(item.hDC, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    RestoreDC(item.hDC, saved);
}

// Settings is not a dialog: left/right switch tabs, Tab visits visible actions.
void enter_number_input();
bool settings_header_key(HWND source, UINT message, WPARAM key, LPARAM flags) {
    if (!g_state || !g_state->settings_visible || g_state->modal_depth || g_state->search_composing) return false;
    if (message == WM_KEYDOWN && key == 'F' && current_modifiers() == MOD_CONTROL) {
        if (!(flags & (1L << 30))) {
            SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
            enter_number_input();
            SendMessageW(g_state->search, EM_SETSEL, 0, -1);
        }
        return true;
    }
    if (source != g_state->general_tab && source != g_state->manage_tab) return false;
    if (message == WM_KEYDOWN && (key == VK_LEFT || key == VK_RIGHT) && !current_modifiers()) {
        SendMessageW(g_state->window, WM_COMMAND, key == VK_LEFT ? kGeneralTabId : kManageTabId, 0);
        return true;
    }
    if (message == WM_CHAR && key > VK_SPACE && key != 127 && !(current_modifiers() & ~MOD_SHIFT)) {
        SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
        if (key >= L'0' && key <= L'9') enter_number_input();
        SendMessageW(g_state->search, WM_CHAR, key, flags);
        return true;
    }
    return false;
}

// The palette is a modeless popup, not a dialog. Use the visual row order
// rather than HWND creation order; disabled update actions are skipped.
bool settings_tab(HWND source, LPARAM flags) {
    if (!g_state || !g_state->settings_visible || (current_modifiers() & ~MOD_SHIFT)) return false;
    if (g_state->modal_depth || g_state->search_composing || (flags & (1L << 30))) return true;
    const HWND order[] = {g_state->general_tab, g_state->manage_tab, g_state->preferences,
        g_state->hotkey_combo, g_state->slot_row_key,
        g_state->result_digit_key, g_state->ime_mode_combo, g_state->light_theme, g_state->outside_combo,
        g_state->refresh, g_state->dictionary, g_state->import_settings, g_state->export_settings,
        g_state->export_log_button, g_state->update_button, g_state->github_button};
    const int count = static_cast<int>(std::size(order));
    int pos = -1;
    for (int i = 0; i < count; ++i) if (order[i] == source) { pos = i; break; }
    if (pos < 0) pos = 2; // enter the current page from a non-tabstop
    const int step = (current_modifiers() & MOD_SHIFT) ? -1 : 1;
    for (int i = 0; i < count; ++i) {
        pos = (pos + step + count) % count;
        if (IsWindowVisible(order[pos]) && IsWindowEnabled(order[pos])) {
            SetFocus(order[pos]);
            break;
        }
    }
    return true;
}

// Explicit choices only. Never rewrite legacy AutoClose/FixedWindow on open.
int outside_choice(const xfx::Settings& settings) {
    return xfx::should_close_console(settings.auto_close, settings.fixed_window, 0) ? 0 : 1;
}

constexpr const wchar_t* kSettingsHelp = L"自动保存  ·  Esc 返回搜索";
const wchar_t* settings_help() { return g_state->management ? L"Esc 返回搜索" : kSettingsHelp; }
