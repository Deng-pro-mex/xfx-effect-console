#pragma once

#include <string>
#include <vector>

namespace xfx {

// Generate self-contained, ES3-compatible UTF-8 scripts for AEGP_ExecuteScript.
// Every script evaluates to OK\tN, ERROR\tmessage or PARTIAL\tN\tmessage.
// N counts completed layers (effect/preset) or completed items (capture/import).
// Errors are single-line text with protocol delimiters removed.
std::string script_apply_effect(const std::string& match_name);
// A single style click may span two idle callbacks. IDs only; never retain host handles.
struct StyleTarget {
    long comp_id = 0;
    std::vector<long> layer_ids;
};
std::string script_apply_layer_style(const std::string& match_name,
                                    const StyleTarget& target = {}, bool recover_handoff = false);
std::string script_apply_preset(const std::wstring& path);
std::string script_capture_png(const std::wstring& path);
std::string script_import_image(const std::wstring& path);

}  // namespace xfx
