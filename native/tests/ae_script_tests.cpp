#include <fstream>
#include <iostream>
#include <string>

#include "../src/ae_script.h"
#include "../src/layer_styles.h"

namespace {

std::string quote_js(const std::string& value) {
    static const char hex[] = "0123456789abcdef";
    std::string result = "\"";
    for (const unsigned char c : value) {
        if (c == '\\' || c == '"') {
            result += '\\';
            result += static_cast<char>(c);
        } else if (c < 0x20) {
            result += "\\u00";
            result += hex[c >> 4];
            result += hex[c & 15];
        } else {
            result += static_cast<char>(c);
        }
    }
    return result + '"';
}

}  // namespace

int main() {
    // The emitted Node suite evaluates the actual C++-generated ExtendScript.
    // AE itself is an external host, so only its documented object boundary is faked.
    const std::wstring hostile_path =
        L"C:\\中文\\O'Brien\\\";injected=true;//\n\t\x01\u2028\U0001F680.png";
    const std::string hostile_match =
        "ADBE \";injected=true;//\n\t\x01中文\xe2\x80\xa8";
    std::ofstream out("ae_script_vm_tests.cjs", std::ios::binary);
    if (!out) {
        std::cerr << "Cannot write AE script VM tests\n";
        return 1;
    }
    out << "const styleScripts = [\n";
    for (const auto& style : xfx::layer_styles) {
        out << "{id:" << quote_js(style.match_name) << ",command:" << style.command_id
            << ",script:" << quote_js(xfx::script_apply_layer_style(style.match_name)) << "},\n";
    }
    std::ofstream style_export("layer_style_scripts.json", std::ios::binary);
    style_export << "[\n";
    for (size_t i = 0; i < xfx::layer_styles.size(); ++i) {
        const auto& style = xfx::layer_styles[i];
        style_export << (i ? ",\n" : "") << "{\"id\":" << quote_js(style.match_name)
            << ",\"command\":" << style.command_id << ",\"script\":"
            << quote_js(xfx::script_apply_layer_style(style.match_name)) << "}";
    }
    style_export << "\n]\n";
    out << "];\nconst unknownStyleScript = " << quote_js(xfx::script_apply_layer_style("unknown;injected=true")) << ";\n";
    const xfx::ApplyTarget target{42, {103, 101}};
    out << "const boundStyle = " << quote_js(xfx::script_apply_layer_style("frameFX/enabled", target, true)) << ";\n";
    out << "const lateStyle = " << quote_js(xfx::script_apply_layer_style("frameFX/enabled", target)) << ";\n";
    out << "const boundEffect = " << quote_js(xfx::script_apply_effect("ADBE Gaussian Blur 2", target)) << ";\n";
    out << "const boundPreset = " << quote_js(xfx::script_apply_preset(L"test.ffx", target)) << ";\n";
    out << "const liveBound = {\n"
        << "effect:" << quote_js(xfx::script_apply_effect("ADBE Gaussian Blur 2", target, {3,1})) << ",\n"
        << "preset:" << quote_js(xfx::script_apply_preset(L"test.ffx", target, {3,1})) << ",\n"
        << "style:" << quote_js(xfx::script_apply_layer_style("frameFX/enabled", target, true, {3,1})) << "};\n";
    out << "const scripts = {\n"
        << "effect: " << quote_js(xfx::script_apply_effect("ADBE Gaussian Blur 2")) << ",\n"
        << "effectEmpty: " << quote_js(xfx::script_apply_effect("")) << ",\n"
        << "effectHostile: " << quote_js(xfx::script_apply_effect(hostile_match)) << ",\n"
        << "preset: " << quote_js(xfx::script_apply_preset(L"C:\\预设\\O'Brien.ffx")) << ",\n"
        << "presetHostile: " << quote_js(xfx::script_apply_preset(hostile_path)) << ",\n"
        << "capture: " << quote_js(xfx::script_capture_png(L"C:\\截图\\合成.png")) << ",\n"
        << "captureHostile: " << quote_js(xfx::script_capture_png(hostile_path)) << ",\n"
        << "captureEmpty: " << quote_js(xfx::script_capture_png(L"")) << ",\n"
        << "importImage: " << quote_js(xfx::script_import_image(L"C:\\截图\\合成.png")) << ",\n"
        << "importHostile: " << quote_js(xfx::script_import_image(hostile_path)) << ",\n"
        << "importEmpty: " << quote_js(xfx::script_import_image(L"")) << "\n};\n";
    out << R"TESTJS(
'use strict';
const assert = require('node:assert/strict');
const vm = require('node:vm');
let passed = 0;
const expectedStyleCommands = [
 ['dropShadow/enabled',9000],['innerShadow/enabled',9001],['outerGlow/enabled',9002],
 ['innerGlow/enabled',9003],['bevelEmboss/enabled',9004],['chromeFX/enabled',9005],
 ['solidFill/enabled',9006],['gradientFill/enabled',9007],['frameFX/enabled',9008],
];
assert.deepEqual(styleScripts.map(style=>[style.id,style.command]),expectedStyleCommands,'native style command table drifted');

function test(name, body) {
    try {
        body();
        passed++;
        console.log('PASS ' + name);
    } catch (error) {
        console.error('FAIL ' + name + '\n' + error.stack);
        process.exitCode = 1;
    }
}

// applyPreset affects the comp's current selection, not just its receiver.
// Modeling that side effect catches an otherwise silent N-squared application bug.
function host(options = {}) {
    const state = {
        begin: 0, end: 0, effectArgs: [], presetSelections: [], styleCommands: [], viewer: 0, styleWrites: [],
        files: [], captures: [], imports: [], existing: new Set(), sleeps: [], pendingCapture: null,
    };
    class CompItem {
        constructor() {
            this.time = 3.75;
            this._layers = [];
        }
        get selectedLayers() {
            if (options.emptyRead) { options.emptyRead=false; return []; }
            return this._layers.filter(layer => layer.selected);
        }
        get selectedProperties() {
            return (options.properties || []).map(index=>({propertyDepth:2, propertyGroup:n=>n===2 ? this.layer(index) : null}));
        }
        get numLayers() { return this._layers.length; }
        layer(index) { return this._layers[index - 1]; }
        openInViewer() { state.viewer++; if (options.viewerError) throw Error('viewer failed');
            if (options.viewerDrops) this._layers.forEach(layer=>layer.selected=false);
            if (options.nullViewer) return null;
            return options.undefinedViewerReturn ? undefined : {setActive(){return !options.refuseActivation;}}; }
        saveFrameToPng(time, file) {
            state.captures.push({time, path: file.fsName});
            if (options.captureError) throw Error(options.captureError);
            if (!options.captureNoFile) {
                if (options.captureDelay) state.pendingCapture = file.fsName;
                else state.existing.add(file.fsName);
            }
        }
    }
    class File {
        constructor(path) {
            this.fsName = path;
            this.parent = {exists: options.parentExists !== false};
            this.cachedExists = options.fileExists !== false || state.existing.has(path);
            state.files.push(path);
        }
        get exists() {
            return options.cacheFileExists ? this.cachedExists :
                options.fileExists !== false || state.existing.has(this.fsName);
        }
    }
    class ImportOptions {
        constructor(file) { this.file = file; this.sequence = true; }
    }
    class AVLayer {}
    const comp = new CompItem();
    const styleGroups = new Map();
    function groupFor(index, id) {
        const key = index + ':' + id;
        if (!styleGroups.has(key)) {
            const definition = options.existingStyles?.[index]?.[id];
            const value = {canSetEnabled: definition !== undefined, _enabled: !!definition, parameter: 47};
            Object.defineProperty(value, 'enabled', {get(){return this._enabled;},set(v){
                if (!this.canSetEnabled) throw Error('style not exposed');
                state.styleWrites.push({index,id,value:v}); this._enabled=v;
            }});
            styleGroups.set(key, value);
        }
        return styleGroups.get(key);
    }
    const selection = options.selection || [true, true];
    comp._layers = selection.map((selected, index) => ({
        name: '图层 ' + (index + 1), index: index + 1, id: 101 + index, containingComp: comp, selected,
        locked: options.lockedLayer === index + 1,
        effects: [], presets: [],
        property(name) {
            if (name === 'ADBE Layer Styles') {
                if (options.noStyleGroup === this.index) return null;
                return {canSetEnabled: options.parentDisabled === this.index, enabled: options.parentDisabled !== this.index,
                    property: id => groupFor(this.index, id)};
            }
            assert.equal(name, 'ADBE Effect Parade');
            if (options.noEffectGroup === this.index) return null;
            return {
                canAddProperty: () => options.incompatibleLayer !== this.index,
                addProperty: matchName => {
                    state.effectArgs.push(matchName);
                    if (options.effectError === this.index) throw Error('cannot add\tbroken\nplugin');
                    if (options.nullEffect === this.index) return null;
                    this.effects.push(matchName);
                    if (options.throwAfterAdd === this.index) throw Error('vendor crashed after write');
                    if (options.nullAfterAdd === this.index) return null;
                    if (options.changeSelection) comp._layers.forEach(layer => layer.selected = false);
                    return {matchName: options.wrongEffect === this.index ? 'different' : matchName};
                },
            };
        },
        applyPreset(file) {
            const selectedLayers = comp.selectedLayers;
            state.presetSelections.push(selectedLayers.map(layer => layer.index));
            if (options.presetError === this.index) throw Error('preset failed\tbad\nfile');
            selectedLayers.forEach(layer => layer.presets.push(file.fsName));
            if (options.throwAfterPreset === this.index) throw Error('preset changed then failed');
            if (options.changeSelection) comp._layers.forEach(layer => layer.selected = true);
        },
    }));
    comp.id = options.compId || 42;
    if (options.noLayerId) comp._layers.forEach(l=>{delete l.id;});
    if (options.mixedLayerId) comp.layer(3).id = 103;
    if (options.swapLayer) comp.layer(1).id = 999;
    if (options.reordered) {comp.layer(1).id = 103;comp.layer(3).id = 101;}
    if (options.foreignOwner) comp._layers[1].containingComp = new CompItem();
    if (options.redirectSelection) {
        let selected=true;
        Object.defineProperty(comp._layers[0],'selected',{get:()=>selected, set:value=>{
            if (value && (state.viewer || options.redirectPreset)) {comp._layers[1].selected=true;selected=false;} else selected=value;
        }});
    }
    if (options.loseViewerOnSelect) {
        let selected=true;
        Object.defineProperty(comp._layers[0], 'selected', {get:()=>selected, set:value=>{
            selected=value;
            if (value && state.viewer) context.app.activeViewer.type = 2;
        }});
    }
    comp._layers.forEach(layer => { if (options.nonAVLayer !== layer.index) Object.setPrototypeOf(layer, AVLayer.prototype); });
    const project = {
        activeItem: options.noComp ? {} : comp,
        importFile(importOptions) {
            assert.ok(importOptions instanceof ImportOptions);
            if (options.importError) throw Error(options.importError);
            if (options.nullImport) return null;
            const item = {path: importOptions.file.fsName, sequence: importOptions.sequence};
            state.imports.push(item);
            return item;
        },
    };
    const context = {
        CompItem, AVLayer, File, ImportOptions, injected: false,
        ViewerType: {VIEWER_COMPOSITION: 1},
        $: {sleep(milliseconds) {
            state.sleeps.push(milliseconds);
            if (state.pendingCapture && state.sleeps.length >= options.captureDelay) {
                state.existing.add(state.pendingCapture);
            }
        }},
        app: {
            version: options.version || '25.4.0',
            project: options.noProject ? null : project,
            activeViewer: options.noActiveViewer ? null : {type: options.wrongViewer ? 2 : 1, setActive(){
                if(options.restoreDrops) comp._layers.forEach(layer=>layer.selected=false);
            }},
            effects: Object.hasOwn(options, 'registeredEffects') ? options.registeredEffects : [
                {matchName: 'ADBE Gaussian Blur 2', displayName: 'Gaussian Blur', category: 'Blur'},
                {matchName: 'ADBE ";injected=true;//\n\t\x01中文\u2028', displayName: 'Hostile quoted ID', category: 'Vendor'},
            ],
            executeCommand(command) {
                const selected = comp.selectedLayers;
                state.styleCommands.push({command, selection:selected.map(layer=>layer.index)});
                assert.equal(selected.length, 1, 'menu style action must isolate one target layer');
                if (options.styleCommandError === selected[0].index) throw Error('style command failed');
                const definition = styleScripts.find(style=>style.command===command);
                assert.ok(definition, 'unrecognized command');
                if (!options.styleCommandNoop) {
                    const group=groupFor(selected[0].index,definition.id);
                    group.canSetEnabled=true;group._enabled=true;
                }
                if (options.changeSelection) comp._layers.forEach(layer=>layer.selected=true);
            },
            beginUndoGroup(label) {
                if (options.beginError) throw Error('undo begin failed');
                assert.ok(label.length);
                state.begin++;
            },
            endUndoGroup() {
                state.end++;
                if (options.endError) throw Error('undo end failed');
            },
        },
    };
    return {state, comp, context, styleGroups};
}

function run(script, options) {
    const result = host(options);
    result.value = vm.runInNewContext(script, result.context, {timeout: 1000});
    assert.equal(typeof result.value, 'string', 'AEGP must receive a protocol string');
    return result;
}

function errorStatus(result) {
    assert.match(result.value, /^ERROR\t[^\t\r\n]+$/);
}

function balanced(result, expected = 1) {
    assert.equal(result.state.begin, expected);
    assert.equal(result.state.end, expected);
}

)TESTJS";
    out << R"TESTJS(
