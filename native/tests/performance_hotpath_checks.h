#pragma once
// Standalone harness checks. Authoring these definitions does not execute UI/AE.
static void check_primary_slot_lazy_lifecycle() {
    ui_update_checks::assert_primary_slots_absent();
    const auto saved=g_state->settings;
    const auto snapshot=g_state->persisted_settings;
    const auto snapshot_path=g_state->persisted_settings_path;
    const auto writes=g_test_settings_write_count;
    const auto hovers=g_state->button_hovers.size();
    const auto tools=SendMessageW(g_state->tooltip,TTM_GETTOOLCOUNT,0,0);
    const HWND window=g_state->window,home_list=g_state->results;
    const auto home_keys=ui_update_checks::visible_keys();
    // A model-only edit before first search must not poison fresh native caches.
    g_state->settings.slots[0]=item_key(g_state->catalog.front());
    g_state->settings.slot_labels[0]=L"首次构建备注";
    const auto changed=g_state->settings;
    assert(!sync_primary_slot_controls());
    ui_update_checks::assert_primary_slots_absent();
    for(int fail=1;fail<=10;++fail) {
        g_test_primary_fail_create_at=fail<=9?fail:0;
        g_test_primary_fail_after_sync=fail==10;
        assert(!ensure_primary_slot_controls(window));
        ui_update_checks::assert_primary_slots_absent();
        assert(g_state->window==window && g_state->results==home_list && ui_update_checks::visible_keys()==home_keys);
        assert(g_state->settings==changed && g_state->persisted_settings==snapshot && g_state->persisted_settings_path==snapshot_path);
        assert(g_test_settings_write_count==writes && g_state->button_hovers.size()==hovers);
        assert(SendMessageW(g_state->tooltip,TTM_GETTOOLCOUNT,0,0)==tools);
    }
    // Searching must never attempt a drop-target allocation, even after an earlier failure.
    const auto attempts = g_test_primary_ensure_count;
    g_test_primary_fail_create_at=1;g_test_primary_fail_after_sync=false;
    SetWindowTextW(g_state->search,L"gaussian");pump();
    ui_update_checks::assert_primary_slots_absent();
    assert(!shortcut_list_mode() && !(GetWindowLongPtrW(g_state->results,GWL_STYLE)&LBS_MULTICOLUMN));
    assert(!g_state->displayed_results.empty());
    for(const auto* item:g_state->displayed_results) assert(item && item->item_type!=L"empty" && item->match_name=="ADBE Gaussian Blur 2");
    assert(g_test_primary_ensure_count == attempts);
    set_drop_tray(true);
    assert(!g_state->drop_tray_visible && g_test_primary_ensure_count == attempts + 1);
    ui_update_checks::assert_primary_slots_absent();
    g_test_primary_fail_create_at=0;
    set_drop_tray(true);pump();
    ui_update_checks::assert_primary_slots_complete(true);
    const auto buttons=g_state->slot_buttons;
    const auto ensures=g_test_primary_ensure_count;
    assert(ensure_primary_slot_controls(window) && g_test_primary_ensure_count==ensures && g_state->slot_buttons==buttons);
    // Existing native text/tips track later model changes without replacing HWNDs.
    set_drop_tray(false);
    g_state->settings.slot_labels[0]=L"后续备注";
    set_drop_tray(true);pump();
    ui_update_checks::assert_primary_slots_complete(true);
    assert(g_state->slot_buttons==buttons && g_test_primary_ensure_count==ensures);
    set_drop_tray(false);
    g_state->settings=saved;
    SetWindowTextW(g_state->search,L"");populate_results();pump();
    assert(sync_primary_slot_controls());
    ui_update_checks::assert_primary_slots_complete(false);
    assert(shortcut_list_mode() && SendMessageW(g_state->results,LB_GETCOUNT,0,0)==9);
    assert(g_state->settings==saved && g_state->persisted_settings==snapshot && g_state->persisted_settings_path==snapshot_path);
    assert(g_test_settings_write_count==writes);
}
static void check_reused_hotpath_surfaces() {
    const auto recreates=g_test_list_recreate_count;
    SendMessageW(g_state->window,WM_CLOSE,0,0);show_console();
    ui_update_checks::place_test_window(g_state->window);
    assert(g_test_list_recreate_count==recreates); // initial list already has its real homepage style
    assert((GetWindowLongPtrW(g_state->results,GWL_STYLE)&LBS_MULTICOLUMN)!=0);
    assert(SendMessageW(g_state->results,LB_GETCOUNT,0,0)==9);
    const auto saved=g_state->settings;
    // Home really omits all settings HWNDs; eager toolbar/footer and model hotkey
    // registration remain intact. This is a disclosed tradeoff, not hidden birth.
    ui_update_checks::assert_settings_absent();
    for (HWND control:{g_state->filter,g_state->capture,g_state->preferences,g_state->status,
                       g_state->version_label,g_state->undo_slot_button,g_state->tooltip}) assert(IsWindow(control));
    ui_update_checks::assert_primary_slots_absent();
    for (const auto& row:{g_state->slot_row_buttons,g_state->layer_style_buttons})
        for (HWND button:row) assert(IsWindow(button));
    assert(g_state->hotkey_spec.virtual_key!=0 && IsWindow(g_state->hotkey_window));
    const HWND window=g_state->window,list=g_state->results,hotkey_window=g_state->hotkey_window;
    const auto registered=g_state->hotkey_spec;
    const auto snapshot=g_state->persisted_settings;
    const auto snapshot_path=g_state->persisted_settings_path;
    const auto writes=g_test_settings_write_count;
    const auto tool_count=SendMessageW(g_state->tooltip,TTM_GETTOOLCOUNT,0,0);
    const auto hovers=g_state->button_hovers.size();
    const auto keys=ui_update_checks::visible_keys();
    // All settings allocation positions AND the post-tooltip exception path must
    // roll back partial HWNDs/tips and permit the same next settings click to retry.
    g_state->replacement_slot=9;
    constexpr int count=static_cast<int>(ui_update_checks::settings_only_ids.size());
    for (int fail=1;fail<=count+1;++fail) {
        g_test_settings_fail_create_at=fail<=count?fail:0;
        g_test_settings_fail_after_tooltips=fail==count+1;
        SendMessageW(window,WM_COMMAND,kPreferencesId,0);
        assert(g_state->window==window && IsWindowVisible(window) && !g_state->settings_visible);
        assert(g_state->replacement_slot==9 && g_state->results==list && ui_update_checks::visible_keys()==keys);
        ui_update_checks::assert_settings_absent();
        assert(g_state->settings==saved && g_state->persisted_settings==snapshot && g_state->persisted_settings_path==snapshot_path);
        assert(g_test_settings_write_count==writes && g_state->button_hovers.size()==hovers);
        assert(SendMessageW(g_state->tooltip,TTM_GETTOOLCOUNT,0,0)==tool_count);
        assert(g_state->hotkey_window==hotkey_window && g_state->hotkey_spec.virtual_key==registered.virtual_key &&
            g_state->hotkey_spec.modifiers==registered.modifiers);
        for (UINT_PTR id=104;id<=116;++id) assert(g_state->tooltip_texts.find(id)==g_state->tooltip_texts.end());
    }
    g_test_settings_fail_create_at=0;g_test_settings_fail_after_tooltips=false;
    g_state->replacement_slot=-1;
    assert(ensure_settings_controls(window));
    ui_update_checks::assert_settings_complete(true); // every old existence/value assertion remains, after ensure
    const auto initialized=g_test_settings_ensure_count;
    const auto controls=settings_control_targets();std::array<HWND,count> first_handles{};
    for (size_t index=0;index<controls.size();++index) first_handles[index]=*controls[index];
    assert(ensure_settings_controls(window) && g_test_settings_ensure_count==initialized);
    SendMessageW(window,WM_COMMAND,kPreferencesId,0);
    assert(g_state->settings_visible); // distinguish command failure from later messages
    ui_update_checks::complete_visible_frame();
    assert(g_state->settings_visible);ui_update_checks::assert_settings_complete(false);
    for (size_t index=0;index<controls.size();++index) assert(*controls[index]==first_handles[index]);
    SendMessageW(window,WM_COMMAND,kPreferencesId,0);pump();
    assert(!g_state->settings_visible);ui_update_checks::assert_settings_complete(true);
    assert(g_state->settings==saved && g_test_settings_write_count==writes);
    check_primary_slot_lazy_lifecycle();
    SetWindowTextW(g_state->search,L"gaussian");populate_results();pump();
    assert(!g_state->drop_tray_visible && !IsWindowVisible(g_state->slot_buttons[0]));
    g_state->settings.show_slot_row=true;
    g_state->settings.slots[0]=item_key(g_state->catalog.front());
    g_state->settings.row_slots[0]=g_state->settings.slots[0];
    invalidate_catalog_lookup();
    set_drop_tray(true);
    ui_update_checks::assert_primary_slots_complete(true);
    layout_controls(g_state->window);pump();
    RedrawWindow(g_state->window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    // Warm every buffer/cache, then repeated hover/face/list/status paints allocate nothing new.
    for(int pass=0;pass<2;++pass) {
        RedrawWindow(g_state->window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);pump();
    }
    const auto allocations=g_test_paint_buffer_allocations,scans=g_test_catalog_key_scans;
    // Includes process-wide initialization, not just our own cached bitmaps. Warm
    // the same partial-paint path we measure, then compare two full batches to
    // one fixed baseline. Keep the allocation/lookup checks active from frame 1.
    const auto paint_batch = [&] {
        for(int pass=0;pass<250;++pass) {
            RedrawWindow(g_state->slot_buttons[0],nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            RedrawWindow(g_state->slot_row_buttons[0],nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            RedrawWindow(g_state->filter,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            RedrawWindow(g_state->results,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            RECT dirty{ui_px(40),ui_px(12),ui_px(95),ui_px(35)};
            RedrawWindow(g_state->window,&dirty,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            assert(slot_display_label(0)==slot_row_display_label(0));
        }
        assert(g_test_paint_buffer_allocations==allocations);
        assert(g_test_catalog_key_scans==scans);
        GdiFlush();
        return GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    };
    const auto initial=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    const auto objects=paint_batch();
    const auto batchOne=paint_batch(), batchTwo=paint_batch();
    std::cout << "GDI partial paints (initial, warm, +250, +500): " << initial << ", " << objects << ", " << batchOne << ", " << batchTwo << "\n";
    assert(objects && batchOne && batchTwo && batchOne<=objects+2 && batchTwo<=objects+2);
    const auto& buffer=g_state->paint_buffers.at(g_state->window);
    assert(buffer && !buffer->busy && buffer->width>=55 && buffer->height>=23);
    // Same-size native WM_SIZE is not a model/DPI/view change and must not relayout.
    RECT client{};GetClientRect(g_state->window,&client);
    const auto layouts=g_test_layout_count;
    SendMessageW(g_state->window,WM_SIZE,SIZE_RESTORED,MAKELPARAM(client.right,client.bottom));
    assert(g_test_layout_count==layouts);
    // A changed binding in the same horizontal list mode must not introduce a
    // second writer/formula for native column width behind the property's cache.
    set_drop_tray(false);
    SetWindowTextW(g_state->search,L"");populate_results();pump();
    const auto column=reinterpret_cast<INT_PTR>(GetPropW(g_state->results,L"XFXColumnWidth"));
    assert(column>0);
    g_state->settings.slots[0]=item_key(g_state->catalog.back());populate_results();
    RECT first{};assert(SendMessageW(g_state->results,LB_GETITEMRECT,0,reinterpret_cast<LPARAM>(&first))!=LB_ERR);
    assert(first.right-first.left==column);
    // Hold an outer buffer across nested painting AND cache teardown; ownership remains valid.
    HDC target=GetDC(g_state->window);RECT tiny{7,9,45,38};
    {
        BufferedSurface outer(target,tiny,g_state->window);
        const auto held=g_state->paint_buffers.at(g_state->window);
        {BufferedSurface nested(target,tiny,g_state->window);assert(nested.dc()!=outer.dc());}
        // Releasing a still-busy lease really enters the idle pool. A new owner
        // request must skip it, not overwrite the outer unsubmitted frame.
        release_paint_surface(g_state->window);
        assert(std::find(g_state->idle_paint_buffers.begin(),g_state->idle_paint_buffers.end(),held)!=g_state->idle_paint_buffers.end());
        {BufferedSurface reassigned(target,tiny,g_state->window);assert(reassigned.buffer && reassigned.buffer!=held);}
        g_state->paint_buffers.erase(g_state->window);
        assert(held->memory && held->busy);
        FillRect(outer.dc(),&tiny,g_state->background_brush);
    }
    // Persist a new-owner clearing requirement across a rejected SaveDC and
    // verify both the retry and a later bitmap growth clear before AA drawing.
    release_paint_surface(g_state->window);
    g_test_paint_fail_save_dc=true;
    {BufferedSurface rejected(target,tiny,g_state->window);assert(!rejected.buffer && rejected.dc()==target);}
    g_test_paint_fail_save_dc=false;
    const auto retry=g_state->paint_buffers.at(g_state->window);
    assert(retry && retry->memory && !retry->busy && retry->needs_clear);
    RECT dirty_memory{0,0,retry->width,retry->height};
    SetDCBrushColor(retry->memory,RGB(255,0,255));FillRect(retry->memory,&dirty_memory,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    {BufferedSurface recovered(target,tiny,g_state->window);
        assert(recovered.buffer==retry && !retry->needs_clear);
        assert(GetPixel(recovered.dc(),tiny.left,tiny.top)==colors().background);}
    assert(retry->ensure(target,retry->width+1,retry->height+1) && retry->needs_clear);
    {BufferedSurface grown(target,tiny,g_state->window);
        assert(grown.buffer==retry && !retry->needs_clear);
        assert(GetPixel(grown.dc(),tiny.left,tiny.top)==colors().background);}
    ReleaseDC(g_state->window,target);
    g_state->settings=saved;populate_results();pump();
    const auto primary_handles=g_state->slot_buttons;
    SendMessageW(g_state->window,WM_CLOSE,0,0);
    assert(g_state->paint_buffers.empty());
    for (HWND control:first_handles) assert(!IsWindow(control));
    for (HWND button:primary_handles) assert(!IsWindow(button));
    ui_update_checks::assert_settings_absent();ui_update_checks::assert_primary_slots_absent();
    show_console();
    ui_update_checks::assert_settings_absent();ui_update_checks::assert_primary_slots_absent();
    // Windows are still destroyed. Only bounded, cleared memory surfaces survive.
    for(int round=0;round<2;++round) {
        RedrawWindow(g_state->window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        SendMessageW(g_state->window,WM_CLOSE,0,0);show_console();
        ui_update_checks::place_test_window(g_state->window);
        ui_update_checks::complete_visible_frame();
    }
    const auto reopened_allocations=g_test_paint_buffer_allocations;
    const auto reopened_objects=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int round=0;round<20;++round) {
        const HWND old=g_state->window;
        SendMessageW(old,WM_CLOSE,0,0);
        assert(!IsWindow(old) && !g_state->window && g_state->paint_buffers.empty());
        assert(g_state->idle_paint_buffers.size()<=kIdlePaintLimit && g_state->idle_paint_pixels<=kIdlePaintPixelLimit);
        show_console();
        ui_update_checks::place_test_window(g_state->window);
        ui_update_checks::complete_visible_frame();
        ui_update_checks::assert_primary_slots_absent();
        assert(g_test_paint_buffer_allocations==reopened_allocations);
        const auto now = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
        if (now > reopened_objects + 2) std::cerr << "GDI reopen #" << round << ": " << reopened_objects << " -> " << now << "\n";
        assert(now <= reopened_objects + 2);
    }
    std::cout<<"PASS cached faces/partial paints, no scans, nested borrow; 20 real close/reopens reuse bounded memory surfaces with stable GDI count\n";
}

static void check_apply_idle_handoff() {
    show_console();
    const auto original_reply=g_test_script_reply;
    const auto original_available=g_test_scripting_available;
    const auto original_modal=g_test_force_modal;
    g_pending_applies.clear();g_apply_clear_streak=0;
    g_first_idle_tick=GetTickCount64()-kStartupSettleMs-10;
    g_test_scripting_available=true;g_test_force_modal=false;
    g_test_script_reply=xfx::ScriptReply{true,false,1,""};
    stage_apply("handoff-probe",L"ADBE Gaussian Blur 2",true,false);
    const HWND window=g_state->window;
    const auto generation=g_apply_handoff_generation;
    for(int round=0;round<kRequiredClearStreak;++round)assert(!run_pending_apply_on_idle());
    assert(g_apply_handoff_generation==generation+1 && g_pending_applies.size()==1);
    assert(g_state->applying_item && !IsWindowVisible(window));
    // A queued unrelated message must not be drained by run_pending_apply_on_idle.
    constexpr UINT sentinel=WM_APP+0x1FF;
    assert(PostMessageW(window,sentinel,0,0));
    for (int i = 1; i < kRequiredClearStreak; ++i) assert(!run_pending_apply_on_idle());
    assert(run_pending_apply_on_idle());
    MSG message{};assert(PeekMessageW(&message,window,sentinel,sentinel,PM_REMOVE));
    assert(g_pending_applies.empty() && !g_state->applying_item && IsWindowVisible(window));
    A_long sleep=60;bridge_idle_hook(nullptr,nullptr,&sleep);
    assert(sleep==60); // No pending work: do not force permanent 100ms AE idle polling.
    g_test_script_reply=original_reply;g_test_scripting_available=original_available;g_test_force_modal=original_modal;
    std::cout<<"PASS distinct host-idle handoff, preserved job, no arbitrary message pump, no empty-work idle clamp\n";
}
