'use strict';
// Pure Node VM / ScriptUI mocks only. Never loads AE, ExternalObject DLLs, or a UI.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const source = fs.readFileSync(path.join(__dirname, '../../installer/XFX 中文控制台.jsx'), 'utf8')
    .replace(/^#target[^\r\n]*/m, '').replace(/\}\)\(this\);\s*$/, '})(__panel);');

function harness(options = {}) {
    let clock = 10000, nextTask = 1;
    const tasks = new Map(), controls = [], objects = [], calls = [], alerts = [], writes = [];
    let theme = 'XFX1\tTHEME\tdark\t202020\tB0B0B0\t146FCB\t444444';
    let update = 'XFX1\tUPDATE\tcurrent\t';
    let failCommand = null, malformedCommand = null, version = 10003;
    let requested = 0;
    const statuses = new Map();
    function graphics(owner) {
        const result = {BrushType: {SOLID_COLOR: 1}, PenType: {SOLID_COLOR: 1},
            newBrush: (...args) => ({brush: args}), newPen: (...args) => ({pen: args})};
        for (const key of ['newPath', 'moveTo', 'lineTo', 'rectPath', 'ellipsePath', 'fillPath', 'strokePath']) result[key] = () => {};
        return new Proxy(result, {set(target, key, value) { writes.push([owner, 'graphics.' + String(key)]); target[key] = value; return true; }});
    }
    class Control {
        constructor(type, parent, bounds, text) {
            this.type = type; this.parent = parent || null; this.children = []; this.events = {};
            this.bounds = bounds || [0, 0, 182, 78]; this.size = [182, 78];
            this.text = text || ''; this.enabled = true; this.visible = true; this.draws = 0;
            this.graphics = graphics(this); this.layout = {layout() {}};
            const proxy = new Proxy(this, {set(target, key, value) {
                if (['text', 'enabled', 'visible', 'bounds'].includes(key)) writes.push([proxy, key]);
                target[key] = value; return true;
            }});
            controls.push(proxy); return proxy;
        }
        add(type, bounds, text) { const child = new Control(type, this, bounds, text); this.children.push(child); return child; }
        addEventListener(name, fn) { (this.events[name] || (this.events[name] = [])).push(fn); }
        notify(name) { if (name === 'onDraw') this.draws++; }
        center() {}
        show() { this.visible = true; if (this.onShow) this.onShow(); }
        update() {}
    }
    class Panel extends Control { constructor() { super('panel'); } }
    function File() { return {exists: true, parent: {parent: {parent: {fsName: '/mock/support'}}}}; }
    function ExternalObject(libraryPath) {
        const object = {libraryPath, version, unloads: 0, execute(command, argument) {
            assert.equal(object.unloads, 0, 'must not execute a released object');
            calls.push({object, command, argument});
            if (failCommand === command) { failCommand = null; throw Error('mock bridge failure'); }
            if (malformedCommand === command) { malformedCommand = null; return 'not a protocol response'; }
            if (command === 'requeststatus') return argument === undefined ? 'XFX1\tREADY\t10003' : (statuses.get(argument) || 'XFX1\tPENDING\t' + argument);
            if (command === 'appearance') return theme;
            if (command === 'updateinfo') return update;
            if (command === 'motion') return 'XFX1\tMOTION\t1';
            if (command === 'cancel') return 'XFX1\tERROR\t' + argument + '\tcancelled\tCancelled';
            requested++; return 'XFX1\tQUEUED\t' + requested;
        }, unload() { object.unloads++; assert.equal(object.unloads, 1, 'release only once'); if (options.unloadThrows) throw Error('mock unload failure'); }};
        objects.push(object); return object;
    }
    class FakeDate extends Date { constructor(...args) { super(...(args.length ? args : [clock])); } }
    const globals = {};
    const context = vm.createContext({console, Date: FakeDate, Panel, File,
        Folder: {startup: {fsName: '/mock/startup'}}, ScriptUI: {newFont: () => ({})},
        ExternalObject, alert: text => alerts.push(text), $: {global: globals, fileName: '/mock/panel.jsx'},
        app: {scheduleTask(code, delay, repeat) {
            assert.equal(repeat, false); const id = nextTask++; tasks.set(id, {code, delay, due: clock + delay}); return id;
        }, cancelTask(id) { tasks.delete(id); }}});
    function open() { const panel = new Panel(); context.__panel = panel; vm.runInContext(source, context); return panel; }
    function runTask(kind) {
        const entry = [...tasks].find(([, task]) => task.code.includes('.' + kind + '('));
        assert.ok(entry, 'missing scheduled ' + kind + ' task');
        const [id, task] = entry; tasks.delete(id); clock = Math.max(clock, task.due); vm.runInContext(task.code, context);
        return task;
    }
    function emit(control, name) { for (const fn of control.events[name] || []) fn({clientX: 2, clientY: 3, keyName: 'Enter'}); }
    return {open, runTask, emit, tasks, controls, objects, calls, alerts, writes, globals,
        clear() { writes.length = 0; calls.length = 0; for (const c of controls) c.draws = 0; },
        advance(ms) { clock += ms; }, setTheme(value) { theme = value; }, setUpdate(value) { update = value; },
        fail(command) { failCommand = command; }, malformed(command) { malformedCommand = command; },
        setVersion(value) { version = value; }, statuses,
        toolbar(panel) { return panel.children[0]; }, button(panel, index = 0) { return panel.children[0].children[index]; },
        updateButton(panel) { return panel.children[2]; }, draws() { return controls.reduce((sum, c) => sum + c.draws, 0); }};
}

const tests = [];
function test(name, fn) { tests.push([name, fn]); }
test('one ExternalObject per panel lifecycle, no idle property writes for unchanged replies', () => {
    const h = harness(), panel = h.open(); h.clear();
    for (let i = 0; i < 4; i++) h.runTask('appearance');
    assert.equal(h.objects.length, 1); assert.equal(h.objects[0].unloads, 0);
    assert.deepEqual(h.writes, []); assert.equal(h.draws(), 0); assert.equal(h.alerts.length, 0);
    panel.onClose(); assert.equal(h.objects[0].unloads, 1);
});
test('idle interval is low frequency and hidden panels perform no bridge calls or writes', () => {
    const h = harness(), panel = h.open(); panel.visible = false; h.clear();
    const task = h.runTask('appearance'); assert.ok(task.delay >= 2000);
    assert.equal(h.calls.length, 0); assert.equal(h.writes.length, 0);
    panel.visible = true; h.clear(); panel.onShow();
    assert.ok(h.calls.some(c => c.command === 'appearance')); assert.ok(h.calls.some(c => c.command === 'updateinfo'));
});
test('hidden parent suppresses polling and activation resumes immediately', () => {
    const h = harness(), panel = h.open(); panel.parent = {visible: false, parent: null}; h.clear();
    h.runTask('appearance'); assert.equal(h.calls.length, 0);
    panel.parent.visible = true; h.clear(); panel.onActivate(); assert.equal(h.calls.length, 2);
});
test('theme changes refresh once including pressed-only changes, identical responses are no-op', () => {
    const h = harness(); h.open(); h.clear();
    h.setTheme('XFX1\tTHEME\tdark\t202020\tB0B0B0\t146FCB\t454545'); h.runTask('appearance');
    assert.ok(h.draws() > 0); assert.equal(h.writes.length, 0);
    h.clear(); h.runTask('appearance'); assert.equal(h.draws(), 0); assert.equal(h.writes.length, 0);
    h.setTheme('XFX1\tTHEME\tlight\tEEEEEE\t111111\t146FCB\tCCCCCC'); h.runTask('appearance');
    assert.equal(h.writes.filter(([, key]) => key.startsWith('graphics.')).length, 3);
});
test('update changes publish only changed properties and same reply writes nothing', () => {
    const h = harness(), panel = h.open(); h.clear();
    h.setUpdate('XFX1\tUPDATE\tavailable\t1.5.72'); h.runTask('appearance');
    assert.equal(h.updateButton(panel).visible, true); assert.equal(h.updateButton(panel).text, '更新至 1.5.72');
    assert.equal(h.writes.filter(([, key]) => key === 'bounds').length, 1);
    h.clear(); h.runTask('appearance'); assert.equal(h.writes.length, 0);
});
test('pending status polls do not redraw unchanged UI, completion still resets controls', () => {
    const h = harness(), panel = h.open(); h.button(panel).onClick(); h.clear();
    for (let i = 0; i < 3; i++) h.runTask('poll');
    assert.equal(h.draws(), 0); assert.equal(h.writes.length, 0); assert.equal(h.objects.length, 1);
    h.statuses.set(1, 'XFX1\tOK\t1\t1\tSaved'); h.runTask('poll');
    assert.equal(h.button(panel).enabled, true); assert.ok(h.draws() > 0);
});
test('dispose cancels every owned task, cancels pending once and releases once', () => {
    const h = harness(), panel = h.open(); h.button(panel).onClick(); panel.onClose(); panel.onClose();
    assert.equal(h.tasks.size, 0); assert.equal(h.calls.filter(c => c.command === 'cancel').length, 1);
    assert.equal(h.objects.length, 1); assert.equal(h.objects[0].unloads, 1);
    assert.equal(Object.keys(h.globals.__XFXConsoleCNPanels.clients).length, 0);
});
test('two instances own independent references and closing one leaves other live', () => {
    const h = harness(), a = h.open(), b = h.open(); assert.equal(h.objects.length, 2);
    a.onClose(); assert.equal(h.objects[0].unloads, 1); assert.equal(h.objects[1].unloads, 0);
    h.clear(); h.runTask('appearance'); assert.ok(h.calls.every(c => c.object === h.objects[1]));
    assert.equal(Object.keys(h.globals.__XFXConsoleCNPanels.clients).length, 1); b.onClose();
});
test('bridge exception releases stale reference and next tick reconnects without retrying action', () => {
    const h = harness(), panel = h.open(); h.fail('screenshot'); h.button(panel).onClick();
    assert.equal(h.calls.filter(c => c.command === 'screenshot').length, 1);
    assert.equal(h.objects[0].unloads, 1); assert.equal(h.objects.length, 1);
    h.runTask('appearance'); assert.equal(h.objects.length, 2); assert.equal(h.objects[1].unloads, 0);
    panel.onClose(); assert.equal(h.objects[1].unloads, 1);
});
test('malformed reply invalidates reference, transient appearance failure keeps panel alive', () => {
    const h = harness(), panel = h.open(); h.malformed('appearance'); h.runTask('appearance');
    assert.equal(h.objects[0].unloads, 1); assert.equal(h.objects.length, 1);
    assert.equal(Object.keys(h.globals.__XFXConsoleCNPanels.clients).length, 1);
    h.runTask('appearance'); assert.equal(h.objects.length, 2); panel.onClose();
});
test('incompatible version is released and initialization disposes without scheduling idle', () => {
    const h = harness(); h.setVersion(9999); h.open();
    assert.equal(h.objects.length, 1); assert.equal(h.objects[0].unloads, 1); assert.equal(h.tasks.size, 0);
    assert.equal(h.alerts.length, 1); assert.equal(Object.keys(h.globals.__XFXConsoleCNPanels.clients).length, 0);
});
test('painting never queries the bridge, even after appearance check interval', () => {
    const h = harness(), panel = h.open(); h.advance(10000); h.clear();
    panel.onDraw(); h.button(panel).onDraw({}); assert.equal(h.calls.length, 0);
});
test('valid unavailable appearance keeps last palette and active submit refreshes without waiting', () => {
    const h = harness(), panel = h.open();
    h.setTheme('XFX1\tERROR\t0\tunavailable\tNot ready'); h.clear(); h.runTask('appearance');
    assert.equal(h.writes.length, 0); assert.equal(h.objects[0].unloads, 0);
    assert.equal(Object.keys(h.globals.__XFXConsoleCNPanels.clients).length, 1);
    h.setTheme('XFX1\tTHEME\tlight\tEEEEEE\t111111\t146FCB\tCCCCCC'); h.clear();
    h.button(panel).onClick();
    assert.equal(h.calls[0].command, 'appearance'); assert.ok(h.writes.some(([, key]) => key === 'graphics.backgroundColor'));
    assert.equal(h.calls.filter(c => c.command === 'screenshot').length, 1); panel.onClose();
});
test('update query failure releases once, next independent tick reconnects and close tolerates unload failure', () => {
    const h = harness({unloadThrows: true}), panel = h.open(); h.fail('updateinfo'); h.runTask('appearance');
    assert.equal(h.objects.length, 1); assert.equal(h.objects[0].unloads, 1);
    h.runTask('appearance'); assert.equal(h.objects.length, 2);
    assert.doesNotThrow(() => {panel.onClose(); panel.onClose();});
    assert.equal(h.objects[1].unloads, 1); assert.equal(h.tasks.size, 0);
});
test('request completion cannot re-enable an update that is still downloading', () => {
    const h = harness(), panel = h.open(); h.setUpdate('XFX1\tUPDATE\tdownloading\t1.5.72'); h.runTask('appearance');
    assert.equal(h.updateButton(panel).enabled, false);
    h.button(panel).onClick(); h.statuses.set(1, 'XFX1\tOK\t1\t1\tSaved'); h.runTask('poll');
    assert.equal(h.button(panel).enabled, true); assert.equal(h.updateButton(panel).enabled, false); panel.onClose();
});
test('accepted update tracks terminal state without locking other toolbar actions', () => {
    const h = harness(), panel = h.open();
    h.setUpdate('XFX1\tUPDATE\tavailable\t1.5.73'); h.runTask('appearance');
    h.updateButton(panel).onClick();
    h.setUpdate('XFX1\tUPDATE\tdownloading\t1.5.73');
    h.statuses.set(1, 'XFX1\tOK\t1\t1\t已开始后台下载'); h.runTask('poll');
    assert.equal(panel.children[1].text, '已开始后台下载');
    assert.equal(h.button(panel).enabled, true); assert.equal(h.updateButton(panel).enabled, false);
    h.setTheme('XFX1\tERROR\t0\tunavailable\tNot ready');
    h.setUpdate('XFX1\tUPDATE\tfailed\t1.5.73'); h.runTask('appearance');
    assert.equal(panel.children[1].text, '下载失败，可重试');
    assert.equal(h.updateButton(panel).text, '重试下载'); assert.equal(h.updateButton(panel).enabled, true);
    h.updateButton(panel).onClick();
    h.setUpdate('XFX1\tUPDATE\tready\t1.5.73');
    h.statuses.set(2, 'XFX1\tOK\t2\t1\t已开始后台下载'); h.runTask('poll');
    assert.equal(panel.children[1].text, '新版已验证，可以安装');
    h.updateButton(panel).onClick();
    h.statuses.set(3, 'XFX1\tOK\t3\t0\t安装器已启动'); h.runTask('poll'); h.runTask('appearance');
    assert.equal(panel.children[1].text, '安装器已启动'); assert.equal(h.alerts.length, 0);
    panel.onClose();
});
let failed = 0;
for (const [name, fn] of tests) {
    try { fn(); console.log('PASS ' + name); }
    catch (error) { failed++; console.error('FAIL ' + name + '\n' + error.stack); }
}
console.log(`${tests.length} tests, ${failed} failures (mock only; no AE / real UI)`);
if (failed) process.exitCode = 1;