for (const style of styleScripts) {
    test('native layer style ' + style.id + ' applies once per selected layer and restores selection', () => {
        const selection=[true,false,true];
        const r=run(style.script,{selection,changeSelection:true});
        assert.equal(r.value,'OK\t2'); balanced(r);
        assert.deepEqual(r.state.styleCommands.map(call=>call.command),[style.command,style.command]);
        assert.deepEqual(r.state.styleCommands.map(call=>call.selection),[[1],[3]]);
        assert.deepEqual(r.comp._layers.map(layer=>layer.selected),selection);
        assert.equal(r.state.effectArgs.length,0,'styles must not use effect.addProperty');
    });
    test('existing enabled/disabled style ' + style.id + ' preserves parameters without menu toggle', () => {
        const r=run(style.script,{existingStyles:{1:{[style.id]:true},2:{[style.id]:false}}});
        assert.equal(r.value,'OK\t2');balanced(r);
        assert.equal(r.state.styleCommands.length,0);
        for(const group of r.styleGroups.values()){assert.equal(group.enabled,true);assert.equal(group.parameter,47);}
    });
}
for(const options of [{noProject:true},{noComp:true},{selection:[false,false]}]){
    test('layer style validates project/composition/selection before mutation '+JSON.stringify(options),()=>{
        const r=run(styleScripts[0].script,options);errorStatus(r);balanced(r,0);assert.equal(r.state.styleCommands.length,0);
    });
}
test('unknown style never invokes a menu command',()=>{
    const r=run(unknownStyleScript);errorStatus(r);balanced(r,0);assert.equal(r.state.styleCommands.length,0);
});
for(const options of [{lockedLayer:2},{nonAVLayer:2},{noStyleGroup:2},{styleCommandError:2},{parentDisabled:2}]){
    test('layer style reports partial and restores original selection '+JSON.stringify(options),()=>{
        const r=run(styleScripts[8].script,{...options,selection:[true,true,false]});
        assert.match(r.value,/^PARTIAL\t1\t/);balanced(r);assert.deepEqual(r.comp._layers.map(layer=>layer.selected),[true,true,false]);
    });
}
test('disabled parent style group refuses without touching menu or child parameters',()=>{
    const r=run(styleScripts[0].script,{selection:[true],parentDisabled:1,
        existingStyles:{1:{'dropShadow/enabled':false,'innerGlow/enabled':true}}});
    errorStatus(r);balanced(r);assert.equal(r.state.styleCommands.length,0);assert.equal(r.state.styleWrites.length,0);
    assert.deepEqual(r.comp._layers.map(layer=>layer.selected),[true]);
});
test('style command that silently does nothing is not reported as success',()=>{
    const r=run(styleScripts[0].script,{styleCommandNoop:true});errorStatus(r);balanced(r);assert.equal(r.value.startsWith('OK'),false);
});
for(const options of [{wrongViewer:true},{noActiveViewer:true},{viewerError:true},
                      {nullViewer:true},{refuseActivation:true},{loseViewerOnSelect:true}]) {
    test('style refuses unverified comp viewer before command '+JSON.stringify(options),()=>{
        const r=run(styleScripts[0].script,options);errorStatus(r);balanced(r);assert.equal(r.state.styleCommands.length,0);
        assert.deepEqual(r.comp._layers.map(layer=>layer.selected),[true,true]);
    });
}
test('undefined openInViewer return is accepted only with verified actual composition viewer',()=>{
    const r=run(styleScripts[0].script,{undefinedViewerReturn:true});assert.equal(r.value,'OK\t2');
});
test('style never changes selection if undo group cannot begin',()=>{
    const r=run(styleScripts[0].script,{beginError:true,selection:[true,false]});errorStatus(r);balanced(r,0);
    assert.equal(r.state.styleCommands.length,0);assert.deepEqual(r.comp._layers.map(layer=>layer.selected),[true,false]);
});

