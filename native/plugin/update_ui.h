// Included inside the plugin's private namespace, after UI helpers are defined.
#ifdef XFX_CONSOLE_TEST
xfx::UpdateInfo g_test_update_info;
#else
std::unique_ptr<xfx::UpdateClient> g_update_client;
ULONGLONG g_update_last_tick = 0, g_update_last_check = 0;
bool g_update_init_failed = false;
bool g_update_observing_worker = false;
bool g_user_update_observing = false;
bool g_auto_download_started = false;
bool g_background_download_observing = false;
bool g_auto_install_pending = false;
bool g_auto_install_suppressed = false;
bool g_install_prompt_active = false;
#endif

xfx::UpdateInfo update_info() {
#ifdef XFX_CONSOLE_TEST
    return g_test_update_info;
#else
    if (g_update_client) return g_update_client->status();
    xfx::UpdateInfo info;
    if (g_update_init_failed) {
        info.state = xfx::UpdateInfo::Failed;
        info.failure = xfx::UpdateInfo::CheckFailure;
        info.message = "无法读取本机更新目录";
    }
    return info;
#endif
}
const char* update_state_name(xfx::UpdateInfo::State state) {
    switch (state) {
    case xfx::UpdateInfo::Checking: return "checking";
    case xfx::UpdateInfo::Current: return "current";
    case xfx::UpdateInfo::Available: return "available";
    case xfx::UpdateInfo::Downloading: return "downloading";
    case xfx::UpdateInfo::Ready: return "ready";
    case xfx::UpdateInfo::Failed: return "failed";
    default: return "idle";
    }
}
void apply_update_info(const xfx::UpdateInfo& info) {
    xfx::script_bridge().set_update_status(update_state_name(info.state), info.version);
    if (!g_state || !IsWindow(g_state->update_button)) return;
    const bool retry_download = info.state == xfx::UpdateInfo::Failed && info.failure == xfx::UpdateInfo::DownloadFailure;
    const bool visible = !info.version.empty() && (info.state == xfx::UpdateInfo::Available ||
        info.state == xfx::UpdateInfo::Downloading || info.state == xfx::UpdateInfo::Ready || retry_download);
    const auto label = info.state == xfx::UpdateInfo::Downloading ? std::wstring(L"下载中…") :
        info.state == xfx::UpdateInfo::Checking ? std::wstring(L"检查中…") :
        info.state == xfx::UpdateInfo::Ready ? std::wstring(L"安装更新") :
        retry_download ? std::wstring(L"重试下载") :
        info.state == xfx::UpdateInfo::Failed ? std::wstring(L"重试检查") :
        visible ? L"更新至 " + utf8_to_wide(info.version.c_str()) : std::wstring(L"检查更新");
    wchar_t old[128]{}; GetWindowTextW(g_state->update_button, old, 128);
    const bool label_changed = label != old;
    if (label_changed) SetWindowTextW(g_state->update_button, label.c_str());
    const bool enabled = info.state != xfx::UpdateInfo::Downloading && info.state != xfx::UpdateInfo::Checking;
    if ((IsWindowEnabled(g_state->update_button) != FALSE) != enabled) EnableWindow(g_state->update_button, enabled);
    if (g_state->update_available != visible) {
        g_state->update_available = visible;
        // Layout owns visibility: settings always has an entry; home shows only actionable updates.
        layout_controls(g_state->window);
        RedrawWindow(g_state->window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
    } else if (label_changed) {
        InvalidateRect(g_state->update_button, nullptr, FALSE);
    }
}
void refresh_update_ui() { apply_update_info(update_info()); }

// Idle needs another bounded observation even if the worker has just completed.
bool update_operation_in_progress() {
#ifdef XFX_CONSOLE_TEST
    return false;
#else
    return g_update_observing_worker;
#endif
}
#ifndef XFX_CONSOLE_TEST
bool ensure_update_client() {
    if (g_update_client) return true;
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> local(raw, CoTaskMemFree);
    try {
        if (SUCCEEDED(result) && local) {
            const auto cache = fs::path(local.get()) / L"LoYoi" / L"XFXNative" / L"Updates";
            g_update_client = std::make_unique<xfx::UpdateClient>(kProductVersion, cache);
        }
    } catch (...) {}
    g_update_init_failed = !g_update_client;
    return !g_update_init_failed;
}
bool update_is_busy(const xfx::UpdateInfo& info) {
    return info.state == xfx::UpdateInfo::Checking || info.state == xfx::UpdateInfo::Downloading;
}
bool start_update_check(ULONGLONG now) {
    const bool started = g_update_client->check();
    if (started) {
        g_update_last_check = now;
        g_update_observing_worker = true;
    }
    return started;
}
xfx::BridgeCompletion update_feedback(const xfx::UpdateInfo& info) {
    switch (info.state) {
    case xfx::UpdateInfo::Checking:
        return {true, 1, "", "正在后台检查更新…"};
    case xfx::UpdateInfo::Downloading:
        return {true, 1, "", "正在后台下载新版 " + info.version + "，不影响当前 AE"};
    case xfx::UpdateInfo::Current:
        return {true, 0, "", "已安装 " + std::string(kProductVersion) + "；没有发现更高版本的正式发行版"};
    case xfx::UpdateInfo::Available:
        return {true, 0, "", "发现正式新版 " + info.version};
    case xfx::UpdateInfo::Ready:
        return {true, 0, "", "新版 " + info.version + (g_auto_install_suppressed
            ? " 已下载并校验；可点击安装更新"
            : " 已下载并校验；可点击安装更新，退出 AE 时也会尝试启动安装器（仍需确认）")};
    case xfx::UpdateInfo::Failed:
        if (info.failure == xfx::UpdateInfo::DownloadFailure)
            return {false, 0, "update_error", "更新包未能下载或通过验证：" + info.message + "。可重试下载；现有插件未改变"};
        return {false, 0, "update_error", "检查更新失败：" + info.message +
            "。可重试；也可点左上角 GitHub 图标手动下载新版"};
    default:
        return {false, 0, "update_error", "未能启动检查更新，请重试"};
    }
}
xfx::BridgeCompletion publish_update_feedback(xfx::BridgeCompletion result) {
    // Both native WM_COMMAND and bridge requests get immediate feedback if the
    // console is open. The bridge completion only acknowledges this dispatch.
    if (g_state && IsWindowVisible(g_state->window)) {
        set_status(utf8_to_wide(result.message.c_str()), result.succeeded && result.count == 0);
    }
    return result;
}
#endif
void tick_updates() {
#ifndef XFX_CONSOLE_TEST
    const auto now = GetTickCount64();
    if (g_update_last_tick && now - g_update_last_tick < 1000) return;
    g_update_last_tick = now;
    if (!g_update_client) {
        if (!ensure_update_client()) { refresh_update_ui(); return; }
        start_update_check(now);
    }
    auto info = g_update_client->status();
    // Consume the completed snapshot before a periodic check or automatic download
    // can replace it, including fast completion between two IdleHook calls.
    if (!update_is_busy(info)) {
        const bool announce = g_user_update_observing || g_background_download_observing;
        g_update_observing_worker = g_user_update_observing = g_background_download_observing = false;
        if (announce) publish_update_feedback(update_feedback(info));
    }
    if (info.state == xfx::UpdateInfo::Ready && !g_auto_install_suppressed) g_auto_install_pending = true;
    if (info.state == xfx::UpdateInfo::Failed) g_auto_install_pending = false;

    if (info.state == xfx::UpdateInfo::Available && !g_auto_download_started) {
        // Preserve the existing once-per-session automatic download; never repeat a
        // failure on each tick. The user can explicitly retry the checked candidate.
        g_auto_download_started = true;
        g_background_download_observing = g_update_client->download();
        g_update_observing_worker = g_background_download_observing;
        g_auto_install_pending = g_background_download_observing && !g_auto_install_suppressed;
        info = g_update_client->status();
        if (!g_background_download_observing && info.state == xfx::UpdateInfo::Failed)
            publish_update_feedback(update_feedback(info));
    } else if (now - g_update_last_check >= 6ULL * 60 * 60 * 1000 &&
            (info.state == xfx::UpdateInfo::Current || info.state == xfx::UpdateInfo::Idle ||
             (info.state == xfx::UpdateInfo::Failed && info.failure == xfx::UpdateInfo::CheckFailure))) {
        if (!start_update_check(now)) g_update_last_check = now; // prevent a tight automatic retry on thread creation failure
        info = g_update_client->status();
    }
    apply_update_info(info);
#else
    refresh_update_ui();
#endif
}
#ifndef XFX_CONSOLE_TEST
xfx::BridgeCompletion launch_verified_update(const xfx::UpdateInfo& info, HWND owner) {
    std::vector<wchar_t> host(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, host.data(), static_cast<DWORD>(host.size()));
    if (!length || length >= host.size()) return {false, 0, "update_error", "无法确认当前 AE 安装目录"};
    const auto parameters = L"--wait-for-ae-exit --target \"" + fs::path(host.data()).parent_path().wstring() + L"\"";
    try {
        // Bind the exact selection to a verified, deny-write/delete lease and keep
        // it through process creation, including the user's UAC decision.
        const auto lease = g_update_client->lock_ready_installer(info.installer);
        SHELLEXECUTEINFOW launch{sizeof(launch)};
        launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        launch.hwnd = owner;
        launch.lpVerb = L"runas";
        launch.lpFile = info.installer.c_str();
        launch.lpParameters = parameters.c_str();
        launch.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&launch)) {
            if (GetLastError() == ERROR_CANCELLED)
                return {false, 0, "cancelled", "已取消管理员授权；现有插件未改变"};
            return {false, 0, "update_error", "未能启动安装器；现有插件未改变"};
        }
        if (launch.hProcess) CloseHandle(launch.hProcess);
        return {true, 0, "", "安装器已启动，请自行保存退出 AE 后确认更新"};
    } catch (const std::exception& error) {
        return {false, 0, "update_error", "无法安全验证更新包，未启动安装：" + std::string(error.what())};
    }
}
#endif
// Called only from the AE death hook. This starts the verified installer with
// the existing UAC/AE-exit/installer-confirmation requirements; it cannot close AE.
bool launch_auto_install() {
#ifdef XFX_CONSOLE_TEST
    return false;
#else
    if (!g_auto_install_pending || g_auto_install_suppressed || g_install_prompt_active || !g_update_client) return false;
    const auto info = g_update_client->status();
    if (info.state != xfx::UpdateInfo::Ready || info.installer.empty()) return false;
    g_auto_install_pending = false;
    return launch_verified_update(info, nullptr).succeeded;
#endif
}
xfx::BridgeCompletion perform_update(bool check_only) {
#ifdef XFX_CONSOLE_TEST
    return {false, 0, "test_isolation", "更新操作在原生 UI 隔离测试中禁用"};
#else
    if (!ensure_update_client()) {
        const auto info = update_info();
        apply_update_info(info);
        return publish_update_feedback(update_feedback(info));
    }
    auto info = g_update_client->status();
    const auto now = GetTickCount64();
    if (update_is_busy(info)) {
        g_update_observing_worker = g_user_update_observing = true;
    } else if (!check_only && (info.state == xfx::UpdateInfo::Available ||
            (info.state == xfx::UpdateInfo::Failed && info.failure == xfx::UpdateInfo::DownloadFailure))) {
        g_auto_download_started = true;
        g_user_update_observing = g_update_observing_worker = g_update_client->download();
        info = g_update_client->status();
    } else if (!check_only && info.state == xfx::UpdateInfo::Ready) {
        if (g_install_prompt_active)
            return publish_update_feedback({true, 0, "", "更新安装器正在等待确认"});
        struct PromptGuard {
            PromptGuard() { g_install_prompt_active = true; }
            ~PromptGuard() { g_install_prompt_active = false; }
        } prompt;
        const ModalGuard modal;
        const HWND owner = g_state && IsWindowVisible(g_state->window) ? g_state->window : GetForegroundWindow();
        // Do not ask for elevation again at shutdown after a manual launch, a
        // refused installer prompt, or a refused UAC prompt in this AE session.
        g_auto_install_suppressed = true;
        g_auto_install_pending = false;
        if (MessageBoxW(owner,
            L"将启动更新安装器。\n\n请先保存所有工程，再自行退出所有 AE；回到安装器点击确定，并再次确认安装。\n程序不会关闭 AE，也不会清空个人配置。\n\n现在启动安装器？",
            L"安装更新", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return publish_update_feedback({false, 0, "cancelled", "已取消安装更新"});
        const auto result = launch_verified_update(info, owner);
        refresh_update_ui(); // Failed revalidation revokes Ready immediately in both views.
        return publish_update_feedback(result);
    } else if (info.state == xfx::UpdateInfo::Idle || info.state == xfx::UpdateInfo::Failed ||
            ((info.state == xfx::UpdateInfo::Current || info.state == xfx::UpdateInfo::Available) &&
             now - g_update_last_check >= 60000)) {
        // Failed checks are retryable immediately. A successful recent check is
        // returned as-is; check-only cannot discard a verified ready installer.
        g_user_update_observing = start_update_check(now);
        info = g_update_client->status();
    }
    apply_update_info(info);
    if (!update_is_busy(info)) g_user_update_observing = false; // Terminal result already delivered by this call.
    return publish_update_feedback(update_feedback(info));
#endif
}
