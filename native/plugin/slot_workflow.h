// Included by XFXNativeConsole.cpp after the result-selection helpers.
// Shared slot transaction: no AE operations, publish only after durable save.
#pragma once

std::wstring& slot_key_at(xfx::Settings& settings, int target) {
    return target>=9 ? settings.slots[static_cast<size_t>(target-9)] : settings.row_slots[static_cast<size_t>(target)];
}
std::wstring& slot_label_at(xfx::Settings& settings, int target) {
    return target>=9 ? settings.slot_labels[static_cast<size_t>(target-9)] : settings.slot_button_labels[static_cast<size_t>(target)];
}
std::wstring slot_target_name(int target) {
    return std::wstring(target>=9?L"第一排 ":L"第二排 ")+std::to_wstring(target%9+1)+L" 格";
}
void update_slot_undo_control() {
    if(!g_state)return;
    if(g_state->slot_undo.target>=0 && GetTickCount64()>=g_state->slot_undo.expires)g_state->slot_undo={};
    const bool visible=g_state->slot_undo.target>=0 && !g_state->settings_visible;
    const bool changed=IsWindow(g_state->undo_slot_button) && ((GetWindowLongPtrW(g_state->undo_slot_button,GWL_STYLE)&WS_VISIBLE)!=0)!=visible;
    if(changed) {
        if(!visible && GetFocus()==g_state->undo_slot_button)SetFocus(g_state->search);
        ShowWindow(g_state->undo_slot_button,visible?SW_SHOWNA:SW_HIDE);
    }
    if(IsWindow(g_state->window)) {
        if(g_state->slot_undo.target>=0)SetTimer(g_state->window,kUndoSlotTimer,250,nullptr);
        else KillTimer(g_state->window,kUndoSlotTimer);
        if(changed) {
            if(g_state->redraw_transaction)g_state->layout_pending=true;
            else layout_controls(g_state->window);
        }
    }
}
bool commit_slot_edit(int target, const std::wstring& key, const std::wstring& label, const std::wstring& message) {
    if(!g_state || target<0 || target>=18)return false;
    auto updated=g_state->settings;
    auto& current_key=slot_key_at(updated,target);auto& current_label=slot_label_at(updated,target);
    if(current_key==key && current_label==label){set_status(L"此槽内容未改变",true);return true;}
    PluginState::SlotUndo undo{target,current_key,current_label,key,label,GetTickCount64()+8000};
    current_key=key;current_label=label;
    try{persist_settings(updated);}
    catch(const std::exception& error){update_trace(std::string("slot-save: ")+error.what(),true);set_status(L"快捷槽保存失败，原绑定和备注已保留");return false;}
    g_state->settings=std::move(updated);g_state->slot_undo=std::move(undo);
    if (g_state->replacement_slot < 0) populate_results(false, false);
    repaint_slot_row_cells(); update_slot_undo_control();
    set_status(message+L" · 可撤销",true);return true;
}
bool bind_slot_key(int target, const std::wstring& key) {
    if(!g_state || target<0 || target>=18 || key.empty())return false;
    const auto* item = catalog_item_by_key(key);
    if (!item || item->item_type == L"empty") { set_status(L"该项目已失效，请重新搜索或刷新效果库"); return false; }
    const auto label=slot_key_at(g_state->settings,target)==key ? slot_label_at(g_state->settings,target):L"";
    return commit_slot_edit(target,key,label,L"已绑定到"+slot_target_name(target));
}
void undo_slot_edit() {
    if(!g_state || g_state->slot_undo.target<0)return;
    const auto undo=g_state->slot_undo;
    if(GetTickCount64()>=undo.expires || slot_key_at(g_state->settings,undo.target)!=undo.after_key ||
       slot_label_at(g_state->settings,undo.target)!=undo.after_label) {
        g_state->slot_undo={};update_slot_undo_control();set_status(L"此撤销已过期或槽位已再次修改");return;
    }
    auto updated=g_state->settings;
    slot_key_at(updated,undo.target)=undo.before_key;slot_label_at(updated,undo.target)=undo.before_label;
    try{persist_settings(updated);}
    catch(const std::exception& error){update_trace(std::string("slot-undo: ")+error.what(),true);set_status(L"撤销保存失败，当前绑定保持不变");return;}
    g_state->settings=std::move(updated);g_state->slot_undo={};
    populate_results(false,false);repaint_slot_row_cells();update_slot_undo_control();set_status(L"已撤销快捷槽修改",true);
}
// Swap filter before setting text: EN_CHANGE publishes the pair exactly once.
void set_picker_view(LRESULT filter, const std::wstring& text) {
    SendMessageW(g_state->filter, CB_SETCURSEL, filter, 0);
    const auto edit = g_state->search;
    if (text.empty() && !GetWindowTextLengthW(edit)) populate_results();
    else SetWindowTextW(edit, text.c_str());
    SetFocus(edit);
    SendMessageW(edit, EM_SETSEL, text.size(), text.size());
}

