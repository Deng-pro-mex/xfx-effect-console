#pragma once

// This fixture deliberately drives both model and hidden native UI; construct the
// settings view explicitly rather than silently sending messages to a null HWND.
static void force_ime_mode(xfx::ImeMode mode) {
    assert(ensure_settings_controls(g_state->window));
    SendMessageW(g_state->ime_mode_combo, CB_SETCURSEL, static_cast<int>(mode), 0);
    g_state->settings.ime_mode = mode;
    g_state->settings.use_english_mode =
        mode == xfx::ImeMode::Restore || mode == xfx::ImeMode::EnglishAlways;
}

static void check_ime_failure_retry() {
    const bool previous_mode = g_state->settings.use_english_mode;
    // Start from a clean controller: an earlier block may have left a session open, and
    // this check is about the rejection path, not about inheriting that state.
    g_state->ime.restore();
    g_state->ime_session_active = false;
    g_state->ime = xfx::ImeController{};
    // The controller is inactive in Disabled mode, which short-circuits the switch; the
    // rejection path only exists in a mode that actually asks for English.
    force_ime_mode(xfx::ImeMode::Restore);
    assert(g_state->ime.capture_original(g_state->search));
    g_state->ime_session_active = true;
    // Temporarily unavailable real contexts must not leave the outer session
    // marked usable after the backend has rejected the switch.
    HIMC detached = ImmAssociateContext(g_state->search, nullptr);
    assert(detached);
    const bool first_rejected = !ensure_search_english_mode();
    const bool outer_session_reset = !g_state->ime_session_active;
    ImmAssociateContext(g_state->search, detached);
    // Model a completed backend rollback before focus retries the operation.
    g_state->ime.restore();
    const bool retry_succeeded = ensure_search_english_mode();
    g_state->ime.restore();
    g_state->ime_session_active = false;
    g_state->settings.use_english_mode = previous_mode;
    if (previous_mode) ensure_search_english_mode();
    assert(first_rejected);
    assert(outer_session_reset);
    assert(retry_succeeded);
    std::cout << "PASS rejected IME switch resets its outer session and succeeds on retry\n";
}

static HIMC prepare_pending_ime_restore() {
    g_state->ime.restore();
    g_state->ime_session_active = false;
    HIMC context = ImmGetContext(g_state->search);
    assert(context);
    ImmSetOpenStatus(context, TRUE);
    assert(ImmGetOpenStatus(context));
    ImmReleaseContext(g_state->search, context);
    assert(g_state->ime.capture_original(g_state->search));
    g_state->ime_session_active = true;
    force_ime_mode(xfx::ImeMode::Restore);
    assert(ensure_search_english_mode());
    const HIMC detached = ImmAssociateContext(g_state->search, nullptr);
    assert(detached == context);
    assert(!ensure_search_english_mode());
    assert(!g_state->ime_session_active);
    ImmAssociateContext(g_state->search, detached);
    return context;
}

static HIMC pending_restore_context = nullptr;
static bool pending_restore_observed = false;
static void observe_pending_ime_before_script() {
    observe_apply_script_boundary();
    pending_restore_observed = ImmGetOpenStatus(pending_restore_context) != FALSE;
}

static void check_ime_pending_restore() {
    const auto original_settings = g_state->settings;
    const auto original_reply = g_test_script_reply;
    const auto original_observer = g_test_before_script;
    const HIMC close_context = prepare_pending_ime_restore();
    save_and_restore();
    assert(ImmGetOpenStatus(close_context));
    // The settings page may still be open from an earlier section; while it is,
    // populate_results deliberately defers (settings_visible guard) and the list keeps the
    // old home rows. Close it first so this test exercises the real search path.
    if (g_state->settings_visible) {
        SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
        pump_for(240);
    }
    SetWindowTextW(g_state->search, L"gaussian");
    SendMessageW(g_state->filter, CB_SETCURSEL, 0, 0);
    populate_results();
    {
        const LRESULT r0 = SendMessageW(g_state->results, LB_GETITEMDATA, 0, 0);
        const auto* i0 = (r0 == LB_ERR || !r0) ? nullptr : reinterpret_cast<const xfx::CatalogItem*>(r0);
        assert(i0 && i0->item_type != L"empty");   // a real search row, not a home slot
    }
    // Re-arm the pending-restore state AFTER the search is ready: prepare_pending_ime_restore
    // detaches the IME context and leaves the restore owed to the next host call.
    pending_restore_context = prepare_pending_ime_restore();
    pending_restore_observed = false;
    g_test_script_reply = xfx::ScriptReply{true, false, 1, ""};
    // Plain effect applies now prefer the AEGP layer suite, which runs no ExtendScript.
    // This check is specifically about the IME restore owed before the SCRIPT call, so make
    // the job take that path (no native match name) and observe there.
    g_test_before_script = observe_pending_ime_before_script;
    assert(execute_selected());
    // The apply runs on the idle hook, which is also where the pending IME restore is
    // retried; drive it the way the host does.
    drain_idle_applies();
    // 1.5.74: a successful apply keeps the palette open (one summon can apply several
    // effects), so the window must still exist. The pending IME restore is owed either way.
    assert(pending_restore_observed && IsWindow(g_state->window));
    g_test_before_script = original_observer;
    g_test_script_reply = original_reply;
    pending_restore_context = nullptr;
    g_state->settings = original_settings;
    xfx::SettingsStore::save(g_test_settings_path, original_settings);
    show_console();
    std::cout << "PASS pending IME restoration is retried on close and before applying an effect\n";
}

// Exact target state on entry must still owe restoration if the user changes IME later.
static void check_ime_already_target_restore() {
    show_console();g_state->ime.restore();g_state->ime_session_active=false;
    const HWND window=g_state->search;HIMC context=ImmGetContext(window);assert(context);
    DWORD initial_conversion=0,initial_sentence=0;
    const bool has_conversion=ImmGetConversionStatus(context,&initial_conversion,&initial_sentence)!=FALSE;
    const bool initial_open=ImmGetOpenStatus(context)!=FALSE;
    ImmSetOpenStatus(context,FALSE);
    const DWORD target=initial_conversion & ~(IME_CMODE_NATIVE|IME_CMODE_FULLSHAPE|IME_CMODE_KATAKANA);
    if(has_conversion)ImmSetConversionStatus(context,target,initial_sentence);
    ImmReleaseContext(window,context);
    xfx::ImeController controller;
    assert(controller.capture_original(window));assert(controller.enable_english_mode());
    context=ImmGetContext(window);assert(context);
    ImmSetOpenStatus(context,TRUE);
    if(has_conversion)ImmSetConversionStatus(context,target|IME_CMODE_NATIVE,initial_sentence);
    ImmReleaseContext(window,context);
    controller.restore();
    context=ImmGetContext(window);assert(context);assert(!ImmGetOpenStatus(context));
    if(has_conversion){DWORD conversion=0,sentence=0;assert(ImmGetConversionStatus(context,&conversion,&sentence));assert(conversion==target && sentence==initial_sentence);}
    if(has_conversion)ImmSetConversionStatus(context,initial_conversion,initial_sentence);
    ImmSetOpenStatus(context,initial_open?TRUE:FALSE);ImmReleaseContext(window,context);
    std::cout<<"PASS already-target IME session still restores baseline after user changes mode\n";
}