for(const style of styleScripts) {
    test('style survives viewer resetting the selection: '+style.id,()=>{
        const selection=[false,true,false,true];
        const r=run(style.script,{selection,viewerDrops:true,changeSelection:true,restoreDrops:true});
        assert.equal(r.value,'OK\t2'); balanced(r);
        assert.deepEqual(r.state.styleCommands.map(c=>c.selection),[[2],[4]]);
        assert.deepEqual(r.comp._layers.map(l=>l.selected),selection);
    });
}
test('an empty selection cache can be recovered from actual selected flags',()=>{
    const r=run(styleScripts[0].script,{selection:[false,true],emptyRead:true});
    assert.equal(r.value,'OK\t1');assert.deepEqual(r.state.styleCommands.map(c=>c.selection),[[2]]);
});
test('use only selected property owners in the same comp, deduplicated',()=>{
    const r=run(styleScripts[2].script,{selection:[false,false,false],properties:[3,3,2]});
    assert.equal(r.value,'OK\t2');assert.deepEqual(r.state.styleCommands.map(c=>c.selection),[[3],[2]]);
    assert.deepEqual(r.comp._layers.map(l=>l.selected),[false,false,false]);
});
test('a real layer selection takes precedence over property focus',()=>{
    const r=run(styleScripts[3].script,{selection:[true,false],properties:[2]});
    assert.equal(r.value,'OK\t1');assert.deepEqual(r.state.styleCommands.map(c=>c.selection),[[1]]);
});
test('no selection gives guidance without opening a viewer or undo group',()=>{
    const r=run(styleScripts[0].script,{selection:[false,false]});
    errorStatus(r);balanced(r,0);assert.equal(r.state.viewer,0);assert.match(r.value,/时间线/);
});
test('never execute a menu if AE refuses the requested layer selection',()=>{
    const r=run(styleScripts[0].script,{selection:[true,false],redirectSelection:true});
    errorStatus(r);assert.equal(r.state.styleCommands.length,0);balanced(r);
});
test('already-enabled styles never steal viewer focus or clear selections',()=>{
    const id=styleScripts[0].id;
    const r=run(styleScripts[0].script,{selection:[true],existingStyles:{1:{[id]:true}},restoreDrops:true});
    assert.equal(r.state.viewer,0);assert.equal(r.comp._layers[0].selected,true);
});

