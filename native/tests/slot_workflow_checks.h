#pragma once
static void check_slot_workflow() {
    const auto saved=g_state->settings;
    g_pending_applies.clear();
    for(int target:{0,9}) {
        g_state->settings.show_slot_row=true;
        slot_key_at(g_state->settings,target)=L"ADBE Gaussian Blur 2";
        slot_label_at(g_state->settings,target)=L"我的备注";
        xfx::SettingsStore::save(g_test_settings_path,g_state->settings);
        interaction_require(bind_slot_key(target,L"ADBE Gaussian Blur 2"),"same item bind failed");
        interaction_require(slot_label_at(g_state->settings,target)==L"我的备注","same item removed note");
        interaction_require(bind_slot_key(target,L"ADBE Glo2"),"replacement bind failed");
        interaction_require(slot_label_at(g_state->settings,target).empty(),"different item retained unrelated note");
        interaction_require(IsWindowVisible(g_state->undo_slot_button),"undo affordance missing");
        undo_slot_edit();
        interaction_require(slot_key_at(g_state->settings,target)==L"ADBE Gaussian Blur 2" &&
            slot_label_at(g_state->settings,target)==L"我的备注","undo did not restore identity and note");
        begin_slot_replacement(target);
        interaction_require(g_state->replacement_slot==target && !shortcut_list_mode(),"replacement mode did not show searchable results");
        SetWindowTextW(g_state->search,L"fg");populate_results();
        SendMessageW(g_state->results,LB_SETCURSEL,0,0);execute_selected();
        interaction_require(g_state->replacement_slot<0 && slot_key_at(g_state->settings,target)==L"ADBE Glo2" &&
            g_pending_applies.empty(),"replacement queued an AE apply or failed to bind");
        begin_slot_replacement(target);
        SendMessageW(g_state->search,WM_KEYDOWN,VK_ESCAPE,0);
        interaction_require(g_state->replacement_slot<0 && IsWindowVisible(g_state->window),"Esc did not cancel replacement in place");
        // A later edit not made through this transaction must not be overwritten by old undo.
        bind_slot_key(target,L"ADBE Gaussian Blur 2");
        slot_label_at(g_state->settings,target)=L"后续修改";undo_slot_edit();
        interaction_require(slot_label_at(g_state->settings,target)==L"后续修改","stale undo overwrote a newer edit");
    }
    begin_slot_replacement(9);ShowWindow(g_state->window,SW_HIDE);
    interaction_require(g_state->replacement_slot<0,"hidden console retained replacement mode");
    ShowWindow(g_state->window,SW_SHOW);SetForegroundWindow(g_state->window);
    // Real persistence failure: the isolated fixture target is an existing directory.
    const auto path=g_test_settings_path;
    const auto prior=g_state->settings;
    g_state->slot_undo={};g_test_settings_path=path.parent_path();
    interaction_require(!commit_slot_edit(9,L"ADBE Glo2",L"failed",L"test"),"slot save unexpectedly replaced a directory");
    interaction_require(g_state->settings.slots==prior.slots && g_state->settings.slot_labels==prior.slot_labels && g_state->slot_undo.target<0,"failed save published a binding or undo");
    SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
    assert(IsWindowVisible(g_state->ime_mode_combo));
    const auto mode=g_state->settings.ime_mode;
    SendMessageW(g_state->ime_mode_combo,CB_SETCURSEL,(static_cast<int>(mode)+1)%4,0);
    SendMessageW(g_state->window,WM_COMMAND,MAKEWPARAM(kImeModeId,CBN_SELCHANGE),reinterpret_cast<LPARAM>(g_state->ime_mode_combo));
    interaction_require(g_state->settings.ime_mode==mode && SendMessageW(g_state->ime_mode_combo,CB_GETCURSEL,0,0)==static_cast<int>(mode),"failed IME save changed model or control");
    SendMessageW(g_state->slot_row_key,CB_SETCURSEL,0,0);
    SendMessageW(g_state->window,WM_COMMAND,MAKEWPARAM(kSlotRowKeyId,CBN_SELCHANGE),reinterpret_cast<LPARAM>(g_state->slot_row_key));
    interaction_require(g_state->settings.show_slot_row==prior.show_slot_row && SendMessageW(g_state->slot_row_key,CB_GETCURSEL,0,0)==prior.show_slot_row,"failed shortcut save changed model or control");
    SendMessageW(g_state->result_digit_key,CB_SETCURSEL,!prior.result_digit_shortcut,0);
    SendMessageW(g_state->window,WM_COMMAND,MAKEWPARAM(kResultDigitKeyId,CBN_SELCHANGE),reinterpret_cast<LPARAM>(g_state->result_digit_key));
    interaction_require(g_state->settings==prior && SendMessageW(g_state->result_digit_key,CB_GETCURSEL,0,0)==prior.result_digit_shortcut,"failed result toggle did not roll back");
    SendMessageW(g_state->window, WM_COMMAND, kPreferencesId, 0);
    auto imported=prior;imported.result_digit_modifier=L"Alt";imported.slot_row_modifier=L"Ctrl";
    imported.slots[0]=L"ADBE Glo2";imported.hotkey=L"Ctrl+Alt+Shift+F21";
    bool failed=false;try{apply_imported_settings(imported);}catch(const std::exception&){failed=true;}
    interaction_require(failed && g_state->settings.hotkey==prior.hotkey && g_state->settings.slots==prior.slots,"failed import changed model/hotkey");
    g_test_settings_path=path;
    const bool reserved=RegisterHotKey(g_state->window,0x78A2,MOD_CONTROL|MOD_ALT|MOD_SHIFT,VK_F22)!=FALSE;
    interaction_require(reserved,"could not reserve isolated conflict-test hotkey");
    imported.hotkey=L"Ctrl+Alt+Shift+F22";failed=false;
    try{apply_imported_settings(imported);}catch(const std::exception&){failed=true;}
    UnregisterHotKey(g_state->window,0x78A2);
    interaction_require(failed && g_state->settings.hotkey==prior.hotkey && g_state->settings.slots==prior.slots,"occupied import hotkey changed live settings");
    g_state->settings=saved;g_state->slot_undo={};update_slot_undo_control();
    xfx::SettingsStore::save(g_test_settings_path,saved);populate_results();
    std::cout<<"PASS both-row notes, replacement-only mode, Escape, persisted undo, stale-undo guard and real slot/IME/shortcut save-failure rollback\n";
}
