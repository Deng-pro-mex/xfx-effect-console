#include "ae_script.h"
#include "layer_styles.h"

#include <cstdint>
#include <string_view>

namespace xfx {
namespace {

void append_hex_unit(std::string& out, std::uint32_t unit) {
    static const char hex[] = "0123456789abcdef";
    out += "\\u";
    for (int shift = 12; shift >= 0; shift -= 4) {
        out += hex[(unit >> shift) & 15];
    }
}

void append_js_character(std::string& out, std::uint32_t codepoint) {
    if (codepoint == '"' || codepoint == '\\') {
        out += '\\';
        out += static_cast<char>(codepoint);
    } else if (codepoint >= 0x20 && codepoint < 0x7f) {
        out += static_cast<char>(codepoint);
    } else if (codepoint <= 0xffff) {
        append_hex_unit(out, codepoint);
    } else if (codepoint <= 0x10ffff) {
        codepoint -= 0x10000;
        append_hex_unit(out, 0xd800 + (codepoint >> 10));
        append_hex_unit(out, 0xdc00 + (codepoint & 0x3ff));
    } else {
        append_hex_unit(out, 0xfffd);
    }
}

// Escaping UTF-16 code units also works with Windows surrogate pairs. Platforms
// with a 32-bit wchar_t use append_js_character's surrogate-pair conversion.
std::string js_string(const std::wstring& value) {
    std::string out = "\"";
    for (const wchar_t character : value) {
        append_js_character(out, static_cast<std::uint32_t>(character));
    }
    return out + '"';
}

std::string js_string(std::string_view value) {
    std::string out = "\"";
    for (std::size_t i = 0; i < value.size();) {
        const auto first = static_cast<unsigned char>(value[i]);
        std::uint32_t codepoint = first;
        std::size_t length = 1;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) {
            length = 2;
            minimum = 0x80;
            codepoint &= 0x1f;
        } else if (first >= 0xe0 && first <= 0xef) {
            length = 3;
            minimum = 0x800;
            codepoint &= 0x0f;
        } else if (first >= 0xf0 && first <= 0xf4) {
            length = 4;
            minimum = 0x10000;
            codepoint &= 0x07;
        } else if (first >= 0x80) {
            append_js_character(out, 0xfffd);
            ++i;
            continue;
        }
        bool valid = length <= value.size() - i;
        for (std::size_t j = 1; valid && j < length; ++j) {
            const auto next = static_cast<unsigned char>(value[i + j]);
            valid = (next & 0xc0) == 0x80;
            codepoint = (codepoint << 6) | (next & 0x3f);
        }
        valid = valid && codepoint >= minimum && codepoint <= 0x10ffff &&
                !(codepoint >= 0xd800 && codepoint <= 0xdfff);
        append_js_character(out, valid ? codepoint : 0xfffd);
        i += valid ? length : 1;
    }
    return out + '"';
}

std::string wrap_script(const std::string& body) {
    return R"JS((function () {
    var completed = 0;
    var problems = [];
    var undoOpen = false;
    function clean(value) {
        return String(value).replace(/[\x00-\x1f\u2028\u2029]/g, " ");
    }
    function problem(error, prefix) {
        var message = error && error.message ? error.message : String(error);
        problems.push(clean((prefix || "") + message));
    }
    function beginUndo(label) {
        app.beginUndoGroup(label);
        undoOpen = true;
    }
    function activeComp() {
        if (!app.project) { throw new Error("请先打开 AE 项目"); }
        var comp = app.project.activeItem;
        if (!(comp instanceof CompItem)) { throw new Error("请先激活一个合成"); }
        return comp;
    }
    function selectedLayers(comp) {
        var selected = comp.selectedLayers;
        var snapshot = [];
        for (var i = 0; i < selected.length; i++) { snapshot.push(selected[i]); }
        if (!snapshot.length) { throw new Error("请先选择一个或多个图层"); }
        return snapshot;
    }
    try {
)JS" + body + R"JS(
    } catch (error) {
        problem(error);
    } finally {
        if (undoOpen) {
            try { app.endUndoGroup(); }
            catch (undoError) { problem(undoError, "结束撤销组失败: "); }
        }
    }
    if (problems.length) {
        return completed > 0 ? "PARTIAL\t" + completed + "\t" + problems.join("；")
                             : "ERROR\t" + problems.join("；");
    }
    return "OK\t" + completed;
}());)JS";
}