test('verified native click repairs a lost handoff selection by id, not by position',()=>{
    const r=run(boundStyle,{selection:[false,false,false]});
    assert.equal(r.value,'OK\t2');assert.deepEqual(r.state.styleCommands.map(c=>c.selection),[[3],[1]]);
    assert.deepEqual(r.comp._layers.map(l=>l.selected),[true,false,true]);
});
test('a changed composition, missing layer, changed selection or late retry never redirects a style',()=>{
    for(const [script,options] of [[boundStyle,{selection:[false,true,false]}],
            [boundStyle,{selection:[true,false,true],compId:80}], [boundStyle,{selection:[false,false]}],
            [lateStyle,{selection:[false,false,false]}]]) {
        const r=run(script,options);errorStatus(r);balanced(r,0);assert.equal(r.state.styleCommands.length,0);
        assert.deepEqual(r.comp._layers.map(l=>l.selected),options.selection);
    }
});
test('an unchanged set remains valid after reordering and a slow handoff',()=>{
    const r=run(lateStyle,{selection:[true,false,true]});
    assert.equal(r.value,'OK\t2');assert.deepEqual(r.state.styleCommands.map(c=>c.selection),[[1],[3]]);
});
test('a property from an unrelated comp is not a layer selection',()=>{
    const r=run(styleScripts[0].script,{selection:[false,false],properties:[2],foreignOwner:true});
    errorStatus(r);balanced(r,0);assert.equal(r.state.styleCommands.length,0);
});

)TESTJS";
    out << R"TESTJS(
