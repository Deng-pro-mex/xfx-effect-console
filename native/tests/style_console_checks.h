#pragma once

// Own-window fixture only. The release link and network update are never invoked.
static void check_release_pair(bool home) {
    const HWND window = g_state->window;
    const auto rect = [window](HWND child) {
        assert(IsWindowVisible(child));
        return child_rect_in_parent(window, child);
    };
    assert(home == !g_state->settings_visible);
    const auto status = rect(g_state->status);
    RECT client{}; GetClientRect(window, &client);
    assert(bool(IsWindowVisible(g_state->version_label)) == !home);
    assert(g_state->tooltip_texts.at(203).find(L"设置") != std::wstring::npos);
    if (home) {
        assert(!IsWindowVisible(g_state->update_button) && !IsWindowVisible(g_state->github_button));
        if (!IsWindowVisible(g_state->undo_slot_button))
            assert(std::abs(client.right - status.right - ui_px(8)) <= 2);
        else assert(status.right < rect(g_state->undo_slot_button).left);
        assert(rect(g_state->layer_style_buttons[8]).bottom < status.top);
        const auto filter = rect(g_state->filter), capture = rect(g_state->capture), prefs = rect(g_state->preferences);
        assert(capture.left > filter.right && prefs.left > capture.right && prefs.top == capture.top);
        assert(capture.left - filter.right <= ui_px(5) && prefs.left - capture.right <= ui_px(5));
        return;
    }
    const auto version = rect(g_state->version_label);
    assert(std::abs(client.right - version.right - ui_px(SettingsGrid::pad)) <= 2);
    assert(status.right < version.left);
    wchar_t build[32]{}; GetWindowTextW(g_state->version_label, build, 32);
    assert(std::wstring(build) == L"v" + utf8_to_wide(kProductVersion));
    assert(!IsWindowVisible(g_state->search) && !IsWindowVisible(g_state->filter) && !IsWindowVisible(g_state->capture));
    assert(!IsWindowVisible(g_state->results) && !IsWindowVisible(g_state->layer_style_buttons[0]));
    const auto general = rect(g_state->general_tab), manage = rect(g_state->manage_tab), back = rect(g_state->preferences);
    assert(general.right < manage.left && manage.right < back.left && general.top == back.top);
    assert(!point_in_search_surface(window, {ui_px(48), ui_px(26)}));
    for (const auto* a : settings_control_targets()) {
        if (!IsWindowVisible(*a)) continue;
        const auto first = rect(*a);
        assert(first.left >= 0 && first.top > 0 && first.right <= client.right && first.bottom < status.top);
        for (const auto* b : settings_control_targets()) if (a != b && IsWindowVisible(*b)) {
            const auto other = rect(*b); RECT intersection{};
            assert(!IntersectRect(&intersection, &first, &other));
        }
    }
    for (HWND combo : {g_state->hotkey_combo, g_state->slot_row_key, g_state->result_digit_key,
                       g_state->ime_mode_combo, g_state->light_theme, g_state->outside_combo}) {
        assert(bool(IsWindowVisible(combo)) == !g_state->management);
        if (!g_state->management) {
            const auto pos = rect(combo), first = rect(g_state->hotkey_combo);
            assert(pos.left == first.left && pos.right == first.right && pos.top > general.bottom);
        }
    }
    for (HWND button : {g_state->refresh, g_state->dictionary, g_state->import_settings, g_state->export_settings,
                        g_state->export_log_button, g_state->update_button, g_state->github_button})
        assert(bool(IsWindowVisible(button)) == g_state->management);
    if (!g_state->management) {
        struct Field { HWND label, combo; const wchar_t* name; };
        const Field fields[]{
            {g_state->hotkey_label, g_state->hotkey_combo, L"面板快捷键"},
            {g_state->slot_row_caption, g_state->slot_row_key, L"快捷栏布局"},
            {g_state->result_digit_caption, g_state->result_digit_key, L"数字键用途"},
            {g_state->ime_caption, g_state->ime_mode_combo, L"输入法切换"},
            {g_state->theme_caption, g_state->light_theme, L"面板主题"},
            {g_state->outside_caption, g_state->outside_combo, L"切换窗口时"},
        };
        for (const auto& field : fields) {
            const auto box = rect(field.label), input = rect(field.combo);
            assert(std::abs(box.left - ui_px(SettingsGrid::pad)) <= 1 && box.right < input.left);
            assert(std::abs(box.top + box.bottom - input.top - input.bottom) <= 2);
            wchar_t name[64]{}; GetWindowTextW(field.label, name, 64);
            assert(std::wstring_view(name) == field.name);
            assert(g_state->text && g_state->text->width(name) <= box.right - box.left);
            const auto dc = GetDC(field.label);
            const auto old = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(field.label, WM_GETFONT, 0, 0)));
            SIZE extent{};
            assert(GetTextExtentPoint32W(dc, name, lstrlenW(name), &extent));
            SelectObject(dc, old); ReleaseDC(field.label, dc);
            assert(extent.cx <= box.right - box.left && extent.cy <= box.bottom - box.top);
        }
        return;
    }
    const auto update = rect(g_state->update_button), github = rect(g_state->github_button);
    assert(g_state->tooltip_texts.at(113).find(L"检查更新") != std::wstring::npos);
    assert(g_state->tooltip_texts.at(114).find(L"GitHub") != std::wstring::npos);
    assert(update.top == github.top && update.bottom == github.bottom);
    assert(github.left - update.right >= ui_px(3) && github.left - update.right <= ui_px(9));
    assert(github.right - github.left >= ui_px(24) - 1);
    assert(update.right - update.left >= ui_px(112) - 1);
    assert(rect(g_state->export_log_button).right < update.left && update.bottom <= status.top);
    const auto count = rect(g_state->count), dictionary = rect(g_state->dictionary);
    assert(count.right - count.left >= ui_px(168) - 1);
    assert(count.bottom < dictionary.top);
    for (HWND note : {g_state->count, g_state->general_tab, g_state->manage_tab}) {
        const auto box = rect(note);
        wchar_t sample[128]{};
        if (note == g_state->count) wcscpy_s(sample, L"1401 个效果  ·  10000 个预设");
        else GetWindowTextW(note, sample, 128);
        const auto role = note == g_state->count ? TextRole::Caption : TextRole::Body;
        assert(g_state->text && g_state->text->width(sample, role) <= box.right - box.left);
        const auto dc = GetDC(note);
        const auto old = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(note, WM_GETFONT, 0, 0)));
        SIZE extent{};
        assert(GetTextExtentPoint32W(dc, sample, lstrlenW(sample), &extent));
        SelectObject(dc, old); ReleaseDC(note, dc);
        assert(extent.cx <= box.right - box.left && extent.cy <= box.bottom - box.top);
    }
    const auto profile = rect(g_state->import_settings), log = rect(g_state->export_log_button);
    assert(count.bottom < profile.top && dictionary.bottom < profile.top && profile.bottom < log.top);
    assert(rect(g_state->refresh).left == profile.left && profile.left == log.left);
    assert(dictionary.right == github.right);
    POINT p{github.right - 3, github.bottom - 3};
    ClientToScreen(window, &p);
    assert(SendMessageW(window, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y)) == HTCLIENT);
    assert(!forward_edge_drag(g_state->github_button, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(github.right - github.left - 3, github.bottom - github.top - 3)));
}

