#pragma once

#include "host_suites.h"
#include "../src/ae_script.h"
#include <algorithm>
#include <optional>
#include <set>
#include <utility>

namespace xfx::host {

// AEGP layer IDs predate the script Layer.id property. Only IDs survive an
// idle handoff. The optional one-based positions are for *this* idle only.
inline std::optional<ApplyTarget> selection(SPBasicSuite* basic, AEGP_PluginID plugin,
                                            std::vector<long>* positions) {
    SuiteLease items(basic, kAEGPItemSuite), comps(basic, kAEGPCompSuite);
    SuiteLease layers(basic, kAEGPLayerSuite), collections(basic, kAEGPCollectionSuite);
    AEGP_ItemH item = nullptr;
    AEGP_ItemType type = AEGP_ItemType_NONE;
    A_long comp_id = 0;
    const auto read_item = [&](const auto& api) {
        return api.AEGP_GetActiveItem && api.AEGP_GetItemType && api.AEGP_GetItemID &&
               !api.AEGP_GetActiveItem(&item) && item && !api.AEGP_GetItemType(item, &type) &&
               type == AEGP_ItemType_COMP && !api.AEGP_GetItemID(item, &comp_id) && comp_id;
    };
    if (auto* current = items.get<AEGP_ItemSuite8>(kAEGPItemSuiteVersion8)) {
        if (!read_item(*current)) return {};
    } else if (auto* older = items.get<AEGP_ItemSuite7>(kAEGPItemSuiteVersion7)) {
        if (!read_item(*older)) return {};
    } else return {};
    ApplyTarget result{comp_id, {}};

    decltype(AEGP_CompSuite10::AEGP_GetCompFromItem) from_item{};
    decltype(AEGP_CompSuite10::AEGP_GetNewCollectionFromCompSelection) collect{};
    const auto read_comp = [&](const auto& api) {
        from_item = api.AEGP_GetCompFromItem; collect = api.AEGP_GetNewCollectionFromCompSelection;
    };
    if (auto* current = comps.get<AEGP_CompSuite10>(kAEGPCompSuiteVersion10)) read_comp(*current);
    else if (auto* older = comps.get<AEGP_CompSuite9>(kAEGPCompSuiteVersion9)) read_comp(*older);
    else if (auto* legacy = comps.get<AEGP_CompSuite8>(kAEGPCompSuiteVersion8)) read_comp(*legacy);
    AEGP_CompH comp = nullptr;
    if (!from_item || !collect || from_item(item, &comp) || !comp) return {};

    decltype(AEGP_LayerSuite8::AEGP_GetLayerID) layer_id{};
    decltype(AEGP_LayerSuite8::AEGP_GetLayerIndex) layer_index{};
    const auto read_layer = [&](const auto& api) {
        layer_id = api.AEGP_GetLayerID; layer_index = api.AEGP_GetLayerIndex;
    };
    if (auto* current = layers.get<AEGP_LayerSuite8>(kAEGPLayerSuiteVersion8)) read_layer(*current);
    else if (auto* older = layers.get<AEGP_LayerSuite7>(kAEGPLayerSuiteVersion7)) read_layer(*older);
    if (!layer_id) return {};
    const auto* api = collections.get<AEGP_CollectionSuite2>(kAEGPCollectionSuiteVersion2);
    if (!api || !api->AEGP_DisposeCollection || !api->AEGP_GetCollectionNumItems ||
        !api->AEGP_GetCollectionItemByIndex) return {};
    struct Selection {
        const AEGP_CollectionSuite2& api;
        AEGP_Collection2H handle = nullptr;
        A_Err close() { return api.AEGP_DisposeCollection(std::exchange(handle, nullptr)); }
        ~Selection() noexcept { if (handle) { try { close(); } catch (...) {} } }
    } selected{*api};
    if (collect(plugin, comp, &selected.handle) || !selected.handle) return {};
    A_u_long count = 0;
    if (api->AEGP_GetCollectionNumItems(selected.handle, &count) || count > 100000) return {};
    std::vector<long> indices;
    std::set<long> seen;
    for (A_u_long i = 0; i < count; ++i) {
        AEGP_CollectionItemV2 entry{};
        if (api->AEGP_GetCollectionItemByIndex(selected.handle, i, &entry)) return {};
        if (entry.type != AEGP_CollectionItemType_LAYER) continue;
        auto layer = entry.u.layer.layerH;
        AEGP_LayerIDVal id = 0;
        if (!layer || layer_id(layer, &id) || !id || !seen.insert(id).second) return {};
        result.layer_ids.push_back(id);
        if (positions && layer_index) {
            A_long index = -1;
            if (layer_index(layer, &index) || index < 0 || index >= 100000) layer_index = nullptr;
            else indices.push_back(index + 1);
        }
    }
    if (selected.close()) return {};
    if (positions && indices.size() == result.layer_ids.size()) *positions = std::move(indices);
    return result;
}

inline bool same_layers(const ApplyTarget& first, const ApplyTarget& live) {
    if (!first.comp_id || live.comp_id != first.comp_id || first.layer_ids.size() != live.layer_ids.size()) return false;
    if (first.layer_ids == live.layer_ids) return true;
    auto a = first.layer_ids, b = live.layer_ids;
    std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end());
    return a == b;
}

} // namespace xfx::host