void finish_slot_replacement(bool saved) {
    if (!g_state || g_state->replacement_slot < 0) return;
    const int target = g_state->replacement_slot;
    g_state->replacement_slot = -1;
    invalidate_drop_target(target);
    SendMessageW(g_state->search, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(kSearchCue));
    set_picker_view(g_state->pre_picker_filter, g_state->pre_picker_query);
    update_result_tooltip(ResultAction::None, -1, true);
    g_state->pre_picker_query.clear();
    const auto list = g_state->results;
    const auto n = SendMessageW(list, LB_GETCOUNT, 0, 0);
    if (n > 0) {
        auto row = std::clamp(g_state->pre_picker_selection, LRESULT{0}, n - 1);
        const auto& items = g_state->displayed_results;
        const auto& key = g_state->pre_picker_key;
        // A pin/favorite edit in the picker may have changed the old row number.
        if (!key.empty() && !shortcut_list_mode() && item_key(*items[row]) != key) {
            const auto found = std::find_if(items.begin(), items.end(),
                [&](const auto* item) { return item_key(*item) == key; });
            if (found != items.end()) row = found - items.begin();
        }
        const auto top = g_state->pre_picker_top + row - g_state->pre_picker_selection;
        SendMessageW(list, LB_SETCURSEL, row, 0);
        SendMessageW(list, LB_SETTOPINDEX, std::clamp(top, LRESULT{0}, n - 1), 0);
    }
    g_state->pre_picker_key.clear();
    if (!saved) set_status(L"已取消，快捷槽未改变", true);
    else set_status(L"已绑定到" + slot_target_name(target) +
                    (g_state->slot_undo.target == target ? L" · 可撤销" : L""), true);
}
void cancel_slot_replacement() { finish_slot_replacement(false); }
bool cancel_slot_interaction() {
    if(!g_state)return false;
    if (g_state->result_drag_armed || g_state->result_click_pending) {
        finish_result_drag(false);
        set_status(L"已取消，未执行操作", true);
        return true;
    }
    if(g_state->replacement_slot>=0){cancel_slot_replacement();return true;}
    return false;
}
void begin_slot_replacement(int target) {
    if(!g_state || target<0 || target>=18 || g_state->settings_visible || g_state->applying_item)return;
    if(target<9 && !g_state->settings.show_slot_row){set_status(L"请先显示第二排快捷槽");return;}
    finish_result_drag(false);
    const auto list = g_state->results;
    const auto row = SendMessageW(list, LB_GETCURSEL, 0, 0);
    const bool has_result = !g_state->results_dirty && !shortcut_list_mode() && IsWindowVisible(list) &&
        row >= 0 && static_cast<size_t>(row) < g_state->displayed_results.size();
    if (g_state->replacement_slot < 0) {
        wchar_t previous[512]{}; GetWindowTextW(g_state->search, previous, 512);
        g_state->pre_picker_query = previous;
        g_state->pre_picker_filter = SendMessageW(g_state->filter, CB_GETCURSEL, 0, 0);
        g_state->pre_picker_selection = row;
        g_state->pre_picker_key = has_result ? item_key(*g_state->displayed_results[row]) : L"";
        g_state->pre_picker_top = SendMessageW(g_state->results, LB_GETTOPINDEX, 0, 0);
    }
    invalidate_drop_target(g_state->replacement_slot);
    g_state->replacement_slot = target;
    invalidate_drop_target(target);
    const auto hint = L"为" + slot_target_name(target) + L"搜索效果或预设";
    SendMessageW(g_state->search, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(hint.c_str()));
    RECT bounds{}, client{};
    if (has_result && GetClientRect(list, &client) &&
        SendMessageW(list, LB_GETITEMRECT, row, reinterpret_cast<LPARAM>(&bounds)) != LB_ERR &&
        bounds.top >= 0 && bounds.bottom <= client.bottom) {
        // Explicit confirmation, without losing the current result or making the
        // user repeat the search. Typing replaces the query instead of appending.
        SetFocus(g_state->search);
        SendMessageW(g_state->search, EM_SETSEL, 0, -1);
        protect_result_selection();
        InvalidateRect(list, nullptr, FALSE); // hide application shortcuts while binding
        set_status(L"直接输入可换搜索词");
    } else {
        set_picker_view(0, L"");
    }
    update_result_tooltip(ResultAction::None, -1, true);
}
void edit_slot_note(int target) {
    if(!g_state || target<0 || target>=18 || slot_key_at(g_state->settings,target).empty())return;
    ModalGuard modal;
    auto label=slot_label_at(g_state->settings,target);
    if(!xfx::prompt_text_palette(g_state->window,L"快捷槽备注",slot_target_name(target)+L" · 留空使用效果名称",false,label,g_state->font,colors()))return;
    const auto first=label.find_first_not_of(L" \t\r\n"),last=label.find_last_not_of(L" \t\r\n");
    label=first==std::wstring::npos?L"":label.substr(first,last-first+1);
    commit_slot_edit(target,slot_key_at(g_state->settings,target),label,L"备注已保存");
}
