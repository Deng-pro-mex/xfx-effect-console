#pragma once

#include "AE_GeneralPlug.h"
#include "host_suites.h"
#include <string>
#include <utility>

namespace xfx::host {

// This boundary owns both output handles and AE's previous error-reporting
// state. Never hold a quiet section across an idle, panel event or retry.
struct Output {
    std::string result, error;
    A_Err code = A_Err_GENERIC;
    bool invoked = false;
    bool reliable = false;
};

inline bool read_output(const AEGP_MemorySuite1& mem, AEGP_MemHandle handle, std::string& text) {
    if (!handle) return true;
    AEGP_MemSize size = 0;
    if (mem.AEGP_GetMemHandleSize(handle, &size) || size > 1024 * 1024) return false;
    if (!size) return true;
    void* data = nullptr;
    if (mem.AEGP_LockMemHandle(handle, &data)) return false;
    struct Lock {
        const AEGP_MemorySuite1& mem;
        AEGP_MemHandle handle;
        bool close() noexcept {
            if (!handle) return true;
            try { return !mem.AEGP_UnlockMemHandle(std::exchange(handle, nullptr)); }
            catch (...) { return false; }
        }
        ~Lock() noexcept { close(); }
    } lock{mem, handle};
    if (!data) return false;
    const char* bytes = static_cast<const char*>(data);
    size_t length = 0;
    while (length < size && bytes[length]) ++length;
    text.assign(bytes, length);
    return lock.close();
}

inline Output execute(const Scripting* utility, const AEGP_MemorySuite1* memory,
                      AEGP_PluginID plugin, const char* script) {
    Output out;
    if (!utility || !memory || !script || !*script || !utility->AEGP_ExecuteScript ||
        !utility->AEGP_StartQuietErrors || !utility->AEGP_EndQuietErrors ||
        !memory->AEGP_GetMemHandleSize || !memory->AEGP_LockMemHandle ||
        !memory->AEGP_UnlockMemHandle || !memory->AEGP_FreeMemHandle) return out;
    struct Outputs {
        const AEGP_MemorySuite1& mem;
        AEGP_MemHandle result = nullptr, error = nullptr;
        bool close() noexcept {
            if (error == result) error = nullptr;
            bool ok = true;
            for (auto* slot : {&result, &error}) {
                if (!*slot) continue;
                try { if (mem.AEGP_FreeMemHandle(std::exchange(*slot, nullptr))) ok = false; }
                catch (...) { ok = false; }
            }
            return ok;
        }
        ~Outputs() noexcept { close(); }
    } handles{*memory};
    AEGP_ErrReportState previous{};
    out.code = utility->AEGP_StartQuietErrors(&previous);
    if (out.code) return out; // Do not risk a modal error loop without a paired restore.
    A_Err restored = A_Err_GENERIC;
    {
        struct Restore {
            const Scripting& api;
            AEGP_ErrReportState& state;
            A_Err& status;
            ~Restore() noexcept {
                try { status = api.AEGP_EndQuietErrors(FALSE, &state); }
                catch (...) { status = A_Err_GENERIC; }
            }
        } restore{*utility, previous, restored};
        out.invoked = true;
        out.code = utility->AEGP_ExecuteScript(plugin, script, FALSE, &handles.result, &handles.error);
    }
    // If the result cannot be read, mutation is ambiguous, not retryable.
    out.reliable = restored == A_Err_NONE && (!handles.result || handles.result != handles.error) &&
                   read_output(*memory, handles.result, out.result) &&
                   read_output(*memory, handles.error, out.error);
    if (!handles.close()) out.reliable = false;
    return out;
}

} // namespace xfx::host