// Check the actual LISTBOX cells, not just the widths requested by layout_controls.
static void check_strip_alignment() {
    const auto list = child_rect_in_parent(g_state->window, g_state->results);
    const int inset = ui_px(2);
    for (int i = 0; i < 9; ++i) {
        RECT first{};
        assert(SendMessageW(g_state->results, LB_GETITEMRECT, i, reinterpret_cast<LPARAM>(&first)) != LB_ERR);
        OffsetRect(&first, list.left, list.top);
        assert(first.left >= list.left && first.right <= list.right);
        const auto second = child_rect_in_parent(g_state->window, g_state->slot_row_buttons[i]);
        const auto style = child_rect_in_parent(g_state->window, g_state->layer_style_buttons[i]);
        assert(first.left == second.left && first.right == second.right);
        assert(first.left + inset == style.left && first.right - inset == style.right);
    }
}

static void check_strip_scaling() {
    for (const int dpi : {96, 120, 144, 168, 192}) for (int width = 360; width <= 640; ++width) {
        const double scale = dpi / 96.;
        const int inset = MulDiv(2, dpi, 96);
        const auto list = StripGrid(scale, width - 16).list({0, 0, 0, 40});
        const int stride = (list.right - list.left) / 9;
        assert(std::abs(list.left - (MulDiv(width, dpi, 96) - list.right)) <= 2);
        for (int i = 0; i < 9; ++i) {
            const auto slot = strip_cell(scale, width - 16, i, 96, false);
            const auto style = strip_cell(scale, width - 16, i, 140, true);
            assert(slot.left == list.left + i * stride && slot.right == slot.left + stride);
            assert(style.left == slot.left + inset && style.right == slot.right - inset);
        }
    }
}

