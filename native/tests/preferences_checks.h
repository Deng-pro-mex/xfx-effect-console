#pragma once

// Private-desktop controls, a temporary profile and a simulated catalog. Never launch tools.
static void check_preferences(const fs::path& out) {
    const auto window = g_state->window, search = g_state->search;
    g_test_keyboard_modifiers = 0;
    SetWindowTextW(search, L"glow");
    const auto before = g_state->settings;
    const auto filter = filter_name();
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0); pump();
    assert(GetFocus() == g_state->general_tab && !IsWindowVisible(search));
    const auto tab = [](bool reverse = false) {
        g_test_keyboard_modifiers = reverse ? MOD_SHIFT : 0;
        SendMessageW(GetFocus(), WM_KEYDOWN, VK_TAB, 0);
        g_test_keyboard_modifiers = 0;
    };
    const auto key = [](WPARAM code) { SendMessageW(GetFocus(), WM_KEYDOWN, code, 0); };
    const int writes = g_test_settings_write_count;
    tab(); assert(GetFocus() == g_state->manage_tab);
    tab(); assert(GetFocus() == g_state->preferences);
    tab();
    assert(g_state->settings_visible && GetFocus() == g_state->hotkey_combo && filter_name() == filter);
    tab();
    const HWND slots = g_state->slot_row_key;
    assert(GetFocus() == slots);
    key(VK_RETURN);
    HWND popup = combo_surface::window(slots);
    assert(IsWindowVisible(popup));
    key(VK_DOWN);
    tab();
    assert(!IsWindow(popup) && GetFocus() == g_state->result_digit_key);
    assert(g_state->settings == before && g_test_settings_write_count == writes);
    tab(true); assert(GetFocus() == slots);
    key(VK_RETURN); key(VK_ESCAPE);
    assert(g_state->settings_visible && !combo_surface::window(slots));
    key(VK_ESCAPE);
    assert(!g_state->settings_visible && GetFocus() == search);
    assert(GetWindowTextLengthW(search) == 4 && filter_name() == filter && g_pending_applies.empty());
    std::cout << "PASS preference navigation, cancelled edits and query restoration\n";
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0); pump();
    ui_update_checks::assert_settings_complete(false);
    assert(GetFocus() == g_state->general_tab);
    const HWND fields[] = {g_state->manage_tab, g_state->preferences, g_state->hotkey_combo, slots,
        g_state->result_digit_key, g_state->ime_mode_combo, g_state->light_theme, g_state->outside_combo, g_state->general_tab};
    for (HWND field : fields) { tab(); assert(GetFocus() == field && IsWindowVisible(field)); }
    key(VK_RIGHT); assert(GetFocus() == g_state->manage_tab && g_state->management);
    key(VK_LEFT); assert(GetFocus() == g_state->general_tab && !g_state->management);
    tab(); key(VK_RETURN); assert(g_state->management && !IsWindowVisible(slots));
    const HWND actions[] = {g_state->preferences, g_state->refresh, g_state->dictionary, g_state->import_settings,
        g_state->export_settings, g_state->export_log_button, g_state->update_button, g_state->github_button, g_state->general_tab};
    for (HWND button : actions) { tab(); assert(GetFocus() == button && IsWindowVisible(button)); }
    g_test_update_info = {xfx::UpdateInfo::Checking}; refresh_update_ui();
    tab(true); assert(GetFocus() == g_state->github_button);
    tab(true); assert(GetFocus() == g_state->export_log_button);
    g_test_update_info = {}; refresh_update_ui();
    SendMessageW(g_state->general_tab, BM_CLICK, 0, 0); pump();
    assert(!g_state->management && IsWindowVisible(slots));
    assert(g_state->settings == before && g_test_settings_write_count == writes);
    // Removed checkbox messages must not clear either shortcut or write the profile.
    for (int legacy : {1041, 1070}) SendMessageW(window, WM_COMMAND, MAKEWPARAM(legacy, BN_CLICKED), 0);
    assert(g_state->settings == before && g_test_settings_write_count == writes);
    assert(g_state->tooltip_texts.at(115).find(L"收起") != std::wstring::npos);
    assert(g_state->tooltip_texts.at(116).find(L"导出") != std::wstring::npos);

    // Legacy chords survive rollback but are never offered or dispatched.
    g_state->settings.slot_row_modifier = L" ALT + control ";
    g_state->settings.result_digit_modifier = L"shift";
    sync_settings_controls();
    const auto result_keys = g_state->result_digit_key;
    assert(SendMessageW(slots, CB_GETCURSEL, 0, 0) == 1);
    assert(SendMessageW(result_keys, CB_GETCURSEL, 0, 0) == 1);
    assert(SendMessageW(slots, CB_GETCOUNT, 0, 0) == 2 && SendMessageW(result_keys, CB_GETCOUNT, 0, 0) == 2);
    assert(g_state->settings.slot_row_modifier == L" ALT + control " && g_state->settings.result_digit_modifier == L"shift");
    assert(g_test_settings_write_count == writes);
    g_state->settings = before; sync_settings_controls();
    std::cout << "PASS legacy modifier spelling retained without restoring chords\n";

    SetFocus(slots); key(VK_RETURN);
    popup = combo_surface::window(slots);
    const auto* panel = combo_surface::state(popup);
    assert(panel && panel->selected == 1);
    save_test_preview(popup, out / L"choices.png");
    key(VK_UP); assert(panel->selected == 0);
    key(VK_DOWN); assert(panel->selected == 1);
    key(VK_UP); assert(panel->selected == 0 && g_state->settings == before);
    key(VK_ESCAPE);
    assert(g_test_settings_write_count == writes);
    std::cout << "PASS cancel display choice without affecting bindings\n";

    const auto outside = g_state->outside_combo;
    const auto choose = [&](WPARAM where) {
        SetFocus(outside); key(VK_RETURN); key(where); key(VK_RETURN);
    };
    assert(!before.auto_close && SendMessageW(outside, CB_GETCURSEL, 0, 0) == 1);
    choose(VK_HOME);
    assert(g_state->settings.auto_close && !g_state->settings.fixed_window);
    assert(g_test_settings_write_count == writes + 1 && xfx::SettingsStore::load(g_test_settings_path) == g_state->settings);
    const auto saved = g_state->settings;
    const auto file = g_test_settings_path;
    g_test_settings_path = file / L"not-a-directory.ini";
    choose(VK_END); // forced save failure
    g_test_settings_path = file;
    assert(g_state->settings == saved && SendMessageW(outside, CB_GETCURSEL, 0, 0) == 0);
    assert(xfx::SettingsStore::load(file) == saved && g_test_settings_write_count == writes + 1);
    choose(VK_END);
    assert(g_state->settings == before && xfx::SettingsStore::load(file) == before);
    assert(g_test_settings_write_count == writes + 2);
    // Prove an unchanged summon shortcut is not registered again, even when
    // no new registration can succeed. This never requests real system hotkeys.
    const HWND registration = g_state->hotkey_window;
    g_state->hotkey_window = nullptr;
    auto profile = before;
    profile.slot_row_modifier = L"Win+Shift";
    profile.auto_close = true;
    apply_imported_settings(profile);
    assert(g_state->settings.slot_row_modifier == profile.slot_row_modifier && SendMessageW(outside, CB_GETCURSEL, 0, 0) == 0);
    wchar_t display[128]{};
    const auto index = SendMessageW(slots, CB_GETCURSEL, 0, 0);
    assert(index >= 0 && SendMessageW(slots, CB_GETLBTEXTLEN, index, 0) < 128);
    SendMessageW(slots, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(display));
    assert(std::wstring_view(display) == L"双排");
    const auto imported = g_state->settings;
    profile.hotkey = L"Ctrl+Shift+Space";
    bool rejected = false;
    try { apply_imported_settings(profile); } catch (const std::runtime_error&) { rejected = true; }
    assert(rejected && g_state->settings == imported && xfx::SettingsStore::load(file) == imported);
    apply_imported_settings(before);
    g_state->hotkey_window = registration;
    assert(g_state->settings.hotkey == before.hotkey && SendMessageW(outside, CB_GETCURSEL, 0, 0) == 1);
    std::cout << "PASS same-hotkey import, legacy settings retention and failed hotkey rollback\n";

    g_state->status_expires = GetTickCount64() - 1;
    SendMessageW(window, WM_TIMER, 0xB003, 0);
    wchar_t label[128]{}; GetWindowTextW(g_state->status, label, 128);
    assert(std::wstring_view(label) == kSettingsHelp);
    key(VK_ESCAPE);
    assert(!g_state->settings_visible && GetFocus() == search && filter_name() == filter);
    ui_update_checks::assert_settings_complete(true);
    ui_update_checks::check_settings_toggle();
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0);
    key(VK_RIGHT); g_test_keyboard_modifiers = MOD_CONTROL; key('F'); g_test_keyboard_modifiers = 0;
    assert(!g_state->settings_visible && GetFocus() == search && GetWindowTextLengthW(search) == 4);
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0);
    SendMessageW(GetFocus(), WM_CHAR, L'x', 0);
    assert(!g_state->settings_visible && GetFocus() == search && GetWindowTextLengthW(search) == 1);
    assert(g_pending_applies.empty());
    std::cout << "PASS tab order, busy update skip, one write, rollback and restored help\n";
}
