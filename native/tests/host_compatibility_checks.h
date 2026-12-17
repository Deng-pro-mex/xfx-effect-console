#pragma once

namespace host_compatibility {

// Each entry is a real, distinct SDK struct. Deliberately publish just one
// revision for each service; a cast between revisions cannot pass this test.
struct Host : apply_faults::FakeHost {
    inline static Host* current{};
    AEGP_UtilitySuite5 u5{}; AEGP_UtilitySuite4 u4{};
    AEGP_ItemSuite7 i7{}; AEGP_CompSuite9 c9{}; AEGP_CompSuite8 c8{}; AEGP_LayerSuite7 l7{};
    AEGP_EffectSuite4 e4{}; AEGP_EffectSuite3 e3{}; AEGP_EffectSuite2 e2{}; AEGP_EffectSuite1 e1{};
    PFAppSuite6 app{};
    using Key = std::pair<std::string,int>;
    std::map<Key, const void*> services;
    std::map<Key, int> outstanding;
    std::vector<Key> requests;
    bool fail_acquire = false, swap_id = false, bad_release = false, bad_index = false;
    int plugins = 2, enumeration = 0;
    bool cycle = false, broken_name = false, truncated = false;

    Host() {
        current = this;
        basic.AcquireSuite = [](const char* name, int version, const void** out) -> SPErr {
            auto& host = *current; Key key{name,version};
            host.requests.push_back(key); *out = nullptr;
            if (host.fail_acquire) return -1;
            auto service = host.services.find(key);
            if (service == host.services.end()) return kSPSuiteNotFoundError;
            *out = service->second;
            if (*out) ++host.outstanding[key];
            return 0;
        };
        basic.ReleaseSuite = [](const char* name, int version) -> SPErr {
            Key key{name,version};
            assert(current->outstanding[key] == 1);
            current->outstanding.erase(key); return 0;
        };
        const auto copy_script = [&](auto& api) {
            api.AEGP_IsScriptingAvailable = utility.AEGP_IsScriptingAvailable;
            api.AEGP_StartQuietErrors = utility.AEGP_StartQuietErrors;
            api.AEGP_EndQuietErrors = utility.AEGP_EndQuietErrors;
            api.AEGP_ExecuteScript = utility.AEGP_ExecuteScript;
        };
        copy_script(u5); copy_script(u4);
        i7.AEGP_GetActiveItem = items.AEGP_GetActiveItem; i7.AEGP_GetItemType = items.AEGP_GetItemType;
        i7.AEGP_GetItemID = items.AEGP_GetItemID;
        c8.AEGP_GetCompFromItem = c9.AEGP_GetCompFromItem = comps.AEGP_GetCompFromItem;
        c8.AEGP_GetNewCollectionFromCompSelection = c9.AEGP_GetNewCollectionFromCompSelection = comps.AEGP_GetNewCollectionFromCompSelection;
        layers.AEGP_GetLayerID = [](AEGP_LayerH layer, AEGP_LayerIDVal* out) -> A_Err {
            *out = layer == reinterpret_cast<AEGP_LayerH>(&self->result) ? (current->swap_id ? 92 : 17) : 19; return 0;
        };
        layers.AEGP_GetLayerIndex = [](AEGP_LayerH layer, A_long* out) -> A_Err {
            *out = layer == reinterpret_cast<AEGP_LayerH>(&self->result) ? 2 : 0;
            return current->bad_index ? A_Err_GENERIC : A_Err_NONE;
        };
        l7.AEGP_GetLayerID = layers.AEGP_GetLayerID; l7.AEGP_GetLayerIndex = layers.AEGP_GetLayerIndex;
        selection.AEGP_DisposeCollection = [](AEGP_Collection2H) -> A_Err {
            ++self->disposed; return current->bad_release ? A_Err_GENERIC : A_Err_NONE;
        };
        const auto setup_catalog = [](auto& api) {
            api.AEGP_GetNumInstalledEffects = [](A_long* count) -> A_Err { *count = current->plugins; return 0; };
            api.AEGP_GetNextInstalledEffect = [](AEGP_InstalledEffectKey last, AEGP_InstalledEffectKey* next) -> A_Err {
                ++current->enumeration; *next = current->cycle ? 1 : last + 1; return 0;
            };
            api.AEGP_GetEffectName = [](AEGP_InstalledEffectKey key, A_char* name) -> A_Err {
                if (key == 1 && current->broken_name) return A_Err_GENERIC;
                strcpy_s(name, AEGP_MAX_EFFECT_NAME_SIZE, "Glow"); return 0;
            };
            api.AEGP_GetEffectMatchName = [](AEGP_InstalledEffectKey key, A_char* match) -> A_Err {
                if (key == 1 && current->truncated) { std::memset(match, 'x', AEGP_MAX_EFFECT_MATCH_NAME_SIZE); return 0; }
                strcpy_s(match, AEGP_MAX_EFFECT_MATCH_NAME_SIZE, key == 1 ? "ADBE Glo2" : "ThirdParty Glow"); return 0;
            };
            api.AEGP_GetEffectCategory = [](AEGP_InstalledEffectKey, A_char* category) -> A_Err {
                strcpy_s(category, AEGP_MAX_EFFECT_CATEGORY_NAME_SIZE, "Vendor"); return 0;
            };
        };
        setup_catalog(e1); setup_catalog(e2); setup_catalog(e3); setup_catalog(e4);
        services[{kAEGPCollectionSuite,kAEGPCollectionSuiteVersion2}] = &selection;
        services[{kAEGPMemorySuite,kAEGPMemorySuiteVersion1}] = &memory;
        services[{kPFAppSuite,kPFAppSuiteVersion6}] = &app; // optional missing color method
        result = "OK\t2";
    }
    ~Host() {
        assert(outstanding.empty() && acquired == disposed && locks == unlocks && starts == ends);
        current = nullptr; self = nullptr;
    }
};

// Exercise the exported entry point against local stub registration tables.
// Never load an AEX, launch Adobe, or send any input to the real desktop.
static void check_startup() {
    Host host;
    AEGP_GlobalRefcon ref = nullptr;
    AEGP_CommandSuite1 menu{}; AEGP_RegisterSuite5 hooks{};
    host.services[{kAEGPCommandSuite, kAEGPCommandSuiteVersion1}] = &menu;
    host.services[{kAEGPRegisterSuite, kAEGPRegisterSuiteVersion5}] = &hooks;
    const auto start = [&] { return EntryPointFunc(&host.basic, 0, 0, 1, &ref); };
    assert(!g_state && start() && !ref && !g_state && host.outstanding.empty());
    static int inserted, removed, step, fail;
    menu.AEGP_GetUniqueCommand = [](AEGP_Command* out) -> A_Err { *out = 99; return 0; };
    menu.AEGP_InsertMenuCommand = [](AEGP_Command id, const A_char* name, AEGP_MenuID, A_long) -> A_Err {
        assert(id == 99 && name && *name && !std::strchr(name, '?')); ++inserted; return 0;
    };
    menu.AEGP_RemoveMenuCommand = [](AEGP_Command id) -> A_Err { assert(id == 99); ++removed; return 0; };
    menu.AEGP_EnableCommand = [](AEGP_Command) -> A_Err { return 0; };
    hooks.AEGP_RegisterCommandHook = [](AEGP_PluginID, AEGP_HookPriority, AEGP_Command, AEGP_CommandHook hook, AEGP_CommandRefcon data) -> A_Err {
        assert(hook && !data); return ++step == fail ? A_Err_GENERIC : A_Err_NONE;
    };
    hooks.AEGP_RegisterUpdateMenuHook = [](AEGP_PluginID, AEGP_UpdateMenuHook hook, AEGP_UpdateMenuRefcon data) -> A_Err {
        assert(hook && !data); return ++step == fail ? A_Err_GENERIC : A_Err_NONE;
    };
    hooks.AEGP_RegisterIdleHook = [](AEGP_PluginID, AEGP_IdleHook hook, AEGP_IdleRefcon data) -> A_Err {
        assert(hook && !data); return ++step == fail ? A_Err_GENERIC : A_Err_NONE;
    };
    hooks.AEGP_RegisterDeathHook = [](AEGP_PluginID, AEGP_DeathHook hook, AEGP_DeathRefcon data) -> A_Err {
        assert(hook && data); return ++step == fail ? A_Err_GENERIC : A_Err_NONE;
    };
    for (fail = 1; fail <= 4; ++fail) {
        step = 0; assert(start() && !ref && !g_state && !g_basic);
        assert(step == fail && removed == fail && inserted == removed && host.outstanding.empty());
        A_long budget = 10; assert(!bridge_idle_hook(nullptr, nullptr, &budget));
    }
    step = 0; assert(!start() && step == 4 && ref && g_state && !g_state->window);
    assert(!death_hook(ref, reinterpret_cast<AEGP_DeathRefcon>(g_state)));
    assert(!g_state && !g_basic && host.outstanding.empty());
    std::cout << "PASS missing startup method and four registration failures roll back; clean startup and unopened shutdown\n";
}

static void check() {
    Host ae;
    const auto basic = g_basic; g_basic = &ae.basic;
    g_test_scripting_available.reset(); g_test_read_selection_api = true;
    g_test_force_modal = false; g_test_script_reply.reset(); g_test_apply_clock = 20000;
    g_first_idle_tick = GetTickCount64() - kStartupSettleMs - 20;
    using Choice = std::pair<int,const void*>;
    const Choice utilities[] = {{kAEGPUtilitySuiteVersion6,&ae.utility},{kAEGPUtilitySuiteVersion5,&ae.u5},{kAEGPUtilitySuiteVersion4,&ae.u4}};
    const Choice items[] = {{kAEGPItemSuiteVersion8,&ae.items},{kAEGPItemSuiteVersion7,&ae.i7}};
    const Choice comps[] = {{kAEGPCompSuiteVersion10,&ae.comps},{kAEGPCompSuiteVersion9,&ae.c9},{kAEGPCompSuiteVersion8,&ae.c8}};
    const Choice layers[] = {{kAEGPLayerSuiteVersion8,&ae.layers},{kAEGPLayerSuiteVersion7,&ae.l7}};
    const Choice effects[] = {{kAEGPEffectSuiteVersion4,&ae.e4},{kAEGPEffectSuiteVersion3,&ae.e3},
                              {kAEGPEffectSuiteVersion2,&ae.e2},{kAEGPEffectSuiteVersion1,&ae.e1}};
    const auto choose = [&](const char* name, const auto& all, Choice choice) {
        for (const auto& [version, ptr] : all) ae.services.erase({name,version});
        ae.services[{name,choice.first}] = choice.second;
    };
    const auto catalog = [&](auto& list) {
        return xfx::host::visit_effects(g_basic,[&](const auto& api) { return read_effects(api, {}, list); });
    };
    for (auto u : utilities) for (auto i : items) for (auto c : comps) for (auto l : layers) for (auto e : effects) {
        choose(kAEGPUtilitySuite, utilities, u); choose(kAEGPItemSuite, items, i);
        choose(kAEGPCompSuite, comps, c); choose(kAEGPLayerSuite, layers, l); choose(kAEGPEffectSuite, effects, e);
        assert(host_scripting_state() == ScriptState::Ready);
        std::vector<long> indices;
        const auto target = capture_apply_target(&indices);
        assert(target && target->comp_id == 71 && target->layer_ids == std::vector<long>({17,19}));
        assert(indices == std::vector<long>({3,1}));
        std::vector<xfx::CatalogItem> list;
        assert(catalog(list) && list.size() == 2 && list[0].match_name != list[1].match_name);
        {
            xfx::host::SuiteLease lease(g_basic, kAEGPUtilitySuite);
            const auto api = xfx::host::scripting(lease);
            const auto output = xfx::host::execute(&api,&ae.memory,1,"probe");
            assert(output.invoked && output.reliable && !output.code && output.result == "OK\t2");
        }
        assert(ae.outstanding.empty());
    }
    assert(ae.calls == 144 && ae.acquired == 144 && ae.disposed == 144 && ae.frees == 144);
    std::cout << "PASS 144 typed SDK combinations (3 script x 2 item x 3 comp x 2 layer x 4 effect), balanced resources\n";

    // A generic acquire failure, malformed table, or failing call cannot trigger
    // another ABI, even though a fully working older table is still advertised.
    ae.fail_acquire = true; ae.requests.clear();
    assert(host_scripting_state() == ScriptState::Unsupported && ae.requests.size() == 1); ae.fail_acquire = false;
    const Host::Key latest{kAEGPUtilitySuite,kAEGPUtilitySuiteVersion6};
    ae.services[latest] = nullptr; ae.requests.clear();
    assert(host_scripting_state() == ScriptState::Unsupported && ae.requests.size() == 1);
    ae.services[latest] = &ae.utility; ae.probe_error = true; ae.requests.clear();
    assert(host_scripting_state() == ScriptState::Busy && ae.requests.size() == 1); ae.probe_error = false;
    ae.utility.AEGP_EndQuietErrors = nullptr; ae.requests.clear();
    assert(host_scripting_state() == ScriptState::Unsupported && ae.requests.size() == 1);
    const auto run = [&] { for (int n = 0; n < 12 && !g_pending_applies.empty(); ++n) run_pending_apply_on_idle(); };
    const auto done = [&] { return g_pending_applies.empty() && !g_state->applying_item && IsWindowVisible(g_state->window); };
    execute_layer_style(0); run(); assert(done() && ae.calls == 144);
    ae.services.erase(latest);
    ae.bad_release = true; execute_layer_style(0); run(); assert(done() && ae.calls == 144); ae.bad_release = false;
    ae.bad_index = true; std::vector<long> stale{999}; assert(capture_apply_target(&stale) && stale.empty()); ae.bad_index = false;
    refresh_host_theme(true); assert(!g_state->host_background);
    assert(!is_modal_script_rejection("plugin failed after write: cannot run a script while a modal dialog is waiting"));
    assert(!is_modal_script_rejection("当模式对话框正在等待回应时，无法运行脚本。插件已添加"));
    std::cout << "PASS missing callbacks, broken acquisition, probe errors, disposal and missing index fail safely\n";

    // A layer replacement can occupy an identical numeric position after hide.
    assert(stage_apply({},L"",false,true,"ADBE Glo2",false));
    for (int i=0; i<kRequiredClearStreak; ++i) run_pending_apply_on_idle();
    assert(g_pending_applies.size() == 1 && !IsWindowVisible(g_state->window));
    ae.swap_id = true; run(); assert(done() && ae.calls == 144); ae.swap_id = false;
    assert(stage_apply({},L"",false,true,"ADBE Glo2",false)); run();
    assert(done() && ae.calls == 145 && g_test_last_script.find("nativePositions = [3,1]") != std::string::npos);
    std::cout << "PASS same position different layer cancelled; next verified legacy request dispatched exactly once\n";

    std::vector<xfx::CatalogItem> list;
    ae.plugins = 100001; ae.enumeration = 0; assert(!catalog(list) && !ae.enumeration);
    ae.plugins = 5; ae.cycle = true; assert(!catalog(list) && ae.enumeration == 2 && list.size() == 1);
    ae.plugins = 2; ae.cycle = false; ae.broken_name = true; list.clear();
    assert(catalog(list) && list.size() == 1 && list[0].match_name == "ThirdParty Glow");
    ae.broken_name = false; ae.truncated = true; list.clear();
    assert(catalog(list) && list.size() == 1 && list[0].match_name == "ThirdParty Glow");
    ae.e1.AEGP_GetEffectMatchName = nullptr; list.clear(); assert(!catalog(list) && list.empty());
    AliasCatalog aliases;
    auto& exact = aliases.by_match_name["adbe glo2"]; exact.match_name = "ADBE Glo2";
    auto& wrong = aliases.by_english_name["glow"]; wrong.priority = 10; wrong.match_name = "ThirdParty Glow";
    assert(find_effect_alias(aliases,"Glow","ADBE Glo2") == &exact);
    assert(!find_effect_alias(aliases,"Glow","Other Glow"));
    wrong.match_name.clear(); assert(find_effect_alias(aliases,"Glow","ADBE Glo2") == &wrong);
    std::cout << "PASS cyclic, missing, unreadable and oversized registries; same-label IDs and user name overrides\n";

    g_basic = basic; g_test_scripting_available = true; g_test_read_selection_api = false; g_test_apply_clock.reset();
    const fs::path docs = L"D:/测试/我的文档", local = L"E:/Local", custom = L"F:/Müller/自定义";
    assert(profile_location(custom,docs,local) == custom/L"settings.ini");
    assert(profile_location(L"relative",docs,local) == docs/L"LoYoi/XFXNative/settings.ini");
    assert(profile_location({}, {}, local) == local/L"LoYoi/XFXNative/settings.ini");
    try { profile_location({}, {}, {}); assert(false); } catch (const std::runtime_error&) {}
    SendMessageW(g_state->window,WM_CLOSE,0,0); assert(!g_state->window);
    const auto good = g_state->settings;
    const auto path = g_test_settings_path;
    g_test_settings_path = path.parent_path() / L"损坏的配置.ini";
    const std::string bad = "ThemeMode=invalid\nAutoClose=1\n";
    std::ofstream(g_test_settings_path,std::ios::binary) << bad;
    show_console(); assert(g_state->profile_read_only && g_state->settings == good);
    try { persist_settings(good,true); assert(false); } catch (const std::exception&) {}
    SendMessageW(g_state->window,WM_CLOSE,0,0); assert(!g_state->window);
    { std::ifstream in(g_test_settings_path,std::ios::binary); std::string raw(std::istreambuf_iterator<char>(in),{}); assert(raw == bad); }
    g_test_settings_path = path; show_console(); assert(!g_state->profile_read_only && g_state->settings == good);
    std::cout << "PASS Unicode and missing profile roots, invalid configuration stays untouched, normal reopen recovers\n";
}

} // namespace host_compatibility