static void check_console_fonts() {
    assert(g_state->text && g_state->text->width(L"面板快捷键") > 0);
    for (const auto [control, size] : {std::pair{g_state->search, 13}, {g_state->filter, 13},
             {g_state->tooltip, 13}, {g_state->manage_tab, 13}, {g_state->general_tab, 13},
             {g_state->version_label, 12}}) {
        const auto font = reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0));
        LOGFONTW lf{};
        assert(font && GetObjectW(font, sizeof(lf), &lf) == sizeof(lf));
        assert(lf.lfHeight == -ui_px(size) && lf.lfQuality == ANTIALIASED_QUALITY);
        assert(lf.lfWeight == FW_NORMAL && std::wstring_view(lf.lfFaceName) == xfx::ui_font_family());
    }
}

// Exercise the real LISTBOX owner draw, including an occupied and a blank cell.
static void check_corner_marks() {
    const auto list = g_state->results;
    RECT box{}; GetClientRect(list, &box);
    PaintBuffer frame;
    auto dc = GetDC(list);
    assert(frame.ensure(dc, box.right, box.bottom));
    ReleaseDC(list, dc);
    SendMessageW(list, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(frame.memory), PRF_CLIENT);
    for (int i = 0; i < 9; ++i) {
        RECT face{};
        assert(SendMessageW(list, LB_GETITEMRECT, i, reinterpret_cast<LPARAM>(&face)) != LB_ERR);
        InflateRect(&face, -ui_px(2), -ui_px(2));
        const auto base = g_state->home.cursor == i ? colors().selected : colors().surface;
        int digit = 0, label = 0;
        int first = INT_MAX, last = 0;
        for (int y = ui_px(3); y < face.bottom - face.top - ui_px(3); ++y) {
            for (int x = ui_px(3); x < face.right - face.left - ui_px(3); ++x) {
                const auto p = GetPixel(frame.memory, face.left + x, face.top + y);
                assert(p != CLR_INVALID);
                if (std::abs(int(GetGValue(p)) - GetGValue(base)) < 20) continue;
                if (y < ui_px(15)) {
                    assert(x < ui_px(12));
                    first = (std::min)(first, y); last = (std::max)(last, y); ++digit;
                } else ++label;
            }
        }
        assert(digit >= 6);
        assert(first <= ui_px(5) && last < ui_px(12));
        assert(last - first + 1 >= ui_px(6) && last - first + 1 <= ui_px(9));
        assert(i < 2 ? label > 8 : label == 0);
    }
}

