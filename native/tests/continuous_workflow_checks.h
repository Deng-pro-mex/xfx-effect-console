#pragma once

// Exercise the actual control procedures and bridge, without sending input to AE.
static void check_continuous_workflow() {
    const auto window = g_state->window, edit = g_state->search;
    ui_update_checks::place_test_window(window);
    g_test_force_modal = false;
    g_test_scripting_available = true;
    g_test_keyboard_modifiers = 0;
    g_test_apply_target = {42, {101, 102}};
    g_test_apply_clock = 50000;
    g_test_script_reply = xfx::ScriptReply{true, false, 2, ""};
    g_first_idle_tick = GetTickCount64() - kStartupSettleMs - 10;
    auto& bridge = xfx::script_bridge();
    bridge.set_available(true);
    const auto tick = [] {
        A_long interval = 60;
        assert(bridge_idle_hook(nullptr, nullptr, &interval) == A_Err_NONE);
        return interval;
    };
    const auto shortcut = [&] {
        const auto token = bridge.submit(xfx::BridgeCommand::Shortcut, 0);
        assert(token.starts_with("XFX1\tQUEUED\t"));
        const auto id = std::stoull(token.substr(token.find_last_of('\t') + 1));
        tick();
        return id;
    };
    const auto drain = [&] {
        for (int i = 0; i < 12 && !g_pending_applies.empty(); ++i) tick();
        assert(g_pending_applies.empty() && !g_state->applying_item);
    };
    int errors = 0;
    const auto expect = [&](bool ok, const char* label) {
        if (!ok) ++errors;
        std::cout << (ok ? "PASS " : "FAIL ") << label << std::endl;
    };
    expect(host_in_interactive_loop(GUI_INMOVESIZE) && host_in_interactive_loop(GUI_INMENUMODE) &&
           host_in_interactive_loop(GUI_SYSTEMMENUMODE) && host_in_interactive_loop(GUI_POPUPMENUMODE) &&
           !host_in_interactive_loop(GUI_CARETBLINKING) && !host_in_interactive_loop(0),
           "moving, resizing and popup menus suspend work; a blinking caret does not");
    g_state->settings.slots[0] = L"ADBE Glo2";
    SetWindowTextW(edit, L"gaussian");
    const auto list = g_state->results;
    RECT row{};
    assert(SendMessageW(list, LB_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&row)) != LB_ERR);
    const LPARAM icon = MAKELPARAM(row.right - 6, row.top + 5);
    const auto press = [&] {
        SendMessageW(list, WM_LBUTTONDOWN, MK_LBUTTON, icon);
        assert(g_state->result_click_pending && !g_state->result_drag_armed && g_state->result_click_redraw_held);
    };
    const auto released = [&] {
        return !g_state->result_click_pending && !g_state->result_click_redraw_held &&
               GetCapture() != list && IsWindowVisible(list);
    };
    press();
    SendMessageW(list, WM_KEYDOWN, VK_ESCAPE, 0);
    expect(released() && GetWindowTextLengthW(edit) == 8, "Esc cancels icon press before clearing search");
    finish_result_drag(false);
    SetWindowTextW(edit, L"gaussian");
    g_test_drag_button_held = false;
    POINT outside{-1000, -1000}; g_test_drag_cursor = outside;
    const HWND active = g_state->results;
    SendMessageW(active, WM_LBUTTONDOWN, MK_LBUTTON, icon);
    assert(g_state->result_click_pending && !g_state->result_drag_armed);
    handle_drag_poll();
    expect(!g_state->result_click_pending && !g_state->result_click_redraw_held &&
           GetCapture() != active && IsWindowVisible(active), "lost icon release unfreezes list without executing");
    finish_result_drag(false);
    g_test_drag_cursor.reset(); g_test_drag_button_held.reset();
    assert(g_pending_applies.empty());
    SetFocus(edit); SendMessageW(edit, EM_SETSEL, 8, 8);
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    assert(g_pending_applies.size() == 1);
    g_test_force_modal = true;
    assert(tick() == 6 && g_apply_clear_streak == 0 && IsWindowVisible(window));
    g_test_force_modal = false;
    const auto first = tick(), second = tick(), handoff = tick();
    std::cout << "READY ticks=" << first << "+" << second << "+" << handoff << std::endl;
    expect(first == 1 && second == 1 && handoff == 1, "ready AE requests one tick per safety check");
    assert(g_state->applying_item && !IsWindowVisible(window));
    toggle_console();
    expect(!IsWindowVisible(window), "summon during host handoff never steals focus");
    drain();
    DWORD left = 0, right = 0;
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&left), reinterpret_cast<LPARAM>(&right));
    expect(left == 0 && right == 8 && GetFocus() == edit, "successful apply selects previous query for replacement");
    SetWindowTextW(edit, L"gaussian");
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    SetWindowTextW(edit, L"glow"); SendMessageW(edit, EM_SETSEL, 4, 4);
    drain();
    SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&left), reinterpret_cast<LPARAM>(&right));
    assert(left == 4 && right == 4); // user typed ahead during a pending apply
    // An explicit filter choice hands the keyboard back; a popup dismissal must not steal focus.
    const HWND filter = g_state->filter;
    SetFocus(filter);
    SendMessageW(filter, CB_SHOWDROPDOWN, TRUE, 0);
    assert(combo_surface::window(filter));
    SendMessageW(filter, WM_KEYDOWN, VK_DOWN, 0);
    SendMessageW(filter, WM_KEYDOWN, VK_RETURN, 0);
    pump();
    expect(GetFocus() == edit && filter_name() == L"效果", "committed filter returns focus to search");
    SetFocus(filter);
    SendMessageW(filter, WM_KEYDOWN, VK_TAB, 0);
    expect(GetFocus() == edit && filter_name() == L"预设", "cycling from a closed filter permits immediate typing");
    SetFocus(filter); SendMessageW(filter, CB_SHOWDROPDOWN, TRUE, 0);
    SendMessageW(filter, WM_KEYDOWN, VK_RETURN, 0);
    SetFocus(g_state->preferences); pump();
    assert(GetFocus() == g_state->preferences); // a later click wins
    SendMessageW(filter, CB_SETCURSEL, 0, 0);
    SetFocus(g_state->preferences);
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0);
    expect(g_state->settings_visible && GetFocus() == g_state->general_tab && !IsWindowVisible(edit), "settings uses a dedicated header");
    SetFocus(g_state->preferences);
    SendMessageW(window, WM_COMMAND, kPreferencesId, 0);
    expect(!g_state->settings_visible && GetFocus() == edit, "closing settings restores the caret");
    SetFocus(edit); SetWindowTextW(edit, L"gaussian");
    UpdateWindow(g_state->results);
    const auto draws = g_test_result_draw_count;
    SetWindowTextW(edit, L"GAUSSIAN");
    UpdateWindow(g_state->results);
    expect(g_test_result_draw_count == draws, "identical hits on edit do not repaint rows");
    SendMessageW(edit, WM_IME_STARTCOMPOSITION, 0, 0);
    assert(g_state->search_composing);
    const auto composing = shortcut();
    for (int i = 0; i < 5; ++i) tick();
    expect(IsWindowVisible(window) && !g_state->applying_item && g_apply_clear_streak == 0 &&
           bridge.status(composing).starts_with("XFX1	PENDING	"), "IME composition postpones handoff without dropping work");
    SendMessageW(edit, WM_IME_ENDCOMPOSITION, 0, 0); drain();
    assert(bridge.status(composing).starts_with("XFX1	OK	"));
    // No host mutation until the per-machine scripting service is ready.
    g_test_scripting_available = false;
    g_test_before_script = count_test_script_calls; g_test_script_calls = 0;
    g_test_script_reply = decode_host_script("PARTIAL\t1\tmodal dialog on second layer", "", false);
    const auto fallback = shortcut();
    for (int i = 0; i < 6; ++i) tick();
    SendMessageW(window, WM_APP + 3, 0, 0);
    expect(IsWindowVisible(window) && !g_state->applying_item && !g_test_script_calls &&
           g_pending_applies.size() == 1 && !g_pending_applies.front().effect.empty() &&
           bridge.status(fallback).starts_with("XFX1\tPENDING\t"), "script outage keeps the palette visible, no direct effect calls");
    g_test_scripting_available = true; drain();
    expect(g_test_script_calls == 1 && IsWindowVisible(window) && bridge.status(fallback).find("	partial	") != std::string::npos,
           "partial script success is never replayed");
    g_test_scripting_available = false;
    // A scripting outage without an AE dialog must not strand a hidden palette or ScriptUI.
    const auto unavailable = shortcut();
    for (int i = 0; i < 6; ++i) tick();
    assert(g_pending_applies.size() == 1 && IsWindowVisible(window));
    const auto calls_before = g_test_script_calls;
    *g_test_apply_clock += kApplyLifetimeMs;
    tick();
    expect(g_pending_applies.empty() && !g_state->applying_item && IsWindowVisible(window) &&
           bridge.status(unavailable).starts_with("XFX1\tERROR\t") && g_test_script_calls == calls_before,
           "unavailable scripting expires without executing or stranding the palette");
    g_test_scripting_available = true; drain();
    expect(g_test_script_calls == calls_before, "an expired action never runs when scripting recovers");
    expect(!is_modal_script_rejection("cannot run a script: missing file") &&
           !is_modal_script_rejection("无法运行脚本：路径无效"), "ordinary errors are not modal refusals");
    expect(!decode_host_script("ERROR\tmodal dialog in preset", "", false).pending &&
           !decode_host_script("", "path not found", true).pending &&
           !decode_host_script("OK\t2", "modal dialog", true).pending &&
           decode_host_script("", "cannot run a script while a modal dialog is waiting", true).pending,
           "only a refusal before script execution can retry");
    g_test_script_reply = decode_host_script("", "After Effects错误: 当模式对话框正在等待回应时，无法运行脚本。", false);
    const auto timed = shortcut();
    for (int i = 0; i < kRequiredClearStreak * 2; ++i) tick();
    assert(g_pending_applies.size() == 1 && g_pending_applies.front().retry_at);
    const auto before_expiry = g_test_script_calls;
    *g_test_apply_clock += kApplyLifetimeMs;
    drain();
    expect(bridge.status(timed).starts_with("XFX1\tERROR\t") && IsWindowVisible(window) &&
           g_test_script_calls == before_expiry, "timeout restores the palette without a last stale script call");
    const auto independent = shortcut();
    for (int i = 0; i < kRequiredClearStreak * 2; ++i) tick();
    assert(!g_pending_applies.empty() && g_pending_applies.front().retry_at);
    *g_test_apply_clock += kRetryDelayMs;
    g_test_script_reply = decode_host_script("OK\t2", "", false); drain();
    expect(bridge.status(independent).starts_with("XFX1\tOK\t"), "next action has its own retry budget");
    g_test_before_script = nullptr;
    const auto id = shortcut();
    expect(bridge.status(id).starts_with("XFX1\tPENDING\t"), "shortcut stays pending until host result");
    drain();
    expect(bridge.status(id).find("\t2\t") != std::string::npos && bridge.status(id).starts_with("XFX1\tOK\t"),
           "shortcut returns actual host layer count");
    const auto initial_owner = g_test_hotkey_foreground_process;
    const auto away = shortcut();
    g_test_hotkey_foreground_process = GetCurrentProcessId() + 1;
    drain();
    expect(bridge.status(away).starts_with("XFX1\tOK\t") && !IsWindowVisible(window),
           "a delayed apply never summons the palette over a different application");
    // GetForegroundWindow can be null between deactivation and activation.
    g_test_hotkey_foreground_process = GetCurrentProcessId();
    show_console();
    const auto switching = shortcut();
    g_test_hotkey_foreground_process = 0;
    drain();
    expect(bridge.status(switching).starts_with("XFX1\tOK\t") && !IsWindowVisible(window),
           "unknown foreground during task switching is not permission to activate");
    g_test_hotkey_foreground_process = initial_owner;
    show_console();
    expect(IsWindowVisible(window) && GetFocus() == edit, "explicit summon restores search after switching back");
    g_test_script_reply = xfx::ScriptReply{false, false, 0, "no layers"};
    const auto failed = shortcut(); drain();
    expect(bridge.status(failed).find("\thost_error\tno layers") != std::string::npos, "host failure reaches toolbar");
    g_test_script_reply = xfx::ScriptReply{true, true, 1, "one locked layer"};
    const auto partial = shortcut(); drain();
    expect(bridge.status(partial).find("\tpartial\t") != std::string::npos &&
           bridge.status(partial).find("one locked layer") != std::string::npos, "partial apply preserves count and failure");
    assert(tick() == 60);
    for (int i = 0; i < 8; ++i) stage_apply("probe", std::to_wstring(i), false, false);
    const auto overflow = execute_slot(0);
    expect(!overflow.succeeded && g_pending_applies.size() == 8 && g_pending_applies.front().item_key == L"0" &&
           g_pending_applies.back().item_key == L"7", "full queue rejects new request without evicting accepted actions");
    g_pending_applies.clear();
    SendMessageW(window, WM_CLOSE, 0, 0);
    assert(!g_state->window);
    // A toolbar action without an open console may build a hidden model but must never pop it up.
    g_test_script_reply = xfx::ScriptReply{true, false, 1, ""};
    const auto hidden = shortcut(); drain();
    const HWND owner = g_state->window;
    expect(IsWindow(owner) && !IsWindowVisible(owner) && bridge.status(hidden).starts_with("XFX1	OK	"),
           "toolbar works when the palette was closed and stays hidden");
    SendMessageW(owner, WM_APP + 3, 0, 0);
    assert(!g_state->window);
    g_test_keyboard_modifiers.reset();
    g_test_apply_clock.reset(); g_test_apply_target = {}; g_test_script_reply.reset();
    assert(errors == 0);
}
