#pragma once

#include <string>
#include <vector>

namespace xfx {

// Generate self-contained, ES3-compatible UTF-8 scripts for AEGP_ExecuteScript.
// Every script evaluates to OK\tN, ERROR\tmessage or PARTIAL\tN\tmessage.
// N counts completed layers (effect/preset) or completed items (capture/import).
// Errors are single-line text with protocol delimiters removed.
// Only immutable IDs may cross a host callback. No layer or effect handles.
struct ApplyTarget {
    long comp_id = 0;
    std::vector<long> layer_ids;
};
// Optional positions are valid only after native identity verification in
// the very same idle callback. Never store them on a pending operation.
std::string script_apply_effect(const std::string& match_name, const ApplyTarget& target = {},
                                const std::vector<long>& live_indices = {});
std::string script_apply_layer_style(const std::string& match_name,
                                    const ApplyTarget& target = {}, bool recover_handoff = false,
                                    const std::vector<long>& live_indices = {});
std::string script_apply_preset(const std::wstring& path, const ApplyTarget& target = {},
                                const std::vector<long>& live_indices = {});
std::string script_capture_png(const std::wstring& path);
std::string script_import_image(const std::wstring& path);

}  // namespace xfx