for(const [kind, script] of Object.entries(liveBound)) {
    const base = {selection:[true,false,true], noLayerId:true, version:'18.4.6'};
    test(kind+' can use complete live native positions on an older host even in reverse order',()=>{
        const r=run(script,base); assert.equal(r.value,'OK\t2'); balanced(r);
        assert.equal(r.state.effectArgs.length + r.state.presetSelections.length + r.state.styleCommands.length,2);
    });
    for (const change of [{version:'22.0'}, {version:'unknown'}, {selection:[true,true,false]},
            {selection:[true,false,false]}, {selection:[false,false,false]}, {compId:43},
            {mixedLayerId:true}, {noLayerId:false,swapLayer:true}, {foreignOwner:true,selection:[true,true,false]}]) {
        test(kind+' never redirects an ambiguous legacy target '+JSON.stringify(change),()=>{
            const r=run(script,{...base,...change});errorStatus(r);balanced(r,0);
            assert.equal(r.state.effectArgs.length + r.state.presetSelections.length + r.state.styleCommands.length,0);
        });
    }
    test(kind+' cannot fall back without a same-callback native proof',()=>{
        const r=run(({effect:boundEffect,preset:boundPreset,style:boundStyle})[kind],base);
        errorStatus(r);balanced(r,0);
    });
    test(kind+' prefers stable IDs over index hints when available',()=>{
        const r=run(script,{...base,noLayerId:false,version:'25.4',reordered:true});
        assert.equal(r.value,'OK\t2');balanced(r);
    });
}
test('legacy style cannot recover an empty selection or use properties as position proof',()=>{
    const r=run(liveBound.style,{selection:[false,false,false],properties:[1,3],version:'17.0',noLayerId:true});
    errorStatus(r);balanced(r,0);assert.deepEqual(r.state.styleCommands,[]);
});
for(const options of [{styleCommandNoop:true},{styleCommandError:1}]) {
    test('ambiguous menu result stops after one command and restores original selection '+JSON.stringify(options),()=>{
        const r=run(styleScripts[0].script,options);errorStatus(r);balanced(r);
        assert.equal(r.state.styleCommands.length,1);assert.deepEqual(r.comp._layers.map(l=>l.selected),[true,true]);
    });
}
test('an impossible directory length does not enumerate or write',()=>{
    const r=run(scripts.effect,{registeredEffects:{length:2147483647}});
    errorStatus(r);balanced(r,0);assert.equal(r.state.effectArgs.length,0);
});