std::string target_arguments(const ApplyTarget& target) {
    std::string ids;
    for (const auto id : target.layer_ids) {
        if (!ids.empty()) ids += ",";
        ids += std::to_string(id);
    }
    return "var expectedComp = " + std::to_string(target.comp_id) + ", expected = [" + ids + "]";
}

std::string verify_layers(const std::vector<long>& live_indices) {
    std::string positions;
    for (const auto index : live_indices) {
        if (!positions.empty()) positions += ",";
        positions += std::to_string(index);
    }
    return "        var nativePositions = [" + positions + R"JS(];
        if (expected.length) {
            if (layers.length !== expected.length) throw new Error(changed);
            // Only legacy hosts lacking Layer.id may use the positions read by
            // the native ID check in this same callback. Never weaken a present ID.
            var legacy = typeof layers[0].id === "undefined";
            if (legacy) {
                var major = parseInt(app.version, 10);
                if (!(major > 0 && major < 22) || nativePositions.length !== expected.length ||
                    comp.selectedLayers.length !== expected.length) throw new Error(changed);
            }
            var keys = legacy ? nativePositions : expected, required = {}, t;
            for (t = 0; t < keys.length; ++t) {
                if (required[keys[t]] === true) throw new Error(changed);
                required[keys[t]] = true;
            }
            for (t = 0; t < layers.length; ++t) {
                var chosen = layers[t], key = legacy ? chosen.index : chosen.id;
                if (typeof key !== "number" || required[key] !== true || chosen.containingComp !== comp)
                    throw new Error(changed);
                if (legacy && (typeof chosen.id !== "undefined" || !chosen.selected || comp.layer(key) !== chosen))
                    throw new Error(changed);
                required[key] = false;
            }
        })JS";
}

// Verify the complete set, independent of selection order. Never redirect a
// pending edit to a newly active comp, or synthesize a selection for effects.
std::string checked_selection(const ApplyTarget& target, const std::vector<long>& live_indices) {
    return "        " + target_arguments(target) + R"JS(;
        var comp = activeComp();
        var layers = selectedLayers(comp);
        var changed = "合成或选层已变化，请重新选择图层后再试";
        if (expectedComp && comp.id !== expectedComp) throw new Error(changed);
        )JS" + verify_layers(live_indices);
}

}  // namespace

