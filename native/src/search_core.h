#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace xfx {

struct CatalogItem {
    std::wstring display_name;
    std::string pinyin_full;
    std::string pinyin_initials;
    std::string english_name;
    std::string match_name;
    std::wstring category;
    std::string source;
    std::wstring item_type = L"effect";
    std::wstring file_path;
    std::wstring translated_name;
    std::vector<std::wstring> aliases;
    // Derived offline from all Chinese names/aliases; callers need not supply these.
    std::vector<std::string> pinyin_full_variants;
    std::vector<std::string> pinyin_initial_variants;
    // Preserve host classification separately from the generic UI type filter.
    std::wstring host_category;
    // Explicit legacy/user dictionary translations remain visible on localized hosts.
    bool translated_name_custom = false;
    // 身份相同但标签/别名/预设路径变化时也必须刷新展示。
    bool operator==(const CatalogItem&) const = default;
};

struct SearchResult {
    CatalogItem item;
    int score = 0;
};

// Lightweight matches borrow the engine's immutable catalog; no CatalogItem copies.
struct SearchCandidate {
    const CatalogItem* item = nullptr;
    int score = 0;
    std::size_t index = 0;
};

class SearchEngine {
public:
    explicit SearchEngine(std::vector<CatalogItem> items);
    static std::wstring normalize_query(const std::wstring& query);
    std::vector<SearchResult> search(const std::wstring& query) const;
    // Catalog/index order, intentionally unsorted so the UI can filter/rank once.
    // Pointers survive subsequent const searches, but not destruction, replacement,
    // assignment or moving of this engine. Do not retain them across a catalog rebuild.
    std::vector<SearchCandidate> search_candidates(const std::wstring& query) const;

    struct IndexedField {
        std::wstring value;
        int exact = 0;
        int prefix = 0;
        int contains = 0;
    };
    struct IndexedItem {
        CatalogItem item;
        std::vector<IndexedField> fields;
    };

private:
    std::vector<IndexedItem> items_;
};

std::wstring catalog_display_name(const CatalogItem& item);
// Preserve original identifiers and user translations; fill known translations and pinyin.
// Safe to call repeatedly. SearchEngine also calls this when accepting a catalog.
void enrich_catalog_item(CatalogItem& item);
std::wstring bilingual_effect_label(const std::wstring& english_name,
                                    const std::wstring& translated_name, bool explicit_translation = false);

} // namespace xfx