test('effect applies matchName once to both selected layers with one undo group', () => {
    const r = run(scripts.effect);
    assert.equal(r.value, 'OK\t2');
    assert.deepEqual(r.comp._layers.map(layer => layer.effects), [
        ['ADBE Gaussian Blur 2'], ['ADBE Gaussian Blur 2'],
    ]);
    balanced(r);
});

for (const [description, registeredEffects] of [
    ['hidden legacy registration', [{matchName: 'ADBE Gaussian Blur 2', displayName: 'Gaussian Blur', category: '_Obsolete'}]],
    ['internal registration', [{matchName: 'ADBE Gaussian Blur 2', displayName: 'Gaussian Blur', category: ''}]],
    ['unregistered/stale identity', [{matchName: 'Unrelated effect', category: 'Vendor'}]],
]) {
    test('effect rejects ' + description + ' before mutation or undo', () => {
        const r = run(scripts.effect, {registeredEffects});
        errorStatus(r);
        assert.match(r.value, /ADBE Gaussian Blur 2/);
        assert.equal(r.state.effectArgs.length, 0);
        balanced(r, 0);
    });
}
for (const category of ['BCC Obsolete', '过时', '_Vendor']) {
    test('effect retains valid visible deprecated/vendor category ' + category, () => {
        const r = run(scripts.effect, {registeredEffects: [{matchName: 'ADBE Gaussian Blur 2', displayName: 'Gaussian Blur', category}]});
        assert.equal(r.value, 'OK\t2');
        balanced(r);
    });
}

for (const registeredEffects of [undefined, null, {}, {length: 'bad'},
    [{matchName: 'ADBE Gaussian Blur 2', displayName: '  ', category: 'Vendor'}]]) {
    test('effect refuses missing/invalid registration metadata without undo or mutation', () => {
        const r = run(scripts.effect, {registeredEffects});
        errorStatus(r); assert.equal(r.state.effectArgs.length, 0); balanced(r, 0);
    });
}
const visibleRow = {matchName:'ADBE Gaussian Blur 2',displayName:'Gaussian Blur',category:'Blur'};
test('a bad registry row cannot disable a healthy plugin, registry size is read once',()=>{
    let reads = 0; const registry = {get length(){return ++reads === 1 ? 2 : 0;},
        get 0(){throw Error('vendor metadata unreadable');}, 1:visibleRow};
    const r=run(scripts.effect,{registeredEffects:registry});
    assert.equal(r.value,'OK\t2'); assert.equal(reads,1); balanced(r);
});
test('an unreadable target never falls back to a matching label',()=>{
    const registeredEffects = [{matchName:visibleRow.matchName,get displayName(){throw Error();}},
        {...visibleRow,matchName:'Different ID'}];
    const r=run(scripts.effect,{registeredEffects}); errorStatus(r); balanced(r,0); assert.deepEqual(r.state.effectArgs,[]);
});
test('identical visible metadata is a harmless duplicate',()=>{
    const r=run(scripts.effect,{registeredEffects:[visibleRow,{...visibleRow}]});
    assert.equal(r.value,'OK\t2');balanced(r);
});
for(const conflict of [{displayName:'Another Blur'},{category:'Third party'}]) {
    test('conflicting visible copies cannot dispatch '+JSON.stringify(conflict),()=>{
        const r=run(scripts.effect,{registeredEffects:[visibleRow,{...visibleRow,...conflict}]});
        errorStatus(r); balanced(r,0); assert.deepEqual(r.state.effectArgs,[]);
    });
}
test('same exact ID first hidden then visible follows native discovery selection', () => {
    const r = run(scripts.effect, {registeredEffects: [
        {matchName: 'ADBE Gaussian Blur 2', displayName: 'Old', category: '_Obsolete'},
        {matchName: 'ADBE Gaussian Blur 2', displayName: 'New', category: 'Vendor'},
    ]});
    assert.equal(r.value, 'OK\t2'); balanced(r);
});
test('ASCII category normalization does not invent a Unicode-whitespace hidden rule', () => {
    const r = run(scripts.effect, {registeredEffects: [
        {matchName: 'ADBE Gaussian Blur 2', displayName: 'Name', category: '\u00a0_Obsolete\u00a0'},
    ]});
    assert.equal(r.value, 'OK\t2');
});

test('effect snapshots selection before applying effects changes it', () => {
    const r = run(scripts.effect, {changeSelection: true});
    assert.equal(r.value, 'OK\t2');
    assert.deepEqual(r.comp._layers.map(layer => layer.effects.length), [1, 1]);
});

test('effect reports partial count and sanitizes host error protocol delimiters', () => {
    const r = run(scripts.effect, {effectError: 2});
    assert.match(r.value, /^PARTIAL\t1\t[^\t\r\n]+$/);
    assert.match(r.value, /cannot add/);
    balanced(r);
});