std::string script_apply_effect(const std::string& match_name, const ApplyTarget& target, const std::vector<long>& live_indices) {
    return wrap_script("        var matchName = " + js_string(std::string_view(match_name)) + R"JS(;
        if (!matchName) { throw new Error("效果标识不能为空"); }
        // Revalidate cached/shortcut IDs against this host before opening undo
        // or changing layers. Never substitute a similarly named effect.
        var registered = app.effects, total = registered && registered.length;
        if (!registered || typeof total !== "number" || !isFinite(total) || total < 0 ||
            total > 100000 || total !== Math.floor(total)) {
            throw new Error("无法读取有效的已注册效果清单，请刷新索引: " + matchName);
        }
        var matched = false, visibleName = "", visibleCategory = "";
        function trimMetadata(value) {
            return String(value == null ? "" : value).replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, "");
        }
        for (var n = 0; n < total; ++n) {
            var label, category;
            try {
                var entry = registered[n];
                if (!entry || entry.matchName !== matchName) continue;
                matched = true;
                category = trimMetadata(entry.category);
                label = trimMetadata(entry.displayName);
            } catch (unreadable) { continue; }
            if (!label || !category || category === "_Obsolete") continue;
            if (visibleName && (visibleName !== label || visibleCategory !== category))
                throw new Error("多个可见效果共用同一标识，无法安全选择，请检查重复安装: " + matchName);
            visibleName = label; visibleCategory = category;
        }
        if (!matched) { throw new Error("效果已不可用，请刷新索引: " + matchName); }
        if (!visibleName) {
            throw new Error("该条目是隐藏旧版、内部注册项或元数据缺失，不作为可添加效果公开: " + matchName);
        }
        )JS" + checked_selection(target, live_indices) + R"JS(
        var undoLabel = "XFXConsole 应用效果";
        for (var i = 0; i < layers.length; i++) {
            var layer = layers[i], adding = false;
            try {
                if (app.project.activeItem !== comp || layer.containingComp !== comp) throw new Error(changed);
                if (layer.locked) throw new Error("图层已锁定，请解锁后重试");
                var effects = layer.property("ADBE Effect Parade");
                if (!effects) { throw new Error("当前图层没有可添加效果的属性组: " + matchName); }
                if (!effects.canAddProperty(matchName)) {
                    throw new Error("AE 拒绝向当前图层添加此效果，请检查图层类型或插件状态: " + matchName);
                }
                if (!undoOpen) beginUndo(undoLabel);
                adding = true;
                var added = effects.addProperty(matchName);
                if (!added) throw new Error("AE 未能创建效果");
                if (added.matchName !== matchName) {
                    problem("AE 返回了不同的效果，请检查图层并撤销，本次已停止");
                    break;
                }
                completed++;
            } catch (layerError) {
                if (adding) {
                    problem(layerError, "添加结果未确认，已停止。请先检查图层再重试：");
                    break;
                }
                problem(layerError, "图层 " + layer.name + ": ");
            }
        })JS");
}

