#pragma once

namespace apply_faults {
// Exercise the exact AEGP function tables used in production, not an early
// canned ScriptReply. No Adobe process, project or real dialog is involved.
struct FakeHost {
    AEGP_UtilitySuite6 utility{};
    AEGP_MemorySuite1 memory{};
    AEGP_ItemSuite8 items{};
    AEGP_CompSuite10 comps{};
    AEGP_LayerSuite8 layers{};
    AEGP_CollectionSuite2 selection{};
    int acquired = 0, disposed = 0;
    bool fail_selection = false, fail_layer = false;
    SPBasicSuite basic{};
    std::string result, error;
    int starts = 0, ends = 0, calls = 0, locks = 0, unlocks = 0, frees = 0;
    bool fail_start = false, fail_end = false, unreadable = false, throws = false;
    bool probe_error = false, oversize = false, alias = false, nested = false;
    bool throw_end = false, throw_free = false, fail_unlock = false;
    inline static FakeHost* self = nullptr;
    static std::string& bytes(AEGP_MemHandle h) { return *reinterpret_cast<std::string*>(h); }
    FakeHost() {
        self = this;
        basic.AcquireSuite = [](const char* name, int version, const void** out) -> SPErr {
            if (!strcmp(name, kAEGPUtilitySuite) && version == kAEGPUtilitySuiteVersion6) *out = &self->utility;
            else if (!strcmp(name, kAEGPMemorySuite) && version == kAEGPMemorySuiteVersion1) *out = &self->memory;
            else if (!strcmp(name, kAEGPItemSuite) && version == kAEGPItemSuiteVersion8) *out = &self->items;
            else if (!strcmp(name, kAEGPCompSuite) && version == kAEGPCompSuiteVersion10) *out = &self->comps;
            else if (!strcmp(name, kAEGPLayerSuite) && version == kAEGPLayerSuiteVersion8) *out = &self->layers;
            else if (!strcmp(name, kAEGPCollectionSuite) && version == kAEGPCollectionSuiteVersion2) *out = &self->selection;
            else return -1;
            return 0;
        };
        basic.ReleaseSuite = [](const char*, int) -> SPErr { return 0; };
        items.AEGP_GetActiveItem = [](AEGP_ItemH* out) -> A_Err { *out = reinterpret_cast<AEGP_ItemH>(self); return 0; };
        items.AEGP_GetItemType = [](AEGP_ItemH, AEGP_ItemType* out) -> A_Err { *out = AEGP_ItemType_COMP; return 0; };
        items.AEGP_GetItemID = [](AEGP_ItemH, A_long* out) -> A_Err { *out = 71; return 0; };
        comps.AEGP_GetCompFromItem = [](AEGP_ItemH, AEGP_CompH* out) -> A_Err { *out = reinterpret_cast<AEGP_CompH>(self); return 0; };
        comps.AEGP_GetNewCollectionFromCompSelection = [](AEGP_PluginID, AEGP_CompH, AEGP_Collection2H* out) -> A_Err {
            ++self->acquired; *out = reinterpret_cast<AEGP_Collection2H>(self);
            return self->fail_selection ? A_Err_GENERIC : A_Err_NONE;
        };
        selection.AEGP_DisposeCollection = [](AEGP_Collection2H) -> A_Err { ++self->disposed; return 0; };
        selection.AEGP_GetCollectionNumItems = [](AEGP_Collection2H, A_u_long* out) -> A_Err { *out = 2; return 0; };
        selection.AEGP_GetCollectionItemByIndex = [](AEGP_Collection2H, A_u_long index, AEGP_CollectionItemV2* out) -> A_Err {
            out->type = AEGP_CollectionItemType_LAYER;
            out->u.layer.layerH = reinterpret_cast<AEGP_LayerH>(&self->result);
            if (index == 1) out->u.layer.layerH = reinterpret_cast<AEGP_LayerH>(&self->error);
            return 0;
        };
        layers.AEGP_GetLayerID = [](AEGP_LayerH layer, AEGP_LayerIDVal* out) -> A_Err {
            *out = layer == reinterpret_cast<AEGP_LayerH>(&self->result) ? 17 : 19;
            return self->fail_layer && *out == 19 ? A_Err_GENERIC : A_Err_NONE;
        };
        utility.AEGP_IsScriptingAvailable = [](A_Boolean* available) -> A_Err {
            *available = TRUE; return self->probe_error ? A_Err_GENERIC : A_Err_NONE;
        };
        utility.AEGP_StartQuietErrors = [](AEGP_ErrReportState* state) -> A_Err {
            ++self->starts; state->reservedAL[0] = 93;
            return self->fail_start ? A_Err_GENERIC : A_Err_NONE;
        };
        utility.AEGP_EndQuietErrors = [](A_Boolean report, AEGP_ErrReportState* state) -> A_Err {
            assert(!report && state->reservedAL[0] == 93); ++self->ends;
            if (self->throw_end) throw 11;
            return self->fail_end ? A_Err_GENERIC : A_Err_NONE;
        };
        utility.AEGP_ExecuteScript = [](AEGP_PluginID, const A_char* script, A_Boolean platform,
                                      AEGP_MemHandle* result, AEGP_MemHandle* error) -> A_Err {
            assert(!platform && script && *script); ++self->calls;
            assert(self->acquired == self->disposed);
            if (self->nested) {
                const auto before = self->calls; A_long delay = 60;
                assert(!run_pending_apply_on_idle());
                assert(bridge_idle_hook(nullptr, nullptr, &delay) == A_Err_NONE && self->calls == before);
            }
            if (!self->result.empty()) *result = reinterpret_cast<AEGP_MemHandle>(&self->result);
            if (!self->error.empty()) *error = reinterpret_cast<AEGP_MemHandle>(&self->error);
            if (self->alias) *error = *result;
            if (self->throws) throw 42;
            return A_Err_NONE;
        };
        memory.AEGP_GetMemHandleSize = [](AEGP_MemHandle h, AEGP_MemSize* size) -> A_Err {
            *size = self->oversize ? 1024 * 1024 + 1 : static_cast<AEGP_MemSize>(bytes(h).size());
            return A_Err_NONE;
        };
        memory.AEGP_LockMemHandle = [](AEGP_MemHandle h, void** data) -> A_Err {
            if (self->unreadable) return A_Err_GENERIC;
            ++self->locks; *data = bytes(h).data(); return A_Err_NONE;
        };
        memory.AEGP_UnlockMemHandle = [](AEGP_MemHandle) -> A_Err {
            ++self->unlocks; return self->fail_unlock ? A_Err_GENERIC : A_Err_NONE;
        };
        memory.AEGP_FreeMemHandle = [](AEGP_MemHandle) -> A_Err {
            ++self->frees; if (self->throw_free) throw 13; return A_Err_NONE;
        };
    }
};

static void check() {
    FakeHost ae;
    const auto call = [&] {
        const auto api = xfx::host::Scripting::from(ae.utility);
        return xfx::host::execute(&api, &ae.memory, 1, "probe");
    };
    ae.result = "OK\t1";
    assert(!xfx::host::execute(nullptr, &ae.memory, 1, "probe").invoked);
    const auto saved_free = ae.memory.AEGP_FreeMemHandle;
    ae.memory.AEGP_FreeMemHandle = nullptr; assert(!call().invoked); ae.memory.AEGP_FreeMemHandle = saved_free;
    ae.fail_start = true; assert(!call().invoked && !ae.calls && !ae.ends); ae.fail_start = false;
    ae.alias = true; assert(!call().reliable && ae.frees == 1); ae.alias = false;
    ae.unreadable = true; assert(!call().reliable && ae.frees == 2); ae.unreadable = false;
    ae.oversize = true; assert(!call().reliable && ae.frees == 3); ae.oversize = false;
    ae.fail_end = true; assert(!call().reliable && ae.frees == 4); ae.fail_end = false;
    ae.throws = true;
    try { call(); assert(false); } catch (int e) { assert(e == 42); }
    ae.throws = false;
    assert(ae.frees == 5 && ae.ends == ae.calls && ae.starts == ae.calls + 1);
    ae.fail_unlock = true; assert(!call().reliable && ae.frees == 6); ae.fail_unlock = false;
    ae.throw_end = true; assert(!call().reliable && ae.frees == 7);
    ae.error = "secondary"; ae.throw_free = true; ae.throws = true;
    try { call(); assert(false); } catch (int e) { assert(e == 42); }
    assert(ae.frees == 9 && ae.ends == ae.calls);
    ae.throws = ae.throw_end = false; assert(!call().reliable && ae.frees == 11);
    ae.throw_free = false; ae.error.clear();
    std::cout << "PASS cleanup errors cannot hide a failed call or escape through a destructor\n";
    std::cout << "PASS script boundary rejects missing callbacks, quiet failure, bad sizes, read and restore errors, balances unwind\n";

    const auto basic = g_basic; g_basic = &ae.basic;
    g_test_apply_clock = 10000; g_first_idle_tick = GetTickCount64() - kStartupSettleMs - 10; g_test_force_modal = false;
    g_test_script_reply.reset(); g_test_scripting_available.reset();
    g_test_apply_target = {71, {17, 19}};
    const auto tick = [] { A_long delay = 60; assert(bridge_idle_hook(nullptr, nullptr, &delay) == A_Err_NONE); };
    const auto run = [&] { for (int i = 0; i < 10 && !g_pending_applies.empty(); ++i) tick(); };
    const auto free = [] { return g_pending_applies.empty() && !g_state->applying_item &&
                                 !g_state->modal_depth && IsWindowVisible(g_state->window); };
    auto calls = ae.calls;
    g_test_read_selection_api = true;
    ae.fail_selection = true; execute_layer_style(0); run();
    assert(free() && ae.calls == calls && ae.acquired == 1 && ae.disposed == 1);
    ae.fail_selection = false; ae.fail_layer = true;
    assert(stage_apply({}, L"test", false, true, "ADBE Gaussian Blur 2", false)); run();
    assert(free() && ae.calls == calls && ae.acquired == 2 && ae.disposed == 2);
    ae.fail_layer = false; ae.result = "OK\t2";
    assert(stage_apply({}, L"test", false, true, "ADBE Gaussian Blur 2", false)); run();
    assert(free() && ae.calls == ++calls && ae.acquired == 4 && ae.disposed == 4);
    assert(g_test_last_script.find("expectedComp = 71, expected = [17,19]") != std::string::npos);
    g_test_read_selection_api = false;
    std::cout << "PASS selection acquisition, mid-read failure and release before validated effect dispatch\n";
    for (const auto* broken : {"OK\t0", "OK\t2x", "OK\t2\tgarbage", "PARTIAL\t2"}) {
        auto rejected = decode_host_script(broken, "", false);
        assert(!rejected.succeeded && !rejected.partial && !rejected.pending && !rejected.count);
    }
    assert(!decode_host_script("", "ERROR\t当模式对话框等待时，无法执行脚本。", false).pending);
    ae.result.clear();
    ae.error = "After Effects错误: 当模式对话框正在等待回应时，无法运行脚本。";
    ae.probe_error = true; execute_layer_style(0); run();
    assert(ae.calls == calls && !g_pending_applies.empty() && IsWindowVisible(g_state->window));
    ae.probe_error = false; ae.nested = true; run();
    assert(ae.calls == ++calls && g_pending_applies.size() == 1 && !IsWindowVisible(g_state->window));
    *g_test_apply_clock += kRetryDelayMs - 1; run(); assert(calls == ae.calls);
    ++*g_test_apply_clock; ae.result = "OK\t2"; ae.error.clear();
    g_test_apply_target = {71, {19, 17}}; run();
    assert(ae.calls == ++calls && free() && g_test_last_script.find("recoverHandoff = false") != std::string::npos);
    std::cout << "PASS err=0 + Chinese refusal in error handle, delayed retry once, same layers reordered, nested idle blocked\n";

    ae.result.clear();
    ae.error = "After Effects错误: 当模式对话框正在等待回应时，无法运行脚本。";
    execute_layer_style(1); run(); *g_test_apply_clock += kRetryDelayMs; run(); calls += 2;
    assert(calls == ae.calls && free());
    for (auto changed : {xfx::ApplyTarget{71,{17}}, xfx::ApplyTarget{72,{17,19}}, xfx::ApplyTarget{}}) {
        g_test_apply_target = {71, {17, 19}};
        execute_layer_style(1); run(); assert(ae.calls == ++calls && !free());
        g_test_apply_target = changed; *g_test_apply_clock += kRetryDelayMs; run();
        assert(ae.calls == calls && free());
    }
    execute_layer_style(2); run(); assert(ae.calls == ++calls && free()); // no target proof
    g_test_apply_target = {71, {17, 19}};
    for (const auto* protocol : {"OK\t2", "ERROR\tTest", "PARTIAL\t1\tTest", "incomplete"}) {
        ae.result = protocol; execute_layer_style(1); run(); assert(ae.calls == ++calls && free());
    }
    ae.result.clear(); execute_layer_style(2); run(); assert(ae.calls == ++calls && !free());
    g_test_force_modal = true; *g_test_apply_clock += kApplyLifetimeMs; run();
    assert(free() && ae.calls == calls); g_test_force_modal = false; run(); assert(ae.calls == calls);
    std::cout << "PASS repeat refusal, changed or unknown target, expiry and ambiguous or partial results never replay\n";

    show_console(); execute_layer_style(1); SendMessageW(g_state->window, WM_CLOSE, 0, 0);
    assert(!g_state->window); show_console(); run(); assert(free() && ae.calls == calls);
    ae.error.clear(); ae.result = "OK\t2";
    for (int i = 0; i < 30; ++i) {
        execute_layer_style(i % 9); run(); assert(free() && ae.calls == ++calls);
    }
    assert(ae.starts == ae.ends + 1 && ae.ends == calls && ae.locks == ae.unlocks);
    assert(g_test_message_box_count == 0);
    std::cout << "PASS close cancels prior palette, 30 fresh operations recover, no message boxes or leaked locks\n";
    g_basic = basic; FakeHost::self = nullptr; g_test_apply_clock.reset(); g_test_scripting_available = true;
}
} // namespace apply_faults