test('effect stops after a host call with an uncertain result', () => {
    const r = run(scripts.effect, {selection: [true, true, true], effectError: 2});
    assert.match(r.value, /^PARTIAL\t1\t/);
    assert.equal(r.state.effectArgs.length,2);
    assert.deepEqual(r.comp._layers.map(layer => layer.effects.length), [1, 0, 0]);
});
for (const options of [{throwAfterAdd:1},{nullAfterAdd:1}]) {
    test('post-write plugin fault never dispatches another add '+JSON.stringify(options),()=>{
        const r=run(scripts.effect,options);errorStatus(r);balanced(r);
        assert.equal(r.state.effectArgs.length,1);assert.deepEqual(r.comp._layers.map(l=>l.effects.length),[1,0]);
    });
}
test('an incompatible layer is skipped before the call and does not block other layers',()=>{
    const r=run(scripts.effect,{incompatibleLayer:1}); balanced(r); assert.match(r.value,/^PARTIAL\t1\t/);
    assert.deepEqual(r.comp._layers.map(l=>l.effects.length),[0,1]);
});

for (const options of [{incompatibleLayer: 1}, {noEffectGroup: 1}, {nullEffect: 1}]) {
    test('effect rejects an unsupported or null effect result ' + JSON.stringify(options), () => {
        const r = run(scripts.effect, {...options, selection: [true]});
        errorStatus(r);
        balanced(r, options.nullEffect ? 1 : 0);
    });
}

for (const [kind,script] of [['effect',boundEffect],['preset',boundPreset]]) {
    test(kind+' checks composition and complete set of layer IDs before undo',()=>{
        for(const args of [{selection:[true,false,true],compId:94},{selection:[true,true,false]},
                {selection:[true,false,false]},{selection:[false,false,false]}]){
            const r=run(script,args); errorStatus(r); balanced(r,0);
            assert.deepEqual(r.state.effectArgs,[]);assert.deepEqual(r.state.presetSelections,[]);
        }
        const r=run(script,{selection:[true,false,true]}); assert.equal(r.value,'OK\t2');balanced(r);
    });
}
test('locked layers do not open undo or reach the effect factory',()=>{
    const r=run(scripts.effect,{selection:[true],lockedLayer:1}); errorStatus(r); balanced(r,0);
    assert.equal(r.state.effectArgs.length,0);
});
test('mixed compatible and locked layers add exactly once',()=>{
    const r=run(scripts.effect,{lockedLayer:1}); assert.match(r.value,/^PARTIAL\t1\t/); balanced(r);
    assert.deepEqual(r.state.effectArgs,['ADBE Gaussian Blur 2']);
});
test('unexpected effect identity stops the batch rather than retrying',()=>{
    const r=run(scripts.effect,{wrongEffect:1}); errorStatus(r); balanced(r);
    assert.deepEqual(r.state.effectArgs,['ADBE Gaussian Blur 2']);
});
test('silent preset selection redirection cannot fan out to other layers',()=>{
    const r=run(scripts.preset,{selection:[true,false],redirectSelection:true,redirectPreset:true});errorStatus(r);balanced(r);
    assert.deepEqual(r.state.presetSelections,[]);
});

for (const options of [{noComp: true}, {noProject: true}, {selection: [false, false]}]) {
    test('effect validates active composition and selected layers ' + JSON.stringify(options), () => {
        const r = run(scripts.effect, options);
        errorStatus(r);
        balanced(r, 0);
    });
}

test('empty effect matchName causes no mutation', () => {
    const r = run(scripts.effectEmpty);
    errorStatus(r);
    assert.equal(r.state.effectArgs.length, 0);
    balanced(r, 0);
});

test('effect matchName quotes, controls, Chinese and line separators cannot inject code', () => {
    const r = run(scripts.effectHostile);
    assert.equal(r.value, 'OK\t2');
    assert.equal(r.state.effectArgs[0], 'ADBE ";injected=true;//\n\t\x01中文\u2028');
    assert.equal(r.context.injected, false);
});

test('failed undo begin never calls end or applies an effect', () => {
    const r = run(scripts.effect, {beginError: true});
    errorStatus(r);
    assert.equal(r.state.effectArgs.length, 0);
    balanced(r, 0);
});

test('failed undo end preserves the successful layer count', () => {
    const r = run(scripts.effect, {endError: true});
    assert.match(r.value, /^PARTIAL\t2\t/);
    balanced(r);
});

)TESTJS";
    out << R"TESTJS(
test('preset isolates each selection so two layers receive one preset each', () => {
    const r = run(scripts.preset, {selection: [true, false, true], changeSelection: true});
    assert.equal(r.value, 'OK\t2');
    assert.deepEqual(r.comp._layers.map(layer => layer.presets), [
        ["C:\\预设\\O'Brien.ffx"], [], ["C:\\预设\\O'Brien.ffx"],
    ]);
    assert.deepEqual(r.state.presetSelections, [[1], [3]]);
    assert.deepEqual(r.comp._layers.map(layer => layer.selected), [true, false, true]);
    balanced(r);
});