std::string script_apply_layer_style(const std::string& match_name,
                                    const ApplyTarget& target, bool recover_handoff, const std::vector<long>& live_indices) {
    const auto* style = find_layer_style(match_name);
    if (!style) return wrap_script("        throw new Error(\"未知图层样式标识\");");
    return wrap_script("        var styleId = " + js_string(std::string_view(style->match_name)) +
        "; var commandId = " + std::to_string(style->command_id) +
        "; " + target_arguments(target) + ", recoverHandoff = " + (recover_handoff ? "true" : "false") + R"JS(;
        var comp = activeComp();
        var changed = "合成或选层已变化，请在时间线重新选中目标图层后再点样式";
        if (expectedComp && comp.id !== expectedComp) throw new Error(changed);
        var layers = [], selection = [], previousViewer = app.activeViewer, touchedViewer = false;
        var viewerReady = false, recovered = false;
        var live = comp.selectedLayers, n, k;
        for (n = 0; n < live.length; ++n) layers.push(live[n]);
        // A panel focus change can leave the collection empty for a frame.
        if (!layers.length) {
            for (n = 1; n <= comp.numLayers; ++n) {
                var candidate = comp.layer(n);
                if (candidate.selected) layers.push(candidate);
            }
        }
        for (n = 0; n < layers.length; ++n) selection.push(layers[n]);
        if (!layers.length) {
            // Timeline property focus can be the only live selection. Never use
            // a property from another composition, or add to explicit targets.
            var props = comp.selectedProperties || [], owners = {};
            for (n = 0; n < props.length; ++n) {
                var prop = props[n];
                var owner = prop.propertyDepth > 0 ? prop.propertyGroup(prop.propertyDepth) : null;
                if (owner && owner.containingComp === comp && !owners[owner.index]) {
                    owners[owner.index] = true;
                    layers.push(owner);
                }
            }
        }
        if (expected.length) {
            var wanted = {};
            for (n = 0; n < expected.length; ++n) wanted[expected[n]] = true;
            if (!layers.length && recoverHandoff) {
                recovered = true;
                // Only this click, this composition, and every original layer ID.
                var byId = {};
                for (n = 1; n <= comp.numLayers; ++n) {
                    var current = comp.layer(n);
                    if (wanted[current.id]) byId[current.id] = current;
                }
                for (n = 0; n < expected.length; ++n) {
                    var original = byId[expected[n]];
                    if (!original) throw new Error(changed);
                    layers.push(original); selection.push(original);
                }
            }
        }
        )JS" + verify_layers(live_indices) + R"JS(
        if (!layers.length) throw new Error("请先在 AE 时间线选中图层，再点样式");
        function clearSelection() {
            // Make a copy before mutation: some hosts return a live collection.
            var selected = comp.selectedLayers, clear = [];
            for (var j = 0; j < selected.length; ++j) clear.push(selected[j]);
            for (j = 0; j < clear.length; ++j) clear[j].selected = false;
        }
        function styleGroup(layer) {
            var styles = layer.property("ADBE Layer Styles");
            if (styles && styles.canSetEnabled && !styles.enabled)
                throw new Error("图层样式总开关已关闭，请先在 AE 中启用，避免同时启用其他样式");
            return styles ? styles.property(styleId) : null;
        }
        function requireCompViewer() {
            if (app.project.activeItem !== comp || !app.activeViewer ||
                app.activeViewer.type !== ViewerType.VIEWER_COMPOSITION)
                throw new Error("请先激活目标合成查看器，再点样式");
        }
        beginUndo("效果控制台 添加图层样式");
        try {
            for (var i = 0; i < layers.length; ++i) {
                var layer = layers[i], changingStyle = false;
                try {
                    if (app.project.activeItem !== comp || layer.containingComp !== comp) throw new Error(changed);
                    if (!(layer instanceof AVLayer)) throw new Error("图层样式仅支持普通、文字或形状等 AV 图层");
                    if (layer.locked) throw new Error("图层已锁定，请解锁后重试");
                    var group = styleGroup(layer);
                    if (!group) throw new Error("此图层没有图层样式属性组");
                    // AE exposes uncreated styles as hidden property groups.
                    // Only a group with canSetEnabled can be enabled directly.
                    if (!group.canSetEnabled) {
                        // Opening a viewer may discard/reset selection. Activate it
                        // first, then isolate and verify the one menu recipient.
                        if (!viewerReady) {
                            touchedViewer = true;
                            var viewer = comp.openInViewer();
                            // Some AE builds return undefined after a successful open.
                            // A null viewer or an explicit refusal is not a success.
                            if (viewer === null || (viewer && typeof viewer.setActive === "function" &&
                                viewer.setActive() === false))
                                throw new Error("无法激活目标合成查看器，未执行样式菜单");
                            viewerReady = true;
                        }
                        requireCompViewer();
                        clearSelection();
                        layer.selected = true;
                        var target = comp.selectedLayers;
                        if (target.length !== 1 || target[0].index !== layer.index ||
                            (layer.id !== undefined && target[0].id !== layer.id))
                            throw new Error("无法单独选中该图层，未执行样式菜单");
                        requireCompViewer(); // changing the selection can also change focus
                        changingStyle = true;
                        app.executeCommand(commandId);
                        // Menu actions can invalidate property references.
                        group = styleGroup(layer);
                    }
                    if (!group || !group.canSetEnabled) throw new Error("AE 未创建指定图层样式，请检查合成查看器或图层兼容性: " + styleId);
                    if (!group.enabled) { changingStyle = true; group.enabled = true; }
                    if (!group.enabled) throw new Error("图层样式未能启用: " + styleId);
                    completed++;
                } catch (layerError) {
                    if (changingStyle) {
                        problem(layerError, "样式结果未确认，已停止。请先检查图层：");
                        break;
                    }
                    problem(layerError, "图层 " + layer.name + ": ");
                }
            }
        } finally {
            if (touchedViewer || recovered) {
                // Restoring focus can itself clear selection. Restore layers LAST.
                if (touchedViewer && previousViewer && typeof previousViewer.setActive === "function") {
                    try { previousViewer.setActive(); }
                    catch (viewerError) { problem(viewerError, "恢复查看器失败: "); }
                }
                try { clearSelection(); }
                catch (clearError) { problem(clearError, "清理临时选择失败: "); }
                for (k = 0; k < selection.length; ++k) {
                    try { selection[k].selected = true; }
                    catch (selectionError) { problem(selectionError, "恢复图层选择失败: "); }
                }
            }
        })JS");
}

