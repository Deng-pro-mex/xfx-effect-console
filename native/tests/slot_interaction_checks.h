#pragma once

static void interaction_require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
static void check_main_slot_digits() {
    const auto saved = g_state->settings;
    BYTE original[256]{}, none[256]{}; GetKeyboardState(original); SetKeyboardState(none);
    g_state->settings.slots[0] = L"ADBE Gaussian Blur 2";
    g_state->settings.row_slots[0] = L"ADBE Glo2";
    g_state->settings.show_slot_row = true; g_state->settings.slot_row_modifier = L"Ctrl";
    g_state->settings.result_digit_shortcut = true; g_state->settings.result_digit_modifier.clear();
    SetWindowTextW(g_state->search,L""); SendMessageW(g_state->filter,CB_SETCURSEL,0,0); populate_results();
    g_pending_applies.clear();
    SendMessageW(g_state->search,WM_KEYDOWN,'1',0x00020001);
    interaction_require(g_pending_applies.size()==1 && g_pending_applies.front().item_key==L"ADBE Gaussian Blur 2",
        "main-row 1 must stage first-row slot, not type or apply the second strip");
    SendMessageW(g_state->search,WM_CHAR,'1',0x00020001);
    interaction_require(GetWindowTextLengthW(g_state->search)==0,"consumed shortcut leaked into search text");
    SendMessageW(g_state->search,WM_KEYDOWN,'1',0x40020001);
    interaction_require(g_pending_applies.size()==1,"held digit repeated the apply");
    g_pending_applies.clear();
    SendMessageW(g_state->search,WM_KEYUP,'1',0xC0020001);
    g_state->settings.result_digit_shortcut = false;
    SetWindowTextW(g_state->search,L"g");populate_results();
    SendMessageW(g_state->search,EM_SETSEL,1,1);
    SendMessageW(g_state->search,WM_KEYDOWN,'1',0x00020001);
    SendMessageW(g_state->search,WM_CHAR,'1',0x00020001);
    wchar_t input[32]{};GetWindowTextW(g_state->search,input,32);
    if(std::wstring(input)!=L"g1" || !g_pending_applies.empty())
        std::wcerr<<L"typed-search actual=["<<input<<L"] pending="<<g_pending_applies.size()<<L" scan="<<g_state->consumed_digit_scan<<L"\n";
    interaction_require(std::wstring(input)==L"g1" && g_pending_applies.empty(),"ordinary nonempty search digit was swallowed/applied");
    g_state->settings.result_digit_shortcut = true;
    SetWindowTextW(g_state->search,L"g");populate_results();
    BYTE ctrl[256]{};ctrl[VK_CONTROL]=0x80;SetKeyboardState(ctrl);
    SendMessageW(g_state->search,WM_KEYDOWN,'1',0x00020001);
    interaction_require(g_pending_applies.empty() && g_state->replacement_slot < 0,"legacy Ctrl+1 reached second row");
    g_pending_applies.clear();SetKeyboardState(none);
    g_state->search_composing=true;
    interaction_require(!dispatch_digit_shortcut('1',0),"IME must not dispatch a digit");
    g_state->search_composing=false;
    SetWindowTextW(g_state->search,L"");populate_results();
    for(int digit=1;digit<=9;++digit) {
        g_state->settings.slots[static_cast<size_t>(digit-1)]=L"ADBE Gaussian Blur 2";
        const auto target=digit%3==0?g_state->window:digit%3==1?g_state->preferences:g_state->results;
        SendMessageW(target,WM_KEYDOWN,static_cast<WPARAM>('0'+digit),0);
        interaction_require(g_pending_applies.size()==1&&g_pending_applies.front().item_key==L"ADBE Gaussian Blur 2",
            "main/button/list focus did not route one of 1-9 to its slot");g_pending_applies.clear();
    }
    SetWindowTextW(g_state->search,L"glow");populate_results();
    SendMessageW(g_state->preferences,WM_KEYDOWN,'1',0);
    interaction_require(g_pending_applies.size()==1&&g_pending_applies.front().item_key==L"ADBE Glo2",
        "button focus routed search digit to underlying home slot");g_pending_applies.clear();
    ++g_state->modal_depth;
    interaction_require(!dispatch_digit_shortcut('1',0),"modal must not dispatch a digit");
    --g_state->modal_depth;
    interaction_require(!dispatch_digit_shortcut(VK_NUMPAD1,0),"keypad must not dispatch a digit");
    SetKeyboardState(original);g_state->settings=saved;g_pending_applies.clear();
    std::cout<<"PASS main-row slot digits, text input, legacy chord rejection, repeat, IME/modal/keypad\n";
}
static void check_first_row_drop() {
    const auto saved=g_state->settings;
    g_state->settings.show_slot_row=true;
    SetWindowTextW(g_state->search,L"g");SendMessageW(g_state->filter,CB_SETCURSEL,0,0);populate_results();pump();
    RECT row{};SendMessageW(g_state->results,LB_GETITEMRECT,0,reinterpret_cast<LPARAM>(&row));
    const auto data=SendMessageW(g_state->results,LB_GETITEMDATA,0,0);
    const auto key=item_key(*reinterpret_cast<const xfx::CatalogItem*>(data));
    RECT cell{}, before_search{}; GetClientRect(g_state->window, &before_search);
    assert(!g_state->primary_slots_initialized && !IsWindowVisible(g_state->slot_row_buttons[2]));
    SendMessageW(g_state->results,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    interaction_require(g_state->result_drag_armed,"result press did not arm drag");
    assert(!g_state->drop_tray_visible && !g_state->primary_slots_initialized);
    // A path with no target transitions must still show and move the card.
    POINT middle{row.left+70,(row.top+row.bottom)/2};ClientToScreen(g_state->results,&middle);
    g_test_drag_cursor=middle;g_test_drag_button_held=true;update_result_drag_target();
    assert(g_state->drop_tray_visible && IsWindowVisible(g_state->slot_buttons[2]) && IsWindowVisible(g_state->slot_row_buttons[2]));
    assert(!IsWindowVisible(g_state->layer_style_buttons[0]) && GetWindowRect(g_state->slot_buttons[2], &cell));
    interaction_require(IsWindowVisible(g_state->drag_ghost)!=FALSE,"drag ghost missing before entering any target");
    RECT ghost_before{};GetWindowRect(g_state->drag_ghost,&ghost_before);
    middle.x+=18;g_test_drag_cursor=middle;update_result_drag_target();
    RECT ghost_after{};GetWindowRect(g_state->drag_ghost,&ghost_after);
    interaction_require(ghost_after.left-ghost_before.left==18,"drag ghost froze while target was unchanged");
    g_test_drag_cursor=POINT{(cell.left+cell.right)/2,(cell.top+cell.bottom)/2};g_test_drag_button_held=true;
    update_result_drag_target();
    SendMessageW(g_state->results,WM_CAPTURECHANGED,0,reinterpret_cast<LPARAM>(g_state->window));
    interaction_require(g_state->settings.slots[2]!=key,"capture loss committed while button was held");
    g_test_drag_button_held=false;handle_drag_poll();
    interaction_require(g_state->settings.slots[2]==key,"drag to first row did not persist the original item");
    interaction_require(g_pending_applies.empty() && !g_state->drag_ghost && g_state->result_drag_key.empty(),
        "binding applied an effect or left gesture state");
    RECT after_drop{}; GetClientRect(g_state->window, &after_drop);
    assert(EqualRect(&before_search, &after_drop) && !g_state->drop_tray_visible && slot_row_cell_at(*g_test_drag_cursor) == -1);
    // Rebuilding rows during a gesture cannot switch its captured source identity.
    g_state->settings.slots[4].clear();
    SendMessageW(g_state->results,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    SetWindowTextW(g_state->search,L"fg");populate_results();
    g_test_drag_cursor=middle;g_test_drag_button_held=true;update_result_drag_target();
    GetWindowRect(g_state->slot_buttons[4],&cell);
    g_test_drag_cursor=POINT{(cell.left+cell.right)/2,(cell.top+cell.bottom)/2};g_test_drag_button_held=false;
    handle_drag_poll();
    interaction_require(g_state->settings.slots[4]==key,"result rebuild rebound the drag to a different item");
    // Cancellation while over a target is never a successful drop.
    SetWindowTextW(g_state->search,L"g");populate_results();
    SendMessageW(g_state->results,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    const auto before=g_state->settings.row_slots;
    g_test_drag_cursor=middle;g_test_drag_button_held=true;update_result_drag_target();
    GetWindowRect(g_state->slot_row_buttons[4],&cell);g_test_drag_cursor=POINT{(cell.left+cell.right)/2,(cell.top+cell.bottom)/2};g_test_drag_button_held=true;
    update_result_drag_target();SendMessageW(g_state->results,WM_CANCELMODE,0,0);
    interaction_require(!g_state->result_drag_armed && g_state->settings.row_slots==before &&
        !g_state->drag_ghost && g_state->result_drag_key.empty(),"cancel mode committed a drag or left ghost/key state");
    assert(!g_state->drop_tray_visible && !IsWindowVisible(g_state->slot_row_buttons[4]));
    SendMessageW(g_state->results,WM_LBUTTONUP,0,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    interaction_require(g_pending_applies.empty(),"cancelled gesture release applied an effect");
    // A lifted card returned to its origin is a cancelled drag, never a click apply.
    SendMessageW(g_state->results,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    middle.x+=20;g_test_drag_cursor=middle;g_test_drag_button_held=true;update_result_drag_target();
    SendMessageW(g_state->results,WM_LBUTTONUP,0,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    interaction_require(g_pending_applies.empty(),"drag returned to origin applied an effect");
    // A release without any prior held move must not bind to a previous, now hidden target.
    const auto unmodified = g_state->settings;
    SendMessageW(g_state->results,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    g_test_drag_cursor=POINT{(cell.left+cell.right)/2,(cell.top+cell.bottom)/2};g_test_drag_button_held=false;
    SendMessageW(g_state->results,WM_LBUTTONUP,0,MAKELPARAM(row.left+12,(row.top+row.bottom)/2));
    assert(!g_state->drop_tray_visible && g_pending_applies.empty() && g_state->settings==unmodified);
    g_test_drag_cursor.reset();g_test_drag_button_held.reset();g_state->settings=saved;
    xfx::SettingsStore::save(g_test_settings_path,saved);populate_results();
    std::cout<<"PASS both-row binding, release-only commit, capture-loss continuity and cancellation\n";
}
