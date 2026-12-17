#pragma once

#include "AE_GeneralPlug.h"
#include "SPBasic.h"
#include "SPErrorCodes.h"

namespace xfx::host {

// Each lease belongs to one callback. Only an explicitly missing revision
// permits trying an older one. A broken table or a runtime failure is NOT
// an invitation to repeat an operation through a different ABI.
class SuiteLease {
    SPBasicSuite* basic_;
    const char* name_;
    int version_ = 0;
    bool stopped_ = false;
public:
    SuiteLease(SPBasicSuite* basic, const char* name) : basic_(basic), name_(name) {}
    SuiteLease(const SuiteLease&) = delete;
    SuiteLease& operator=(const SuiteLease&) = delete;
    ~SuiteLease() noexcept {
        if (version_) {
            try { basic_->ReleaseSuite(name_, version_); } catch (...) {}
        }
    }
    template<class Table> const Table* get(int version) {
        if (stopped_ || !basic_ || !basic_->AcquireSuite || !basic_->ReleaseSuite) return nullptr;
        const void* raw = nullptr;
        const auto status = basic_->AcquireSuite(name_, version, &raw);
        if (status == kSPSuiteNotFoundError) return nullptr;
        stopped_ = true;
        if (status || !raw) return nullptr;
        version_ = version;
        return static_cast<const Table*>(raw);
    }
};

// Project only the functions we use, by *name* from their actual table.
// The offsets in UtilitySuite5 are not those of UtilitySuite6.
struct Scripting {
    decltype(AEGP_UtilitySuite6::AEGP_IsScriptingAvailable) AEGP_IsScriptingAvailable{};
    decltype(AEGP_UtilitySuite6::AEGP_StartQuietErrors) AEGP_StartQuietErrors{};
    decltype(AEGP_UtilitySuite6::AEGP_EndQuietErrors) AEGP_EndQuietErrors{};
    decltype(AEGP_UtilitySuite6::AEGP_ExecuteScript) AEGP_ExecuteScript{};
    template<class T> static Scripting from(const T& api) {
        return {api.AEGP_IsScriptingAvailable, api.AEGP_StartQuietErrors,
                api.AEGP_EndQuietErrors, api.AEGP_ExecuteScript};
    }
    explicit operator bool() const {
        return AEGP_IsScriptingAvailable && AEGP_StartQuietErrors && AEGP_EndQuietErrors && AEGP_ExecuteScript;
    }
};

inline Scripting scripting(SuiteLease& utility) {
    if (auto* api = utility.get<AEGP_UtilitySuite6>(kAEGPUtilitySuiteVersion6)) return Scripting::from(*api);
    if (auto* api = utility.get<AEGP_UtilitySuite5>(kAEGPUtilitySuiteVersion5)) return Scripting::from(*api);
    if (auto* api = utility.get<AEGP_UtilitySuite4>(kAEGPUtilitySuiteVersion4)) return Scripting::from(*api);
    return {};
}

template<class Visit> bool visit_effects(SPBasicSuite* basic, Visit visit) {
    SuiteLease effects(basic, kAEGPEffectSuite);
    if (auto* api = effects.get<AEGP_EffectSuite4>(kAEGPEffectSuiteVersion4)) return visit(*api);
    if (auto* api = effects.get<AEGP_EffectSuite3>(kAEGPEffectSuiteVersion3)) return visit(*api);
    if (auto* api = effects.get<AEGP_EffectSuite2>(kAEGPEffectSuiteVersion2)) return visit(*api);
    if (auto* api = effects.get<AEGP_EffectSuite1>(kAEGPEffectSuiteVersion1)) return visit(*api);
    return false;
}

} // namespace xfx::host