std::string script_apply_preset(const std::wstring& path, const ApplyTarget& target, const std::vector<long>& live_indices) {
    return wrap_script("        var path = " + js_string(path) + R"JS(;
        if (!path) { throw new Error("预设路径不能为空"); }
        )JS" + checked_selection(target, live_indices) + R"JS(
        var preset = new File(path);
        if (!preset.exists) { throw new Error("找不到动画预设文件"); }
        var clearSelection = function () {
            for (var n = 1; n <= comp.numLayers; n++) { comp.layer(n).selected = false; }
        };
        beginUndo("XFXConsole 应用动画预设");
        try {
            for (var i = 0; i < layers.length; i++) {
                var applying = false;
                try {
                    if (app.project.activeItem !== comp || layers[i].containingComp !== comp) throw new Error(changed);
                    if (layers[i].locked) throw new Error("图层已锁定，请解锁后重试");
                    clearSelection();
                    layers[i].selected = true;
                    var isolated = comp.selectedLayers;
                    if (isolated.length !== 1 || isolated[0] !== layers[i] || app.project.activeItem !== comp)
                        throw new Error("无法单独选中该图层，未执行预设");
                    applying = true;
                    layers[i].applyPreset(preset);
                    completed++;
                } catch (layerError) {
                    if (applying) {
                        problem(layerError, "预设结果未确认，已停止。请先检查图层：");
                        break;
                    }
                    problem(layerError, "图层 " + layers[i].name + ": ");
                }
            }
        } finally {
            // Presets may change selection or create layers. Clear the current
            // comp selection, then restore the original layer references.
            for (var n = 1; n <= comp.numLayers; n++) {
                try { comp.layer(n).selected = false; }
                catch (clearError) { problem(clearError, "恢复图层选择失败: "); }
            }
            for (var j = 0; j < layers.length; j++) {
                try { layers[j].selected = true; }
                catch (restoreError) { problem(restoreError, "恢复图层选择失败: "); }
            }
        })JS");
}

std::string script_capture_png(const std::wstring& path) {
    return wrap_script("        var path = " + js_string(path) + R"JS(;
        if (!path) { throw new Error("PNG 保存路径不能为空"); }
        var comp = activeComp();
        var file = new File(path);
        if (!file.parent.exists) { throw new Error("PNG 保存文件夹不存在"); }
        if (typeof comp.saveFrameToPng !== "function") {
            throw new Error("当前 AE 版本不支持保存 PNG 帧");
        }
        comp.saveFrameToPng(comp.time, file);
        // ExtendScript may cache File.exists on the pre-render File object.
        // Refresh the object, and allow at most one second for filesystem visibility.
        var saved = new File(path).exists;
        for (var attempt = 0; !saved && attempt < 10; attempt++) {
            $.sleep(100);
            saved = new File(path).exists;
        }
        if (!saved) { throw new Error("AE 未能保存 PNG 帧，请检查写入权限"); }
        completed = 1;)JS");
}

std::string script_import_image(const std::wstring& path) {
    return wrap_script("        var path = " + js_string(path) + R"JS(;
        if (!path) { throw new Error("图片路径不能为空"); }
        if (!app.project) { throw new Error("请先打开 AE 项目"); }
        var file = new File(path);
        if (!file.exists) { throw new Error("找不到要导入的图片"); }
        var options = new ImportOptions(file);
        options.sequence = false;
        beginUndo("XFXConsole 导入图片");
        if (!app.project.importFile(options)) { throw new Error("AE 未能导入图片"); }
        completed = 1;)JS");
}

}  // namespace xfx