static void check_style_console(const fs::path& out) {
    check_strip_scaling();
    const HWND window = g_state->window;
    g_test_force_modal = false; g_test_scripting_available = true; g_test_keyboard_modifiers = 0;
    g_first_idle_tick = 0;
    auto& settings = g_state->settings;
    settings.show_slot_row = true; settings.slot_row_modifier = L"Alt"; settings.result_digit_modifier = L"Ctrl";
    settings.slots = {L"ADBE Gaussian Blur 2", L"ADBE Glo2"};
    settings.slot_labels = {L"高斯模糊", L"发光"};
    settings.row_slots = {L"ADBE Glo2"};
    const auto slots = settings.slots, second = settings.row_slots;
    for (int width : {520, 512, 511, 466, 465, 440, 439, 360}) for (auto theme : {xfx::ThemeMode::Dark, xfx::ThemeMode::Light}) {
        const std::wstring suffix = std::to_wstring(width) + (theme == xfx::ThemeMode::Dark ? L"-dark.png" : L"-light.png");
        set_theme_mode(theme);
        SetWindowPos(window, nullptr, 0, 0, ui_px(width), ui_px(228), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        populate_results(); adjust_console_height(); layout_controls(window); pump();
        check_release_pair(true);
        check_strip_alignment();
        check_corner_marks();
        RECT corner{}; GetWindowRect(window, &corner);
        assert(SendMessageW(window, WM_NCHITTEST, 0, MAKELPARAM(corner.left + 1, corner.top + 1)) == HTCAPTION);
        // At home the first nine cells are one list, not nine Button windows.
        const auto list = child_rect_in_parent(window, g_state->results);
        for (const LONG x : {list.left + 2, list.right - 3}) {
            POINT cell{x, list.top + 2}; ClientToScreen(window, &cell);
            assert(SendMessageW(window, WM_NCHITTEST, 0, MAKELPARAM(cell.x, cell.y)) == HTCLIENT);
            assert(!forward_edge_drag(g_state->results, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x - list.left, 2)));
        }
        RECT previous{};
        for (HWND style : g_state->layer_style_buttons) {
            const auto bounds = child_rect_in_parent(window, style);
            assert(IsWindowVisible(style) && std::abs(bounds.bottom - bounds.top - ui_px(28)) <= 1);
            assert(bounds.left >= previous.right + ui_px(2) - 1);
            assert(bounds.top > child_rect_in_parent(window, g_state->slot_row_buttons[0]).bottom);
            assert(bounds.bottom < child_rect_in_parent(window, g_state->status).top);
            POINT p{bounds.left + 1, bounds.top + 2}; ClientToScreen(window, &p);
            assert(SendMessageW(window, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y)) == HTCLIENT);
            assert(!forward_edge_drag(style, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 2)));
            previous = bounds;
        }
        describe_results(L"", L"全部", true);
        save_test_preview(window, out / (L"styles-" + suffix));
        if (width == 520 && theme == xfx::ThemeMode::Dark) {
            home_cursor(2, true); describe_home_cell(2);
            save_test_preview(window, out / L"empty-focused.png");
            home_cursor(0, true); home_cursor(0, false);
        }
        g_test_update_info = {xfx::UpdateInfo::Available, "1.5.85"}; refresh_update_ui(); pump();
        check_release_pair(true);
        SendMessageW(window, WM_COMMAND, kPreferencesId, 0); pump();
        check_release_pair(false);
        assert(!g_state->management);
        check_combo_target_sizes();
        save_test_preview(window, out / (L"settings-" + suffix));
        SendMessageW(g_state->manage_tab, BM_CLICK, 0, 0); pump();
        assert(g_state->management); check_release_pair(false);
        if (width == 520) {
            check_console_fonts();
            update_console_fonts(window); layout_controls(window); pump();
            check_console_fonts();
        }
        wchar_t label[64]{}; GetWindowTextW(g_state->update_button, label, 64);
        assert(std::wstring(label) == L"更新至 1.5.85");
        g_test_update_info = {}; refresh_update_ui(); pump();
        check_release_pair(false);
        save_test_preview(window, out / (L"management-" + suffix));
        SendMessageW(window, WM_COMMAND, kPreferencesId, 0); pump();
        check_release_pair(true);
    }
    std::cout << "PASS home and settings: 360-520, 8 widths, dark/light, settings-only update, GitHub hit boxes\n";
    const auto click = [](int i) {
        const auto button = g_state->layer_style_buttons[i];
        SendMessageW(button, BM_CLICK, 0, 0); pump();
    };
    const auto run = [] {
        for (int i = 0; i < 10; ++i) if (run_pending_apply_on_idle()) return;
        assert(false && "missing idle execution");
    };
    const auto status = [] { wchar_t s[256]{}; GetWindowTextW(g_state->status, s, 256); return std::wstring(s); };
    g_test_apply_target = {79, {102, 105}};
    g_test_script_reply = xfx::ScriptReply{true, false, 2, ""};
    SetWindowTextW(g_state->search, L"glow"); pump();
    for (auto& group : {g_state->slot_buttons, g_state->slot_row_buttons, g_state->layer_style_buttons})
        for (HWND button : group) assert(!IsWindowVisible(button));
    click(0); assert(g_pending_applies.empty() && GetWindowTextLengthW(g_state->search) == 4);
    SetWindowTextW(g_state->search, L""); pump(); check_strip_alignment();
    for (int i = 0; i < 9; ++i) {
        g_test_last_script.clear(); click(i);
        assert(g_pending_applies.size() == 1 && g_test_last_script.empty());
        run();
        assert(g_test_last_script.find(xfx::layer_styles[i].match_name) != std::string::npos);
        assert(g_test_last_script.find("expectedComp = 79, expected = [102,105], recoverHandoff = true") != std::string::npos);
        assert(IsWindowVisible(window) && !g_state->applying_item && GetWindowTextLengthW(g_state->search) == 0);
        assert(status().find(L"2 个图层") != std::wstring::npos);
    }
    assert(slots == settings.slots && second == settings.row_slots);
    std::cout << "PASS nine real style buttons preserve the home view, palette and both rows\n";
    click(0); click(8);
    assert(g_pending_applies.size() == 2); run();
    assert(g_test_last_script.find("dropShadow/enabled") != std::string::npos);
    g_test_apply_target = {83, {181}}; run();
    assert(g_test_last_script.find("frameFX/enabled") != std::string::npos);
    assert(g_test_last_script.find("expectedComp = 83, expected = [181]") != std::string::npos);
    assert(g_pending_applies.empty());
    g_test_apply_clock = 40000;
    g_test_script_reply = decode_host_script("", "After Effects错误: 当模式对话框正在等待回应时，无法运行脚本。", false);
    click(1); run();
    assert(g_pending_applies.size() == 1 && !IsWindowVisible(window));
    *g_test_apply_clock += kRetryDelayMs;
    g_test_script_reply = xfx::ScriptReply{false, false, 0, "请先在 AE 时间线选中图层，再点样式"};
    run();
    assert(g_test_last_script.find("recoverHandoff = false") != std::string::npos);
    assert(g_pending_applies.empty() && IsWindowVisible(window) && status().find(L"时间线") != std::wstring::npos);
    g_test_apply_clock.reset();
    TOOLINFOW tool{TTTOOLINFOW_V1_SIZE};
    tool.hwnd = window; tool.uFlags = TTF_IDISHWND; tool.uId = reinterpret_cast<UINT_PTR>(g_state->status);
    assert(SendMessageW(g_state->tooltip, TTM_GETTOOLINFOW, 0, reinterpret_cast<LPARAM>(&tool)));
    NMTTDISPINFOW tip{}; tip.hdr = {g_state->tooltip, tool.uId, TTN_GETDISPINFOW};
    SendMessageW(window, WM_NOTIFY, tool.uId, reinterpret_cast<LPARAM>(&tip));
    assert(tip.lpszText && status() == tip.lpszText);
    click(2);
    for (int i = 0; i < kRequiredClearStreak; ++i) assert(!run_pending_apply_on_idle());
    assert(!IsWindowVisible(window));
    g_test_force_modal = true; assert(!run_pending_apply_on_idle()); g_test_force_modal = false; run();
    assert(g_test_last_script.find("recoverHandoff = false") != std::string::npos);
    g_test_apply_target = {}; click(3); run();
    assert(g_test_last_script.find("expectedComp = 0, expected = []") != std::string::npos);
    begin_slot_replacement(0);
    assert(g_state->replacement_slot == 0 && !IsWindowVisible(g_state->layer_style_buttons[4]));
    click(4); // hidden control is inert
    assert(g_pending_applies.empty());
    SendMessageW(window, WM_APP + 5, 4, 0); // a deferred command from just before the picker
    assert(g_pending_applies.empty() && status().find(L"Esc") != std::wstring::npos);
    cancel_slot_replacement();
    std::cout << "PASS two quick clicks, modal wait, retry, missing selection and binding guard\n";
}
