#pragma once

// Keep this measurement independent of the renderer implementation, so the
// very same fixture can run against the string-based and virtual list.
namespace search_checks {
struct Traffic {
    unsigned writes = 0;
    static LRESULT CALLBACK observe(HWND w, UINT m, WPARAM a, LPARAM b, UINT_PTR, DWORD_PTR ref) {
        if (m == LB_RESETCONTENT || m == LB_ADDSTRING || m == LB_SETITEMDATA || m == LB_SETCOUNT)
            ++reinterpret_cast<Traffic*>(ref)->writes;
        return DefSubclassProc(w,m,a,b);
    }
};

static void profile_input(const std::vector<xfx::CatalogItem>& catalog) {
    using namespace ui_update_checks;
    assert(catalog.size() == 1203 || catalog.size() == 10000);
    g_state->base_catalog = catalog;
    rebuild_customized_catalog();
    SetWindowTextW(g_state->search, L"blur");
    complete_visible_frame();
    const HWND list = g_state->results;
    Traffic traffic;
    assert(SetWindowSubclass(list, Traffic::observe, 701, reinterpret_cast<DWORD_PTR>(&traffic)));
    const auto run = [&](const char* name, std::vector<const wchar_t*> queries) {
        std::vector<double> dispatch, frame, writes;
        const auto before = counters();
        // 6 warmups, 60 samples; no phase instrumentation, logging, or artificial redraw.
        for (int i = 0; i < 66; ++i) {
            const auto query = queries[i % queries.size()];
            traffic.writes = 0;
            const double begin = performance_ms();
            const bool ok = SetWindowTextW(g_state->search, query) != FALSE;
            const double committed = performance_ms();
            complete_visible_frame();
            const double painted = performance_ms();
            assert(ok && list == g_state->results);
            assert(SendMessageW(list,LB_GETCOUNT,0,0) == static_cast<LRESULT>(g_state->displayed_results.size()));
            if (catalog.size() == 10000) {
                const auto expected = std::wstring_view(query) == L"preset" ? 10000u : 1111u;
                assert(g_state->displayed_results.size() == expected);
            }
            if (i >= 6) {
                dispatch.push_back(committed - begin);
                frame.push_back(painted - begin);
                writes.push_back(traffic.writes);
            }
        }
        assert(counters().settings_write == before.settings_write && counters().trace_write == before.trace_write);
        assert(counters().search == before.search + 66);
        for (auto* series : {&dispatch, &frame, &writes}) std::sort(series->begin(), series->end());
        std::cout << "INPUT " << name << " n=60 edit_median_ms=" << dispatch[29] << " edit_p95_ms=" << dispatch[56]
                  << " frame_median_ms=" << frame[29] << " frame_p95_ms=" << frame[56]
                  << " list_writes_p95=" << writes[56] << "\n";
    };
    if (catalog.size() == 10000) {
        // Same wide -> narrow -> backspace path as real input, using the existing
        // 10k preset stress catalog. Catalog construction is not part of typing.
        run("presets-10000", {L"preset", L"preset 9"});
    } else {
        run("broad", {L"e", L"a"});
        run("refine", {L"b", L"bc", L"bcc", L"bc"});
        run("mixed", {L"g", L"ga", L"gau", L"gaus", L"高", L"高斯", L"gsmh", L"blur", L"发", L"发光",
                      L"glo", L"glow", L"adbe", L"noise", L"旋转", L"s", L"sh", L"shadow", L"sg", L"zxqzz"});
    }
    RemoveWindowSubclass(list, Traffic::observe, 701);
}

static void profile_presets() {
    std::vector<xfx::CatalogItem> items;
    items.reserve(10000);
    for (size_t index = 0; index < 10000; ++index) {
        xfx::CatalogItem item;
        item.display_name = L"Preset " + std::to_wstring(9999 - index);
        item.english_name = "Preset " + std::to_string(9999 - index);
        item.item_type = L"preset";
        item.category = L"预设";
        item.file_path = L"C:\\Presets\\group-" + std::to_wstring(index % 20) + L"\\" + item.display_name + L".ffx";
        item.aliases = {L"共享别名", L"batch" + std::to_wstring(index % 7)};
        items.push_back(std::move(item));
    }
    profile_input(items);
}
} // namespace search_checks