test('preset failure reports partial count and restores original selection', () => {
    const r = run(scripts.preset, {
        selection: [true, true, true, false], presetError: 2, changeSelection: true,
    });
    assert.match(r.value, /^PARTIAL\t1\t[^\t\r\n]+$/);
    assert.deepEqual(r.comp._layers.map(layer => layer.presets.length), [1, 0, 0, 0]);
    assert.deepEqual(r.comp._layers.map(layer => layer.selected), [true, true, true, false]);
    balanced(r);
});

test('a preset that fails after writing never advances or replays',()=>{
    const r=run(scripts.preset,{throwAfterPreset:1});errorStatus(r);balanced(r);
    assert.deepEqual(r.state.presetSelections,[[1]]);
    assert.deepEqual(r.comp._layers.map(l=>l.selected),[true,true]);
});

for (const options of [{fileExists: false}, {selection: [false, false]}, {noComp: true}]) {
    test('preset invalid context or file never applies ' + JSON.stringify(options), () => {
        const r = run(scripts.preset, options);
        errorStatus(r);
        assert.equal(r.state.presetSelections.length, 0);
        balanced(r, 0);
    });
}

const hostilePath = 'C:\\中文\\O\'Brien\\";injected=true;//\n\t\x01\u2028🚀.png';
for (const operation of ['presetHostile', 'captureHostile', 'importHostile']) {
    test(operation + ' preserves the complete Unicode path without executing it', () => {
        const r = run(scripts[operation]);
        assert.match(r.value, /^OK\t[12]$/);
        assert.ok(r.state.files.includes(hostilePath));
        assert.equal(r.context.injected, false);
    });
}

test('PNG capture renders the current comp time to the chosen file', () => {
    const r = run(scripts.capture, {fileExists: false});
    assert.equal(r.value, 'OK\t1');
    assert.deepEqual(r.state.captures, [{time: 3.75, path: 'C:\\截图\\合成.png'}]);
    assert.equal(r.state.imports.length, 0);
});

test('PNG capture refreshes a File object whose exists flag was cached before rendering', () => {
    const r = run(scripts.capture, {fileExists: false, cacheFileExists: true});
    assert.equal(r.value, 'OK\t1');
    assert.equal(r.state.captures.length, 1);
});

test('PNG capture tolerates a short delayed filesystem update', () => {
    const r = run(scripts.capture, {fileExists: false, cacheFileExists: true, captureDelay: 2});
    assert.equal(r.value, 'OK\t1');
    assert.equal(r.state.sleeps.length, 2);
    assert.ok(r.state.sleeps.reduce((total, delay) => total + delay, 0) <= 1000);
});

test('PNG capture bounds retries when no file is created', () => {
    const r = run(scripts.capture, {fileExists: false, cacheFileExists: true, captureNoFile: true});
    errorStatus(r);
    assert.equal(r.state.sleeps.length, 10);
    assert.ok(r.state.sleeps.reduce((total, delay) => total + delay, 0) <= 1000);
});

for (const options of [
    {noComp: true}, {parentExists: false}, {captureError: 'render failed\nblocked'},
    {fileExists: false, captureNoFile: true},
]) {
    test('PNG capture surfaces a context, filesystem or render failure ' + JSON.stringify(options), () => {
        errorStatus(run(scripts.capture, options));
    });
}

test('empty PNG path cannot render', () => {
    const r = run(scripts.captureEmpty);
    errorStatus(r);
    assert.equal(r.state.captures.length, 0);
});

test('image import uses ImportOptions and disables automatic image sequences', () => {
    const r = run(scripts.importImage, {noComp: true});
    assert.equal(r.value, 'OK\t1');
    assert.deepEqual(r.state.imports, [{path: 'C:\\截图\\合成.png', sequence: false}]);
    balanced(r);
});

for (const options of [
    {noProject: true}, {fileExists: false}, {importError: 'import failed\tbad\nimage'}, {nullImport: true},
]) {
    test('image import reports missing context, file or import failure ' + JSON.stringify(options), () => {
        const r = run(scripts.importImage, options);
        errorStatus(r);
        assert.equal(r.state.imports.length, 0);
        assert.equal(r.state.begin, r.state.end);
    });
}

test('empty import path cannot import a file', () => {
    const r = run(scripts.importEmpty);
    errorStatus(r);
    assert.equal(r.state.imports.length, 0);
    balanced(r, 0);
});

if (process.exitCode) {
    console.error('AE script VM tests failed; ' + passed + ' passed');
} else {
    console.log('AE script VM tests passed: ' + passed);
}
)TESTJS";
    if (!out) {
        std::cerr << "Cannot finish writing AE script VM tests\n";
        return 1;
    }
    return 0;
}
