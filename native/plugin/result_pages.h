#pragma once

#include "../src/catalog_customization.h"
#include <algorithm>
#include <deque>
#include <memory>
#include <tuple>
#include <unordered_map>

namespace xfx {

// UI-thread only. A page contains pointers, not deep copies of aliases, pinyin
// variants, labels or preset paths. The current LISTBOX retains its own index
// lease, independently of eviction and of catalog changes under Settings.
class ResultPages {
    using Rows = std::vector<const CatalogItem*>;
    struct Page { std::wstring query, filter; Rows rows; };
    struct Rank { int pinned = 10000, recent = 10000; bool favorite = false; };
    struct Match { SearchCandidate hit; Rank rank; };
    std::shared_ptr<const SearchEngine> source_;
    std::vector<std::wstring> pinned_, recent_, favorites_;
    std::unordered_map<std::wstring, Rank> ranks_;
    std::deque<Page> pages_;

    void sync(const std::shared_ptr<const SearchEngine>& source, const Settings& s) {
        if (source_ != source) { pages_.clear(); source_ = source; }
        if (pinned_ == s.pinned && recent_ == s.recent && favorites_ == s.favorites) return;
        std::unordered_map<std::wstring, Rank> next;
        for (size_t i = s.pinned.size(); i-- > 0;) next[s.pinned[i]].pinned = static_cast<int>(i);
        for (size_t i = s.recent.size(); i-- > 0;) next[s.recent[i]].recent = static_cast<int>(i);
        for (const auto& key : s.favorites) next[key].favorite = true;
        auto pins = s.pinned, recent = s.recent, favorites = s.favorites;
        pages_.clear();
        ranks_.swap(next);
        pinned_.swap(pins); recent_.swap(recent); favorites_.swap(favorites);
    }

public:
    const Rows& lookup(const std::shared_ptr<const SearchEngine>& source, const Settings& settings,
                       const std::wstring& query, const std::wstring& filter) {
        sync(source, settings);
        const auto normalized = SearchEngine::normalize_query(query);
        for (const auto& page : pages_)
            if (page.query == normalized && page.filter == filter) return page.rows;

        const auto hits = source->search_candidates(query);
        std::vector<Match> matches;
        matches.reserve(hits.size());
        for (const auto& hit : hits) {
            if ((filter == L"效果" || filter == L"预设") && hit.item->category != filter) continue;
            Rank rank;
            if (!ranks_.empty()) {
                const auto found = ranks_.find(catalog_item_key(*hit.item));
                if (found != ranks_.end()) rank = found->second;
            }
            if (filter == L"收藏" && !rank.favorite) continue;
            if (filter == L"最近" && rank.recent == 10000) continue;
            matches.push_back({hit, rank});
        }
        // Keep the exact score/name ordering and deterministic catalog tie-break.
        std::sort(matches.begin(), matches.end(), [](const Match& a, const Match& b) {
            const auto key = [](const Match& m) {
                return std::tuple(m.rank.pinned >= 10000, m.rank.pinned, m.hit.score, !m.rank.favorite, m.rank.recent);
            };
            if (key(a) != key(b)) return key(a) < key(b);
            if (a.hit.item->display_name != b.hit.item->display_name)
                return a.hit.item->display_name < b.hit.item->display_name;
            return a.hit.index < b.hit.index;
        });
        Page next{normalized, filter, {}};
        next.rows.reserve(matches.size());
        for (const auto& m : matches) next.rows.push_back(m.hit.item);
        // At most eight recent edits/filters. Do not keep a history of raw typed text.
        pages_.push_front(std::move(next));
        if (pages_.size() > 8) pages_.pop_back();
        return pages_.front().rows;
    }
};

} // namespace xfx
