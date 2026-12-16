#pragma once

#include <filesystem>
#include <array>
#include <string>
#include <map>
#include <vector>

namespace xfx {

enum class ThemeMode { Follow, Light, Dark };

// What happens to the input method when the console opens and closes.
enum class ImeMode {
    Restore,        // switch to English on open, restore the previous state on close
    ChineseOnOpen,  // Chinese on open, English on close
    EnglishAlways,  // English on open and English on close
    Disabled        // leave the input method completely alone
};

struct Settings {
    // Kept for older import files; ime_mode is authoritative.
    bool use_english_mode = false;
    bool fixed_window = false;
    bool auto_close = true;
    bool light_theme = false;
    ThemeMode theme_mode = ThemeMode::Follow;
    bool full_resolution_screenshots = true;
    // Apply visible results with top-row 1..9. The keypad always types numbers.
    bool result_digit_shortcut = true;
    ImeMode ime_mode = ImeMode::Restore;
    // Nine-button second strip under the results list. ON by default: it is the visible
    // drop target for dragging a result, and with it off a drag has nowhere to land and
    // appears to do nothing at all.
    bool show_slot_row = true;
    // Round-trip these two legacy strings for older versions, never dispatch them.
    std::wstring slot_row_modifier = L"Ctrl";
    std::wstring result_digit_modifier = L"Alt";
    // Text shown in each of the nine favourites buttons.
    std::array<std::wstring, 9> slot_button_labels{};
    // Independent bindings for the optional second strip. Kept separate from `slots`
    // so the two strips never overwrite each other.
    std::array<std::wstring, 9> row_slots{};
    // Diagnostics are always on and not user configurable; the flag is kept so an
    // imported older settings file still parses.
    bool diagnostic_logging = true;
    // Empty retains the existing product Capture directory for upgrades.
    std::wstring capture_directory;
    std::wstring hotkey = L"Ctrl+Space";
    std::vector<std::wstring> favorites;
    std::vector<std::wstring> pinned;
    std::vector<std::wstring> recent;
    std::map<std::wstring, std::wstring> overrides;
    std::array<std::wstring, 9> slots{};
    std::map<std::wstring, std::vector<std::wstring>> custom_aliases;
    std::array<std::wstring, 9> slot_labels{};
    // 全字段比较用于已成功落盘快照；不改变配置格式。
    bool operator==(const Settings&) const = default;
};

class SettingsStore {
public:
    // Startup allows a missing file. Explicit imports require a readable file.
    static Settings load(const std::filesystem::path& path, bool required = false);
    // User import is strict; startup remains compatible with legacy/unknown records.
    static Settings load_import(const std::filesystem::path& path);
    static void validate_import(const Settings& settings);
    static void save(const std::filesystem::path& path, const Settings& settings);
    static void export_file(const std::filesystem::path& source, const std::filesystem::path& target);
};

} // namespace xfx
