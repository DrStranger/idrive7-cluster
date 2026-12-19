// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: the simpler main page and
// the More page: their rows, an explicit table of when each row shows, Remove patch's second
// press, the More page's visibility, Russian. 2026-12-14, DrStranger: the HUD size slider's
// end on the 800x480 and the F Series HUD. 2026-12-14, DrStranger: the copy of the centre screen's
// rows (On the cluster, Screen copy, Copy in three rows), shown only with a render that has the copy.
// 2026-12-15, DrStranger: CarPlay's Test variant and its hint, For checks' snapshot of the centre
// screen: their rows, focus and visibility, each pick and press, Russian.
// 2026-12-15, DrStranger: Test variant stays gone (a test view left in effect: Update needed, Patch puts
// map back); the copy's fine-tune and crops with a render that
// has it; the HUD's turn arrow; a snapshot during the copy.
// 2026-12-16, DrStranger: why the HUD map is not shown, on the HUD map row and at the end of the map's line, no new row.
// 2026-12-19, DrStranger: the main page a pointer (the map's line, Map settings: Cat Clusters › Map, Patch and the restart
// when needed, the Wi-Fi line, More: Android Auto, drivers, logs); Show on, On the cluster and Hide BMW's turn box at the top
// of the More page; the render's control socket only while the More page shows, the main and Logs pages reading its status
// file, a pick on the More page still saved after Back; Russian.
'use strict';
/**
 * Runs the app's source modules (mgu-app.json, the entry first) against
 * a fake SDK and HMI built from the shipped uiDescription.json, with its two
 * sockets pointed at tools/fakes.js.
 *
 *   node tools/build.js && node tools/test_page.js
 *
 * Covers: the main page's rows in order (the map's line, Map settings: Cat
 * Clusters › Map, Patch, the restart's two rows, the Wi-Fi line, More: Android
 * Auto, drivers, logs), no section headers on it, More the row the
 * controller stops on while nothing needs Patch or a restart; the main page
 * takes no render control socket (its line from the render's status file and
 * patchd), the More page takes it, the Logs page and the main page give it
 * back (once a pick on the More page still waiting for its driver profile's
 * check is shown and saved); the More page's rows in order under unfocusable header rows
 * (General with Show on first, CarPlay, HUD, Android Auto: show, For
 * checks), a child of the main page, and the Logs
 * page a child of the More page; application.xml and uiDescription.json
 * agreeing on every page, row, visibility and focus; the shipped
 * visibility of every row; and an explicit table of the rows each page
 * shows in each state (patched and showing, not patched, the HUD in Show on,
 * Android Auto unfolded, a change waiting for the restart, the restart
 * failed, 2.4 GHz). The map's line in plain words (Cluster map: Working),
 * the render's own words under Details; Patch on the main page only while
 * CarPlay's state asks for it; Patch and Remove patch on the More page only
 * while they can act; Remove patch acting on a second press within 5 s
 * (the first changes its text and sends nothing; after 5 s it is back), the
 * same for Android Auto's, given up while it cannot act; the HUD's rows only
 * while Show on includes the HUD; Android Auto folded, unfolded by its row,
 * gone where Android Auto is not supported; the turn card greyed with its
 * line while a Cat Clusters theme hosts the map. As before: pressing every
 * button sends the render nothing; Android Auto's Status, Zoom and the Hide
 * phone's turn card checkbox; Hide BMW's turn box ticked as the render
 * reports, each press one guide command to the render, greyed and unticked,
 * its label kept, while the cluster renderer holds the box shown; Show on, a
 * drop-down of Cluster, HUD, both and Off, Cluster by default, each pick
 * through the render and patchd, the display turned on first; Off from the
 * cluster and from both, the HUD's rows and the turn box greyed, Off also
 * for a render on neither; the HUD off by default, its size slider and
 * position buttons greyed (a greyed slider turned goes back), the slider a
 * 5 % step a turn, Disabled after errors with the slider and position
 * buttons greyed; with both, why the HUD map is not shown (the render's
 * hud_why) on the HUD map row and at the end of the map's line, the rows
 * shown as before, and the words of before again from a render that does not
 * say; Keep HUD map over BMW's pop-ups, a checkbox under HUD map;
 * Own settings for this driver, greyed while no driver profile is detected,
 * a switch of profile moving the render to that profile's settings; hiding
 * the page closes both sockets; a page opened again reads the render's
 * current state; a pending patch, from the daemon and from its marker; a
 * failed restart on the restart's own lines, CarPlay's line unchanged; the
 * restart press (either page's) restarts once, a greyed button pressed sends
 * nothing; CarPlay Wi-Fi: 5 GHz, and 2.4 GHz with the line on the main page.
 * More opens from the main page and Logs from More; moving between the
 * pages keeps the app shown and its sockets open; the Logs page holds the
 * logs socket while shown; Save logs saves once and lists the archive; the
 * address shows as text and as a QR code, replaced when it changes, a blank
 * one without; back from an overlay on the Logs page, the logs socket opens
 * again; a tile launch after leaving on the Logs page opens none. The
 * display language, from HMIContext: a change writes the rows of all pages
 * again in its words, English for a word it lacks, Russian as in
 * locales/ru.json, and English again after. The copy of the centre screen:
 * none of its rows with a render without it; with one, On the cluster on
 * the main page (gone while Show on leaves the cluster out), Screen copy
 * (experimental) on the More page and Copy under For checks (the render's
 * words in three rows of about 70, all of them); a pick and
 * each press one command to the render and none to patchd; the main page's
 * line with the copy on the cluster and during a test, the choice greyed then.
 * With a render that has the copy's fine-tune: the crops Map only (auto),
 * Map with Google's cards and Whole screen in turn; the fine-tune's line
 * and Larger, Smaller, Higher, Lower and Reset under Crop only while the
 * copy is chosen, each press one command to the render alone, greyed at
 * the render's ends, Reset greyed with nothing to reset.
 * CarPlay's Test variant stays gone: no row for it on any page; a test
 * view (wide, classic) a test build left in effect reads Update needed and
 * the main page's Patch sends view map, one press back; with map saved
 * Patch sends no view. The
 * snapshot of the centre screen under For checks: none with a render
 * without it; with one, the button, its note and its line (a second row
 * only while needed), each press one snapshot command to the render alone,
 * the line through waiting, ok and failed, during the copy taken with the
 * copy paused. The HUD's turn arrow: with a render that draws it, its
 * checkbox and line among the HUD's rows (gone while Show on leaves the HUD
 * out), ticked as the render says, each press one command to the render
 * alone, the line as the render says it.
 */
const assert = require('assert');
const EventEmitter = require('events');
const fs = require('fs');
const net = require('net');
const path = require('path');
const { FakeRender, FakePatch, FakeLogs, RENDER_PAGE, RENDER_FPS } = require('./fakes.js');
const { RENDER_PATH, PATCH_PATH, PENDING_PATH, STATUS_PATH, SIZE, HUD_SIZE_STEPS } = require('../src/waze_cluster_control.js');
const { LOGS_PATH } = require('../src/logs_control.js');
const { RHMI_TEXTS } = require('./gen_locales.js');

const MANIFEST = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'mgu-app.json'), 'utf8'));
const PKG = path.join(__dirname, '..', MANIFEST.tree);
const UI_DIR = path.join(PKG, 'rhmiData', 'uiDescriptions', 'ID7');
const UI = JSON.parse(fs.readFileSync(path.join(UI_DIR, 'uiDescription.json'), 'utf8'));
const XML = fs.readFileSync(path.join(UI_DIR, 'application.xml'), 'utf8');
const APP_JSON = JSON.parse(fs.readFileSync(path.join(PKG, 'rhmiData', 'application.json'), 'utf8'));

/* short: macOS limits a socket path to 104 bytes */
const RSOCK = `/tmp/woc-pr-${process.pid}.sock`;
const PSOCK = `/tmp/woc-pp-${process.pid}.sock`;
const PENDING = `/tmp/woc-ppend-${process.pid}.json`;
const LSOCK = `/tmp/woc-pl-${process.pid}.sock`;
const SFILE = `/tmp/woc-pstatus-${process.pid}.json`;
const SOCKETS = { [RENDER_PATH]: RSOCK, [PATCH_PATH]: PSOCK, [LOGS_PATH]: LSOCK };
const realConnect = net.connect;
const exit = process.exit.bind(process);
net.connect = (p, ...rest) => realConnect.call(net, SOCKETS[p] || p, ...rest);
const realRead = fs.readFileSync;
fs.readFileSync = (p, ...rest) => realRead.call(fs, p === PENDING_PATH ? PENDING : p, ...rest);
/* the render's status file, as the main and Logs pages read it */
const realStat = fs.stat, realReadFile = fs.readFile;
fs.stat = (p, ...rest) => realStat.call(fs, p === STATUS_PATH ? SFILE : p, ...rest);
fs.readFile = (p, ...rest) => realReadFile.call(fs, p === STATUS_PATH ? SFILE : p, ...rest);

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
function until(what, check) {
    const deadline = Date.now() + 2000;
    return new Promise((resolve, reject) => {
        const poll = () => {
            if (check()) resolve();
            else if (Date.now() > deadline) reject(new Error(`timed out waiting for ${what}`));
            else setTimeout(poll, 10);
        };
        poll();
    });
}

/* the pages, by container id */
const MAIN = '1', MORE = '3', LOGS = '2';
const STATES = { [MAIN]: 'ST_OnlineApps_WazeCluster', [MORE]: 'ST_OnlineApps_WazeClusterMore', [LOGS]: 'ST_OnlineApps_WazeClusterLogs' };
/* The More page's HUD rows and Android Auto's */
const HUD_ROWS = ['wocHeadHud', 'wocHud', 'wocHudKeep', 'wocHudSize', 'wocHudPos', 'wocHudLeft', 'wocHudRight', 'wocHudUp', 'wocHudDown', 'wocHudCentre'];
const AA_ROWS = ['wocHeadAa', 'wocAaStatus', 'wocAaZoom', 'wocAaZoomOut', 'wocAaZoomIn', 'wocAaCard'];
/* Every row that comes and goes, and when; every other row stays on its page in every state */
const CONDITIONAL = {
    wocFix: 'CarPlay\'s state asks for Patch (canFix)',
    wocRestart: 'a change waits for the next head-unit start, or a restart was asked for',
    wocRestartStatus: 'the restart has something to say',
    wocWifiHint: 'CarPlay runs over 2.4 GHz Wi-Fi',
    wocTurnCardHint: 'a cluster setting keeps the turn card empty, or a Cat Clusters theme hosts the map',
    wocProfileStatus: 'the driver profile cannot be read while a driver has own settings',
    wocEnable: 'CarPlay\'s Patch can act (canEnable)',
    wocDisable: 'CarPlay\'s Remove patch can act (canDisable)',
    wocWifi: 'patchd knows CarPlay\'s Wi-Fi band',
    wocRestart2: 'as wocRestart',
    wocRestartStatus2: 'as wocRestartStatus',
    wocAaMore: 'Android Auto is neither not supported nor built in, or a patch of ours is left to remove (aaOffered)',
    wocAaEnable: 'Android Auto unfolded and its Patch can act',
    wocAaDisable: 'Android Auto unfolded and its Remove patch can act',
    wocMirror: 'the render has the copy of the centre screen and Show on includes the cluster'
};
/* The copy of the centre screen's rows on the More page, shown only while the render has the copy */
const MIRROR_ROWS = ['wocHeadMirror', 'wocMirrorStatus', 'wocMirrorCrop', 'wocMirrorFps', 'wocMirrorTest'];
/* and Copy under For checks, the render's words about the copy in three rows */
const MIRROR_DETAIL = ['wocMirrorDetail', 'wocMirrorDetail2', 'wocMirrorDetail3'];
MIRROR_ROWS.concat(MIRROR_DETAIL).forEach((n) => { CONDITIONAL[n] = 'the render has the copy of the centre screen'; });
/* the copy's fine-tune under Crop; the snapshot's rows under For checks; the HUD's turn arrow among the HUD's rows */
const MIRROR_TUNE = ['wocMirrorTune', 'wocMirrorLarger', 'wocMirrorSmaller', 'wocMirrorHigher', 'wocMirrorLower', 'wocMirrorReset'];
const SNAPSHOT_ROWS = ['wocSnapshot', 'wocSnapshotNote', 'wocSnapshotStatus'];
const SNAPSHOT_MORE = ['wocSnapshotStatus2', 'wocSnapshotStatus3'];
const HUD_TURN = ['wocHudTurn', 'wocHudTurnStatus'];
MIRROR_TUNE.forEach((n) => { CONDITIONAL[n] = 'the copy is chosen or tested with a render that has the fine-tune'; });
HUD_TURN.forEach((n) => { CONDITIONAL[n] = 'Show on includes the HUD and the render draws the HUD\'s turn arrow'; });
SNAPSHOT_ROWS.forEach((n) => { CONDITIONAL[n] = 'the render takes the snapshot of the centre screen'; });
SNAPSHOT_MORE.forEach((n) => { CONDITIONAL[n] = 'the render takes the snapshot and its line needs the row'; });
HUD_ROWS.forEach((n) => { CONDITIONAL[n] = 'Show on includes the HUD'; });
AA_ROWS.forEach((n) => { CONDITIONAL[n] = 'Android Auto unfolded (and offered)'; });

/* ---- fake HMI, from the shipped uiDescription ----------------------------- */

class FakeComponent extends EventEmitter {
    constructor(id, desc) {
        super();
        this.id = Number(id);
        this.desc = desc;
        this.text = null;
        this.cells = {};
        this.enabled = null;
        this.visible = (desc && desc.properties && desc.properties.Visible) ? desc.properties.Visible.value === 1 : null;
        this.enabledSeen = new Set();
        this.ticks = [];
        const type = desc && desc.type;
        if (type === 'label') {
            this.setEnabled = undefined;   /* the HMI greys no label */
        }
        /* the oap-sdk's DropDown and Slider: no setEnabled or setVisible, only
         * setProperty; the HMI moves their value itself, the SDK writing it */
        if (type === 'dropDownMenu' || type === 'slider') {
            this.setEnabled = this.setVisible = undefined;
        }
        if (type === 'dropDownMenu') {
            this.on('action', ({ row }) => { this.cells.SelectedItem = row; });
        }
        if (type === 'slider') {
            this._step = 0;
            this.on('action', ({ subType }) => this.setStepValue(this.cells['0:Value'] + (subType === 4 ? 1 : -1)));
        }
    }
    getId() { return this.id; }
    setValue(...args) {
        const [row, cell, value] = args.length === 3 ? [null, ...args] : args;
        this.cells[row == null ? cell : `${row}:${cell}`] = value;
        if (cell === 'eParam_RowSelected') {
            this.selected = value;
            this.ticks.push(value);
        } else if (this.desc.type !== 'dropDownMenu' && (this.desc.type !== 'slider' || cell === 'TextDescription')) {
            this.text = value;
        }
        return Promise.resolve();
    }
    /* the SDK's Slider: held between its ends, 'changed' when it moves */
    setStepValue(v) {
        const row = this.desc.rows[0];
        const value = Math.max(row.MinValue.value, Math.min(row.MaxValue.value, v));
        if (value !== this._step) {
            this._step = value;
            this.emit('changed', value);
        }
        return this.setValue(0, 'Value', value, 'SInt');
    }
    setProperty(name, value, type) {
        assert(['Enabled', 'Visible'].includes(name) && type === 'UInt', `setProperty ${name} ${type}`);
        if (name === 'Visible') {
            this.visible = value === 1;
            shownOrHidden.add(this.desc.name);
        } else {
            this.enabled = value === 1;
            this.enabledSeen.add(this.enabled);
        }
        return Promise.resolve();
    }
    /* A drop-down as it shows: its header and its chosen item. */
    shown() {
        return `${this.cells.HeaderText}: ${this.cells[`${this.cells.SelectedItem}:ItemText`]}`;
    }
    /* A press, as the HMI makes it: a checkbox ticks or unticks itself first. */
    press() {
        if (this.desc.type === 'checkBox') {
            this.selected = !this.selected;
            this.ticks.push(this.selected);
        }
        this.emit('action');
    }
    /* An item of the drop-down picked; the slider turned a step (Increase 4, Decrease 5). */
    pick(row) { this.emit('action', { row }); }
    turn(dir) { this.emit('action', { row: 0, subType: dir > 0 ? 4 : 5 }); }
    setEnabled(enabled) { this.enabled = enabled; this.enabledSeen.add(enabled); return Promise.resolve(); }
    setVisible(visible) { this.visible = visible; shownOrHidden.add(this.desc.name); return Promise.resolve(); }
    updateResources() { return Promise.resolve(); }
}

const shownOrHidden = new Set();
const byName = {};
Object.entries(UI.containers).forEach(([cid, cont]) => {
    byName[cont.name] = new FakeComponent(cid, cont);
    Object.entries(cont.components).forEach(([id, desc]) => {
        byName[desc.name] = new FakeComponent(id, desc);
    });
});
const rhmi = new EventEmitter();
rhmi.getByName = (name) => byName[name] || null;
rhmi.mapEntryState = () => Promise.resolve();
rhmi.openEntryState = () => Promise.resolve();
rhmi.opened = [];
rhmi.openState = (name) => { rhmi.opened.push(name); return Promise.resolve(); };
rhmi.flush = () => Promise.resolve();
rhmi.handles = new Set();
rhmi.getResourceBundle = () => ({
    createResourceHandles: (files) => { files.forEach((f) => rhmi.handles.add(f)); return Promise.resolve(); },
    destroyResourceHandles: (files) => { files.forEach((f) => rhmi.handles.delete(f)); return Promise.resolve(); }
});

/* ---- fake SDK ----------------------------------------------------------------- */

const logs = [];
let inactiveReports = 0;
const tileCalls = [];                   // the app's calls on its tile
const logger = {};
['error', 'warn', 'info', 'verbose', 'debug'].forEach((level) => {
    logger[level] = (msg) => logs.push(`${level}: ${msg}`);
});

class OnlineApp extends EventEmitter {
    constructor() {
        super();
        this._packageJson = JSON.parse(fs.readFileSync(path.join(PKG, 'package.json'), 'utf8'));
        this.appDescription = APP_JSON;
        this.rhmiApplication = rhmi;
        this.startReason = 'ENTRY_POINT';
        OnlineApp.instance = this;
        this._initialized = false;
        this._appStatusService = null;
        const description = APP_JSON.application.entryPoints[0];
        const call = (name) => (v) => { tileCalls.push(v === undefined ? name : `${name} ${v}`); return Promise.resolve(); };
        this._entryPoints = [{
            entryPoint: { setText: call('text'), setIcon: call('icon') },
            getDescription: () => description,
            init: call('init'),
            setAvailability: call('availability')
        }];
    }
    start() { setImmediate(() => this.emit('initialized')); return Promise.resolve(); }
    getAppId() { return 'robertn_waze_cluster'; }
    getEntryPoints() { return this._entryPoints; }
    getLastExecutedEntryPointUuid() { return null; }
    initialized() { this._initialized = true; this._appStatusService = {}; return Promise.resolve(); }
    registerActive() { return Promise.resolve(); }
    registerInactive() { inactiveReports++; return Promise.resolve(); }
    registerHmiVisible() { return Promise.resolve(); }
    unregisterHmiVisible() { return Promise.resolve(); }
    destroyBundles() { return Promise.resolve(); }
}

/* HMIContext: its display language, English at first; displayLanguage(v) is a change.
 * SessionManager: the driver profile in effect, sessionUser ('' while none), read in sessionMs. */
const hmiContexts = [];
let displayLanguage = null;
let sessionUser = '';
let sessionMs = 0;
const GUEST = 'de.bmw.infotainment.personalization.UserAccountManager.guest';
const someipBuilders = {
    buildTypedProxy: (iface, instance) => Promise.resolve(iface === 'de.bmw.infotainment.personalization.SessionManager' ? {
        init: () => Promise.resolve(),
        waitUntilAvailable: () => Promise.resolve(),
        currentUserAccountReference: { getValue: () => sessionMs ? sleep(sessionMs).then(() => sessionUser) : Promise.resolve(sessionUser) }
    } : {
        init: () => Promise.resolve(),
        waitUntilAvailable: () => Promise.resolve(),
        currentDisplayLanguage: {
            subscribe: (cb) => { displayLanguage = cb; hmiContexts.push(`${iface} ${instance}`); return Promise.resolve(); },
            getValue: () => Promise.resolve('ENGLISCH__UK')
        }
    })
};

const FAKE_MODULES = {
    'oap-sdk/src/core/OnlineApp.js': OnlineApp,
    'oap-sdk/src/someip/someipBuilders': someipBuilders,
    'oap-sdk/src/logging/logging': { getSDKLogger: () => logger }
};

/* Loads the app's entry module (mgu-app.json's first) with the SDK's names
 * answered by the fakes, as the unit's link of the source package would. */
function runSource() {
    const Module = require('module');
    const load = Module._load;
    Module._load = function (request, parent, isMain) {
        return FAKE_MODULES[request] || load.call(this, request, parent, isMain);
    };
    require(path.join(__dirname, '..', MANIFEST.modules[0]));
}

/* ---- the pages as shipped ----------------------------------------------------- */

/* application.xml's components of a container, in order: [id, type, widget, visible, focus] */
const xmlRows = (cid) => [...XML.split('<container id="').find((c) => c.startsWith(`${cid}"`))
    .matchAll(/<component id="(\d+)" type="(\w+)"(?: widget="(\w+)")?>\s*<property id="2" value="(\d)"\/>(?:\s*<property id="3" value="(\d)"\/>)?/g)]
    .map((m) => ({ id: m[1], type: m[2], widget: m[3], visible: Number(m[4]), focus: m[5] === undefined ? undefined : Number(m[5]) }));
const desc = (cid, id) => UI.containers[cid].components[id];
/* the rows' names of a page, in order, title first */
const pageNames = (cid) => xmlRows(cid).map((r) => desc(cid, r.id).name);
/* the rows a page shows now, in order (no title) */
const shownRows = (cid) => xmlRows(cid).filter((r) => r.type !== 'title').map((r) => desc(cid, r.id).name).filter((n) => byName[n].visible === true);

function checkShipped() {
    /* application.xml orders the rows; uiDescription holds them by id */
    const shipped = (d) => (d.type === 'title' ? '' : d.type === 'dropDownMenu' ? ` ${d.cells.HeaderText.value}: ${d.rows[d.cells.SelectedItem.value].ItemText.value}`
        : d.type === 'slider' ? ` ${d.rows[0].TextDescription.value}` : ` ${d.rows[0].Text.value}`);
    const listed = (cid) => xmlRows(cid).map((r) => `${desc(cid, r.id).name}${shipped(desc(cid, r.id))}`);
    assert.deepStrictEqual(Object.keys(UI.containers).sort(), [MAIN, LOGS, MORE].sort(), 'three pages');
    Object.keys(STATES).forEach((cid) => assert.strictEqual(UI.containers[cid].name, STATES[cid]));
    assert.deepStrictEqual(listed(MAIN), ['wocTitle', 'wocMap Cluster map: Connecting…', 'wocPointer Map settings: Cat Clusters › Map',
        'wocFix Patch', 'wocRestart Restart head unit', 'wocRestartStatus ', 'wocWifiHint ', 'wocMore More: Android Auto, drivers, logs'],
    'the main page: the map\'s line, where its settings are, Patch, the restart, the Wi-Fi line, More');
    assert.deepStrictEqual(listed(MORE), ['wocMoreTitle',
        'wocHeadGeneral General', 'wocShowOn Show on: Cluster', "wocMirror On the cluster: Phone's map", "wocGuide Hide BMW's turn box",
        'wocTurnCard Turn card: —', 'wocTurnCardShow Show an example', 'wocTurnCardHint ',
        'wocProfile Own settings for this driver', 'wocProfileStatus ',
        'wocHeadMirror Screen copy (experimental)', 'wocMirrorStatus Screen copy: —', 'wocMirrorCrop Crop: —',
        'wocMirrorTune Scale: —, shift: —', 'wocMirrorLarger Larger', 'wocMirrorSmaller Smaller', 'wocMirrorHigher Higher', 'wocMirrorLower Lower',
        'wocMirrorReset Reset', 'wocMirrorFps Frame rate: —', 'wocMirrorTest Test without CarPlay (15 min)',
        'wocHeadCarPlay CarPlay', 'wocStatus Status: Connecting…',
        'wocEnable Patch', 'wocDisable Remove patch', 'wocWifi ',
        'wocRestart2 Restart head unit', 'wocRestartStatus2 ',
        'wocHeadHud HUD (experimental)', 'wocHud HUD map: —', "wocHudKeep Keep HUD map over BMW's pop-ups",
        'wocHudTurn Turn arrow on the HUD', 'wocHudTurnStatus HUD arrow: —', 'wocHudSize Size: —',
        'wocHudPos Position: —', 'wocHudLeft Move left', 'wocHudRight Move right', 'wocHudUp Move up', 'wocHudDown Move down', 'wocHudCentre Centre',
        'wocAaMore Android Auto: show', 'wocHeadAa Android Auto', 'wocAaStatus Status: Connecting…', 'wocAaEnable Patch', 'wocAaDisable Remove patch',
        'wocAaZoom Zoom: —', 'wocAaZoomOut Zoom out', 'wocAaZoomIn Zoom in', "wocAaCard Hide phone's turn card",
        'wocHeadChecks For checks', 'wocMapDetail Details: —', 'wocMirrorDetail Copy: —', 'wocMirrorDetail2 ', 'wocMirrorDetail3 ',
        'wocSnapshot Snapshot of the centre screen', 'wocSnapshotNote ', 'wocSnapshotStatus Snapshot: —', 'wocSnapshotStatus2 ', 'wocSnapshotStatus3 ',
        'wocLogs Logs'],
    'the More page: General (Show on, On the cluster, the turn box first), Screen copy, CarPlay, HUD, Android Auto, For checks');
    assert.deepStrictEqual(pageNames(LOGS), ['wocLogsTitle', 'wocCapture', 'wocCaptureStatus',
        'wocLogsSave', 'wocLogsStatus', 'wocLogsQr', 'wocLogsUrl', 'wocLogsRow1', 'wocLogsRow2', 'wocLogsRow3', 'wocLogsRow4', 'wocLogsRow5']);
    assert.deepStrictEqual(xmlRows(LOGS).slice(1, 5).map((r) => desc(LOGS, r.id).rows[0].Text.value),
        ['Start capture', 'Capture: Unavailable', 'Save logs', 'Saved logs: Connecting…']);
    /* both files agree on every page: the same rows, each shown and focused alike */
    Object.keys(STATES).forEach((cid) => {
        const rows = xmlRows(cid);
        assert.deepStrictEqual(rows.map((r) => `${r.id} ${r.type}`).sort(),
            Object.entries(UI.containers[cid].components).map(([id, d]) => `${id} ${d.type}`).sort(), `${STATES[cid]}: the same rows in both files`);
        rows.forEach((r) => {
            const d = desc(cid, r.id);
            assert.strictEqual(r.visible, d.properties.Visible.value, `${d.name}: shown alike in both files`);
            assert.strictEqual(r.focus, d.properties.Focusable ? d.properties.Focusable.value : undefined, `${d.name}: focus alike in both files`);
        });
        assert.strictEqual(rows[0].type, 'title', `${STATES[cid]}: its title first`);
    });
    const ids = [].concat(...Object.values(UI.containers).map((c) => Object.keys(c.components)));
    assert.strictEqual(new Set(ids).size, ids.length, 'every component id once');
    /* the pages' parents: More under the main page, Logs under More */
    assert.deepStrictEqual(UI.containers[MORE].properties.ParentState, { value: 1, type: 'UInt' }, 'the More page is a child of the main page');
    assert.deepStrictEqual(UI.containers[LOGS].properties.ParentState, { value: 3, type: 'UInt' }, 'the Logs page is a child of the More page');
    assert(!UI.containers[MAIN].properties, 'the main page has no parent');
    assert(/<container id="3" type="state" widget="LT_State_Wide">\s*<property id="9" value="1"\/>/.test(XML), 'application.xml: More under the main page');
    assert(/<container id="2" type="state" widget="LT_State_Wide">\s*<property id="9" value="3"\/>/.test(XML), 'application.xml: Logs under More');
    assert(XML.indexOf('<container id="3"') < XML.indexOf('<container id="2"'), 'application.xml: each parent before its child');
    /* the titles: string ids the HMI shows itself, with their texts */
    assert.deepStrictEqual([MAIN, MORE, LOGS].map((cid) => desc(cid, xmlRows(cid)[0].id).rows[0].Text),
        ['SID_WOC_TITLE', 'SID_WOC_MORE', 'SID_WOC_LOGS'].map((value) => ({ value, type: 'StringId' })));
    assert.strictEqual(RHMI_TEXTS.SID_WOC_MORE, 'Maps on cluster: more', 'the More page\'s title');
    /* widgets and focus */
    const widget = {}, focus = {};
    Object.keys(STATES).forEach((cid) => xmlRows(cid).forEach((r) => { widget[desc(cid, r.id).name] = r.widget; focus[desc(cid, r.id).name] = r.focus; }));
    const HEADERS = ['wocHeadGeneral', 'wocHeadMirror', 'wocHeadCarPlay', 'wocHeadHud', 'wocHeadAa', 'wocHeadChecks'];
    assert.deepStrictEqual(HEADERS.map((n) => [widget[n], focus[n]]), Array(HEADERS.length).fill(['LT_Label_Header_1Row', 0]),
        'the More page\'s section headers: header rows the controller passes over');
    assert(!pageNames(MAIN).some((n) => widget[n] === 'LT_Label_Header_1Row'), 'no section header on the main page');
    assert.deepStrictEqual(pageNames(MAIN).filter((n) => focus[n] === 3), ['wocFix', 'wocRestart', 'wocMore'],
        'the main page\'s stops: Patch and the restart while they show, More');
    assert.deepStrictEqual(pageNames(MORE).filter((n) => focus[n] === 3).slice(0, 3), ['wocShowOn', 'wocMirror', 'wocGuide'],
        'the More page\'s stops: Show on first');
    assert.strictEqual(focus.wocMap, 0, 'the map\'s line takes no focus');
    assert.deepStrictEqual([widget.wocPointer, focus.wocPointer], ['LT_Label_1Row', 0], 'where the settings are: a line, no stop');
    assert(![MAIN, MORE].some((cid) => pageNames(cid).some((n) => /^wocRow|^wocSetup|^wocCapture|^wocLogsRow/.test(n))),
        'no log rows, setup line or capture on the main and More pages');
    assert.deepStrictEqual(['wocAaCard', 'wocGuide', 'wocProfile', 'wocHudKeep', 'wocHudTurn'].map((n) => widget[n]), Array(5).fill('LT_CheckBox_1Row'),
        'the on/off settings are checkboxes');
    assert.deepStrictEqual([widget.wocShowOn, widget.wocMirror, widget.wocHudSize],
        ['LT_DropDownMenu_1Row_2Col3070', 'LT_DropDownMenu_1Row_2Col3070', 'LT_Slider_LeftJustified_Fill_Steps'],
        'where the map shows: a drop-down of four; what the cluster shows: a drop-down of two; the HUD\'s size: a slider');
    assert.deepStrictEqual(desc(MORE, '62').rows.map((r) => r.ItemText.value), ['Cluster', 'HUD (experimental)', 'Cluster and HUD (experimental)', 'Off']);
    assert.deepStrictEqual(desc(MORE, '72').rows.map((r) => r.ItemText.value), ["Phone's map", 'Copy of the CarPlay screen']);
    /* CarPlay's Test variant and its hint stay gone: no row, no id of theirs (42, 43, 44) in either file, no word of theirs */
    const names = [].concat(...Object.values(UI.containers).map((c) => Object.values(c.components).map((d) => d.name)));
    assert(!names.some((n) => /^wocView/.test(n)), 'no Test variant row');
    assert(!['42', '43', '44'].some((id) => Object.values(UI.containers).some((c) => id in c.components)) &&
        !/<component id="4[234]"/.test(XML), 'their ids in neither file');
    assert(!/Test variant|As now|Wide map area|As in older versions|CarPlay restarts/.test(JSON.stringify(UI)), 'none of their words');
    assert.deepStrictEqual(SNAPSHOT_ROWS.concat(SNAPSHOT_MORE).map((n) => [widget[n], focus[n]]),
        [['LT_Button_1Row', 3]].concat(Array(4).fill(['LT_Label_1Row', 0])), 'the snapshot\'s button a stop, its note and line not');
    assert.deepStrictEqual(MIRROR_TUNE.map((n) => [widget[n], focus[n]]), [['LT_Label_1Row', 0]].concat(Array(5).fill(['LT_Button_1Row', 3])),
        'the fine-tune\'s line no stop, its buttons stops');
    assert.deepStrictEqual(HUD_TURN.map((n) => [widget[n], focus[n]]), [['LT_CheckBox_1Row', 3], ['LT_Label_1Row', 0]],
        'the HUD arrow\'s checkbox a stop, its line not');
    assert.deepStrictEqual(MIRROR_ROWS.concat(MIRROR_DETAIL).map((n) => focus[n]), [0, 0, 3, 3, 3, 0, 0, 0],
        'the copy\'s header and lines take no focus, its buttons do');
    assert.deepStrictEqual(['MinValue', 'MaxValue', 'NumberOfSteps'].map((k) => desc(MORE, '52').rows[0][k].value), [0, HUD_SIZE_STEPS, HUD_SIZE_STEPS],
        'the slider: one step for each 5 %');
    assert(/<component id="83" type="label" widget="LT_Label_1Graphic_Scalable">/.test(XML), 'the QR code is a graphic');
    assert.strictEqual(APP_JSON.application.entryPoints.length, 1);
    /* every info row reads "Name: Value" */
    [MAIN, MORE].forEach((cid) => xmlRows(cid).map((r) => desc(cid, r.id))
        .filter((d) => d.type === 'label' && !/^wocHead/.test(d.name) && !(d.name in CONDITIONAL && d.rows[0].Text.value === ''))
        .forEach((d) => assert(/^[A-Z][A-Za-z ]+: [A-Z—]/.test(d.rows[0].Text.value), `${d.name}: Name: Value`)));
    /* shipped visibility: every row that comes and goes ships hidden, but More and Android Auto's row */
    const hidden = [].concat(...[MAIN, MORE, LOGS].map((cid) => xmlRows(cid).filter((r) => r.visible === 0).map((r) => desc(cid, r.id).name)));
    assert.deepStrictEqual(hidden.sort(), Object.keys(CONDITIONAL).filter((n) => n !== 'wocAaMore').sort(),
        'shipped hidden: exactly the rows that come and go, but Android Auto: show');
    console.log('ok   the main page: the map\'s line, Map settings: Cat Clusters › Map, Patch, the restart\'s rows, the Wi-Fi line, More ' +
        '(the stop); no headers, no log rows');
    console.log('ok   the More page: General (Show on first, On the cluster, the turn box), CarPlay, HUD, Android Auto and For checks ' +
        'under unfocusable headers, a child of the main page; ' +
        'the Logs page a child of More; application.xml and uiDescription agree on every row, visibility and focus');
}

/* ---- scenario ----------------------------------------------------------------- */

async function main() {
    checkShipped();
    /* The rows each page shows, by state: the explicit visibility table */
    const MAIN_ALWAYS = ['wocMap', 'wocPointer'];
    const table = (what, main, more) => {
        assert.deepStrictEqual(shownRows(MAIN), main, `${what}: the main page shows`);
        assert.deepStrictEqual(shownRows(MORE), more, `${what}: the More page shows`);
    };
    const GENERAL = ['wocHeadGeneral', 'wocShowOn', 'wocGuide', 'wocTurnCard', 'wocTurnCardShow', 'wocProfile'];
    /* with the copy's choice, under Show on */
    const GENERAL_COPY = ['wocHeadGeneral', 'wocShowOn', 'wocMirror', 'wocGuide', 'wocTurnCard', 'wocTurnCardShow', 'wocProfile'];
    const CHECKS = ['wocHeadChecks', 'wocMapDetail', 'wocLogs'];

    const render = new FakeRender(RSOCK);
    let patch = new FakePatch(PSOCK);
    await render.listen();
    await patch.listen();
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.useStatusFile(SFILE);
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');

    try {
        process.exit = (code) => { throw new Error(`process.exit(${code})`); };
        runSource();
        OnlineApp.instance._profiles._pollMs = 20;
        OnlineApp.instance._control._statusReadMs = 30;
        const status = byName.wocStatus;
        await until('page shows the map', () => byName.wocMap.text === 'Cluster map: Working' &&
            byName.wocMapDetail.text === `Details: Showing ${RENDER_PAGE} — ${RENDER_FPS}` && status.text === 'Status: Patched');
        assert(!logs.some((l) => /^error/.test(l)), logs.filter((l) => /^error/.test(l)).join('\n'));
        const bound = logs.filter((l) => l.startsWith('info: BIND OK: ')).map((l) => l.split(' ')[3]).sort();
        assert.deepStrictEqual(bound, ['wocAaCard', 'wocAaDisable', 'wocAaEnable', 'wocAaMore', 'wocAaZoomIn', 'wocAaZoomOut', 'wocCapture',
            'wocDisable', 'wocEnable', 'wocFix', 'wocGuide', 'wocHudCentre', 'wocHudDown', 'wocHudKeep', 'wocHudLeft', 'wocHudRight', 'wocHudTurn',
            'wocHudUp', 'wocLogs', 'wocLogsSave', 'wocMirrorCrop', 'wocMirrorFps', 'wocMirrorHigher', 'wocMirrorLarger', 'wocMirrorLower',
            'wocMirrorReset', 'wocMirrorSmaller', 'wocMirrorTest', 'wocMore', 'wocProfile', 'wocRestart', 'wocRestart2',
            'wocSnapshot', 'wocTurnCard', 'wocTurnCardShow'],
        'bound buttons and checkboxes');
        assert.strictEqual(byName.wocRestart.visible, false, 'restart button hidden while the map shows');
        assert.strictEqual(rhmi.handles.size, 0, 'no QR PNG generated before the Logs page opens');
        assert(!Object.keys(require.cache).some((k) => /\/src\/qr\.js$/.test(k)), 'qr.js not loaded before the Logs page opens');
        table('patched, the map showing', MAIN_ALWAYS.concat(['wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocAaMore'], CHECKS));
        assert.strictEqual(byName.wocPointer.text, 'Map settings: Cat Clusters \u203a Map', 'where the map\'s settings are');
        assert.strictEqual(byName.wocMore.text, 'More: Android Auto, drivers, logs');
        assert.strictEqual(render.connections, 0, 'the main page: no connection to the render\'s control socket');
        assert.strictEqual(patch._clients.size, 1, 'patchd\'s');
        console.log('ok   a page opened while the map is up: Cluster map: Working (from the render\'s status file and patchd, no render ' +
            'control socket), the render\'s own words under Details; the main page one stop (More), Map settings: Cat Clusters › Map');
        assert.deepStrictEqual(tileCalls, ['init', 'availability ENABLED'],
            'the tile: enabled, its name and icon left to the app manager');
        console.log('ok   the tile keeps the name and icon the app manager gave it');

        /* Remove patch: a second press within 5 s; Patch on the main page while CarPlay is not patched */
        const disable = byName.wocDisable, enable = byName.wocEnable, fix = byName.wocFix;
        await until('patched: Remove patch shown, Patch on neither page', () => disable.visible === true && disable.enabled === true &&
            enable.visible === false && fix.visible === false);
        disable.press();
        await until('the first press asks for a second', () => disable.text === 'Press again — the map turns off' && disable.visible === true);
        await sleep(100);
        assert.strictEqual(patch.count('revert'), 0, 'the first press sends nothing');
        await sleep(5000);
        assert.strictEqual(disable.text, 'Remove patch', 'after 5 s: back');
        assert.strictEqual(patch.count('revert'), 0, 'and still nothing sent');
        disable.press();
        await until('asks again', () => disable.text === 'Press again — the map turns off');
        await sleep(450);   /* past the press debounce, within the 5 s */
        disable.press();
        await until('reverted', () => patch.count('revert') === 1 && !patch.busy && patch.state === 'original');
        await until('not patched: Patch on both pages, Remove patch gone', () => enable.visible === true && enable.enabled === true &&
            fix.visible === true && fix.enabled === true && disable.visible === false &&
            byName.wocMap.text === 'Cluster map: Not connected to CarPlay — press Patch');
        assert.strictEqual(disable.text, 'Remove patch', 'the second press: back to its words');
        table('not patched', MAIN_ALWAYS.concat(['wocFix', 'wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocEnable', 'wocAaMore'], CHECKS));
        console.log('ok   Remove patch: the first press asks for a second (and is back after 5 s), the second within 5 s reverts; ' +
            'not patched: Patch on the main page and the More page');
        fix.press();
        byName.wocCapture.emit('action');
        await until('apply and capture sent', () => patch.count('apply') === 1 && patch.count('capture-start') === 1 && !patch.busy &&
            patch.state === 'patched');
        await until('patched: Patch gone again', () => fix.visible === false && enable.visible === false && disable.visible === true);
        assert.deepStrictEqual(render.received, [], 'no command to the render');
        console.log('ok   the main page\'s Patch applies CarPlay\'s patch and goes; presses go to the patch daemon, none to the render');

        /* Android Auto next to CarPlay: folded; unfolded, its line, Patch, then Remove patch, the zoom and the card. */
        const aaMore = byName.wocAaMore, aaDisable = byName.wocAaDisable;
        const aaShown = () => AA_ROWS.map((n) => byName[n].visible);
        const aaRow = () => ['wocAaEnable', 'wocAaDisable', 'wocAaZoomOut', 'wocAaZoomIn', 'wocAaCard'].map((n) => byName[n].enabled);
        assert(aaMore.visible === true && aaMore.text === 'Android Auto: show' && aaShown().every((v) => v === false) &&
            byName.wocAaEnable.visible === false && aaDisable.visible === false, 'Android Auto folded');
        aaMore.press();
        await until('unfolded', () => aaMore.text === 'Android Auto: hide' && aaShown().every((v) => v === true));
        await until('Android Auto off, Patch shown and enabled', () => byName.wocAaStatus.text === 'Status: Not patched' &&
            JSON.stringify(aaRow()) === JSON.stringify([true, false, false, false, false]) && byName.wocAaZoom.text === 'Zoom: —' &&
            byName.wocAaCard.text === "Hide phone's turn card" && byName.wocAaCard.selected === false &&
            byName.wocAaEnable.visible === true && aaDisable.visible === false);
        byName.wocAaEnable.emit('action');
        await until('Android Auto armed, waiting for the restart; Zoom and the card offered meanwhile', () =>
            byName.wocAaStatus.text === 'Status: Patched after restart' && JSON.stringify(aaRow()) === JSON.stringify([false, true, true, true, true]) &&
            byName.wocRestart.visible === true && byName.wocRestart2.visible === true && byName.wocAaEnable.visible === false &&
            aaDisable.visible === true);
        assert.strictEqual(byName.wocMap.text, 'Cluster map: Restart iDrive to finish', 'a change waiting for the restart: the line says so');
        table('a change waiting for the restart, Android Auto unfolded', MAIN_ALWAYS.concat(['wocRestart', 'wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocRestart2', 'wocAaMore'], AA_ROWS.slice(0, 2),
                ['wocAaDisable'], AA_ROWS.slice(2), CHECKS));
        patch.aaStart();
        await until('Android Auto on', () => byName.wocAaStatus.text === 'Status: Patched' &&
            JSON.stringify(aaRow()) === JSON.stringify([false, true, true, true, true]));
        await sleep(450);
        aaDisable.press();
        await until('Android Auto\'s Remove patch asks for a second press', () => aaDisable.text === 'Press again — the map turns off');
        await sleep(100);
        assert.strictEqual(patch.count('aa-revert'), 0, 'its first press sends nothing');
        byName.wocAaZoomOut.emit('action');
        await until('zoomed out, waiting for the restart; the asked second press given up while the zoom ran', () =>
            patch.received.some((m) => m.cmd === 'aa-density' && m.value === 170) &&
            byName.wocAaZoom.text === 'Zoom: 170 dpi (after restart)' && byName.wocAaStatus.text === 'Status: Patched after restart' &&
            aaDisable.text === 'Remove patch');
        assert.strictEqual(patch.count('aa-revert'), 0, 'nothing removed');
        assert(status.text !== '' && !/Android Auto/.test(status.text), 'CarPlay\'s line is its own');
        await until('the card shown, offered while the Zoom waits', () => byName.wocAaCard.enabled === true && byName.wocAaCard.selected === false);
        const card = byName.wocAaCard;
        card.ticks.length = 0;
        card.press();
        await until('card hidden, waiting for the restart', () => patch.received.some((m) => m.cmd === 'aa-card' && m.value === 'hidden') &&
            patch.aa.pending === 'apply' && patch.aa.diskCard === 'hidden' && patch.aa.runCard === 'shown' && card.selected === true &&
            card.text === "Hide phone's turn card (after restart)");
        await sleep(100);
        assert(card.ticks.every((t) => t === true), `ticked from the press on, never unticked meanwhile: ${JSON.stringify(card.ticks)}`);
        patch.aa = Object.assign({}, patch.aa, { state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 160, density: 160, runDpi: 180, runCard: 'shown' });
        patch.announce('patched', 'high', null);
        await until('waiting for a restart', () => byName.wocAaZoom.text === 'Zoom: 160 dpi (after restart)' &&
            byName.wocAaCard.text === "Hide phone's turn card (after restart)" && byName.wocAaCard.selected === true &&
            byName.wocAaStatus.text === 'Status: Patched after restart' && byName.wocRestart.visible === true);
        patch.aa = { state: 'original', density: 160, densities: [150, 400, 10], conflict: 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)' };
        patch.announce('patched', 'high', null);
        await until('not supported: Android Auto\'s rows gone', () => JSON.stringify(aaRow()) === JSON.stringify([false, false, false, false, false]) &&
            byName.wocRestart.visible === false && aaMore.visible === false && aaShown().every((v) => v === false) &&
            byName.wocAaEnable.visible === false && aaDisable.visible === false);
        assert.strictEqual(byName.wocAaStatus.text, 'Status: Not supported — this cluster');
        /* a patch from before (made while the coding could not be read) on a cluster refused since: the section stays for Remove patch */
        patch.aa = { state: 'patched', dpi: 160, density: 160, densities: [150, 400, 10], removable: true,
            conflict: 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)' };
        patch.announce('patched', 'high', null);
        await until('not supported, still patched: the section back with Remove patch', () => aaMore.visible === true &&
            aaShown().every((v) => v === true) && aaDisable.visible === true && aaDisable.enabled === true &&
            byName.wocAaEnable.visible === false && byName.wocAaStatus.text === 'Status: Not supported — this cluster');
        table('Android Auto not supported but still patched, unfolded', MAIN_ALWAYS.concat(['wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocAaMore'], AA_ROWS.slice(0, 2), ['wocAaDisable'], AA_ROWS.slice(2), CHECKS));
        patch.aa = { state: 'patched', dpi: 160, density: 160, densities: [150, 400, 10] };
        patch.announce('patched', 'high', null);
        await until('supported again: unfolded as left', () => aaMore.visible === true && aaShown().every((v) => v === true));
        await sleep(450);
        aaMore.press();
        await until('folded again', () => aaMore.text === 'Android Auto: show' && aaShown().every((v) => v === false) &&
            aaDisable.visible === false && byName.wocAaEnable.visible === false);
        console.log('ok   Android Auto: folded, unfolded by its row; its own line, Patch, Remove patch (a second press, given up while it cannot act), ' +
            'the zoom and the Hide phone\'s turn card checkbox with their values, marked while waiting; not supported: its rows gone, ' +
            'back while a patch of ours is left to remove');

        /* the main page takes no render control socket all the while; the More page takes it, its rows acting through it */
        assert.strictEqual(render.connections, 0, 'the main page, through all of the above: no render control socket');
        byName.ST_OnlineApps_WazeCluster.emit('visible', { visible: false });
        await sleep(50);
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: true });
        await until('the More page: the render\'s control socket', () => render._clients.size === 1 && render.connections === 1 &&
            OnlineApp.instance._control.connectedRender() && patch._clients.size === 1);
        await until('the More page reads the render', () => byName.wocMap.text === 'Cluster map: Working' && byName.wocTurnCard.text === 'Turn card: At the top');
        console.log('ok   the main page takes no render control socket; the More page takes it, patchd\'s kept');

        {
            /* the turn card: at the top as shipped, then off, below the arrow, at the top, in turn; the example only while it is on */
            const card = byName.wocTurnCard, show = byName.wocTurnCardShow;
            await until('the turn card at the top, its example enabled', () => card.text === 'Turn card: At the top' && card.enabled === true && show.enabled === true);
            card.press();
            await until('off', () => render.turnCard === 'off' && card.text === 'Turn card: Off' && show.enabled === false);
            await sleep(450);   /* past the press debounce */
            card.press();
            await until('below the arrow', () => render.turnCard === 'bottom' && card.text === 'Turn card: Below the arrow' && show.enabled === true);
            show.press();
            await until('the example sent', () => (render.maneuvers || []).length === 1);
            assert.deepStrictEqual(render.maneuvers[0], { cmd: 'maneuver', kind: 'left', distance: '200 m', road: 'Example street' }, 'the example manoeuvre');
            await sleep(450);
            card.press();
            await until('at the top again', () => render.turnCard === 'top' && card.text === 'Turn card: At the top' && show.enabled === true);
            render.received = render.received.filter((m) => m.cmd !== 'turn_card' && m.cmd !== 'maneuver');
            console.log('ok   the turn card: At the top as shipped, then Off, Below the arrow, At the top in turn as the render says; Show an example sends one, greyed while off');

            /* the line under the turn card: what to change in the car while a cluster setting keeps the card empty */
            const hint = byName.wocTurnCardHint, TO_DO = 'Instrument cluster › Central display area: Map view or Route preview';
            assert.strictEqual(hint.visible, false, 'no line while the render reports no cause');
            for (const cause of ['off', 'assisted_driving_view']) {
                render.turnCardBlocked = cause;
                render.announce(render.state, render.reason);
                await until(`the line for ${cause}`, () => hint.visible === true && hint.text === TO_DO);
                render.turnCardBlocked = null;
                render.announce(render.state, render.reason);
                await until(`the line gone after ${cause}`, () => hint.visible === false);
            }
            render.turnCardBlocked = 'something_newer';
            render.announce(render.state, render.reason);
            await sleep(100);
            assert.strictEqual(hint.visible, false, 'no line for a cause the app does not know');
            render.turnCardBlocked = null;
            render.announce(render.state, render.reason);
            console.log('ok   the turn card\'s line: what to set in the car while the render reports Off or Assisted Driving View as the cause; none otherwise');

            /* a Cat Clusters theme hosts the map: no turn card, its rows greyed, the line says so */
            render._broadcast(Object.assign(render._status(), { hosted: 1 }));
            await until('hosted by a theme', () => byName.wocMap.text === 'Cluster map: Working inside the Cat Clusters theme' &&
                card.enabled === false && show.enabled === false && hint.visible === true && hint.text === 'No turn card inside a Cat Clusters theme');
            render.announce(render.state, render.reason);
            await until('in its own slot again', () => byName.wocMap.text === 'Cluster map: Working' && card.enabled === true &&
                show.enabled === true && hint.visible === false);
            console.log('ok   the map inside a Cat Clusters theme: the line says so, the turn card\'s rows greyed with the line why');
        }
        const guide = byName.wocGuide;
        await until('the switch enabled, ticked', () => guide.enabled === true && guide.selected === true);
        guide.press();
        await until('unticked by the render', () => render.hide === 0 && guide.selected === false);
        assert.deepStrictEqual(render.received, [{ cmd: 'guide', hide: 0 }], 'one guide command');
        await sleep(450);
        guide.press();
        await until('ticked again', () => render.hide === 1 && guide.selected === true);
        assert.deepStrictEqual(render.received[1], { cmd: 'guide', hide: 1 });
        render.received.length = 0;
        console.log('ok   Hide BMW\'s turn box: ticked as the render says, each press flips it through the render');

        render.guideDisabled = 1;
        render.announce(render.state, render.reason);
        await until('unavailable', () => guide.enabled === false && guide.selected === false &&
            guide.text === "Hide BMW's turn box");
        await sleep(450);
        guide.press();
        await sleep(100);
        assert.deepStrictEqual(render.received, [], 'no command while unavailable');
        render.guideDisabled = 0;
        render.announce(render.state, render.reason);
        await until('available again', () => guide.enabled === true && guide.selected === true &&
            guide.text === "Hide BMW's turn box");
        console.log('ok   held off by the cluster renderer: greyed and unticked, its label kept, presses send nothing');

        /* ---- the copy of the centre screen: none of its rows with a render without it; with one, its choice on the
         * main page and its rows on the More page, each pick and press one command to the render alone ---- */
        {
            const choice = byName.wocMirror, crop = byName.wocMirrorCrop, rate = byName.wocMirrorFps, test = byName.wocMirrorTest;
            const mirrorCmds = () => render.received.filter((m) => m.cmd === 'mirror');
            const patchBefore = patch.received.length;
            assert(MIRROR_ROWS.concat(MIRROR_DETAIL, MIRROR_TUNE).every((n) => byName[n].visible === false) && choice.visible === false,
                'a render without the copy: none of its rows');
            assert(choice.enabled === false && [crop, rate, test].every((b) => b.enabled === false), 'and greyed');
            render.received.length = 0;
            render.mirror = { mode: 'off', crop: 'dock_left', fps: 10, state: 'off' };
            render.announce(render.state, render.reason);
            await until('the copy\'s rows', () => MIRROR_ROWS.concat(MIRROR_DETAIL).every((n) => byName[n].visible === true) &&
                choice.visible === true && choice.enabled === true && choice.shown() === "On the cluster: Phone's map" &&
                byName.wocHeadMirror.text === 'Screen copy (experimental)' && byName.wocMirrorStatus.text === 'Screen copy: Off' &&
                crop.text === 'Crop: CarPlay, panel on the left' && rate.text === 'Frame rate: 10 fps' &&
                test.text === 'Test without CarPlay (15 min)' && MIRROR_DETAIL.map((n) => byName[n].text).join('|') === 'Copy: —||' &&
                [crop, rate, test].every((b) => b.enabled === true));
            table('a render with the copy', MAIN_ALWAYS.concat(['wocMore']),
                GENERAL_COPY.concat(MIRROR_ROWS, ['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocAaMore', 'wocHeadChecks', 'wocMapDetail',
                    'wocMirrorDetail', 'wocMirrorDetail2', 'wocMirrorDetail3', 'wocLogs']));
            choice.pick(1);
            await until('the copy chosen', () => render.mirror.mode === 'carplay' && choice.shown() === 'On the cluster: Copy of the CarPlay screen' &&
                byName.wocMirrorStatus.text === 'Screen copy: Waiting for CarPlay on the screen' &&
                byName.wocMap.text === "Cluster map: Phone's map — CarPlay is not on the screen");
            Object.assign(render.mirror, { state: 'showing', source: 'mirror', rate: 10, detail: '6030 connected x2' });
            render.announce(render.state, render.reason);
            await until('the copy on the cluster', () => byName.wocMap.text === 'Cluster map: Copy of the centre screen' &&
                byName.wocMirrorStatus.text === 'Screen copy: Running, 10 fps' && byName.wocMirrorDetail.text === 'Copy: 6030 connected x2' &&
                byName.wocMirrorDetail2.text === '' && byName.wocMirrorDetail3.text === '');
            assert(MIRROR_TUNE.every((n) => byName[n].visible === false), 'a render before the fine-tune: none of it, the copy chosen too');
            /* the render's words run to 200 characters, the grabber's last failure at their end: three rows of about 70 */
            const long = '6030 connected (connected 3, absent 2 times); carplay ports 5000 6030 7000 7100; stream 1280x480; ' +
                'crop 86,0,1088,480; grabber backoff exited, retry in 8 s; last: exited code 1 after 2 s: no wayland';
            Object.assign(render.mirror, { detail: long });
            render.announce(render.state, render.reason);
            await until('the long words in three rows', () => byName.wocMirrorDetail3.text !== '');
            const detailRows = MIRROR_DETAIL.map((n) => byName[n].text);
            assert.strictEqual(detailRows.join(' '), `Copy: ${long}`, 'all of it, in order');
            assert(detailRows.slice(0, 2).every((r) => r.length <= 70) && /no wayland$/.test(detailRows[2]) && detailRows[2].length <= 90,
                `rows of about 70, the failure in the last: ${JSON.stringify(detailRows)}`);
            Object.assign(render.mirror, { detail: '6030 connected x2' });
            render.announce(render.state, render.reason);
            await until('short again: one row', () => MIRROR_DETAIL.map((n) => byName[n].text).join('|') === 'Copy: 6030 connected x2||');
            crop.press();
            rate.press();
            await until('the next crop and frame rate', () => render.mirror.crop === 'dock_right' && render.mirror.fps === 15 &&
                crop.text === 'Crop: CarPlay, panel on the right' && rate.text === 'Frame rate: 15 fps');
            test.press();
            await until('a test: its minutes, the choice greyed', () => render.mirror.mode === 'test' && test.text === 'Stop the test (15 min left)' &&
                byName.wocMap.text === 'Cluster map: Copy of the centre screen (test, 15 min left)' && choice.enabled === false &&
                choice.shown() === 'On the cluster: —');
            await sleep(450);
            choice.pick(0);
            await sleep(100);
            assert.strictEqual(mirrorCmds().filter((m) => m.mode).length, 1, 'a greyed choice picked: nothing sent');
            test.press();
            await until('the test stopped: the choice as it was', () => render.mirror.mode === 'carplay' && test.text === 'Test without CarPlay (15 min)' &&
                choice.enabled === true && choice.shown() === 'On the cluster: Copy of the CarPlay screen');
            await sleep(450);
            choice.pick(0);
            await until('the phone\'s map chosen', () => render.mirror.mode === 'off' && choice.shown() === "On the cluster: Phone's map" &&
                byName.wocMirrorStatus.text === 'Screen copy: Off' && byName.wocMap.text === 'Cluster map: Working');
            assert.deepStrictEqual(mirrorCmds(), [{ cmd: 'mirror', mode: 'carplay' }, { cmd: 'mirror', crop: 'dock_right' }, { cmd: 'mirror', fps: '15' },
                { cmd: 'mirror', test: '15' }, { cmd: 'mirror', test: '0' }, { cmd: 'mirror', mode: 'off' }],
            'each pick and press: one command to the render');
            assert(!patch.received.slice(patchBefore).some((m) => m.cmd === 'mirror'), 'none to patchd');
            /* Show on without the cluster (the render's own): the choice gone, the More page's rows stay */
            render.cluster = 0;
            render.hud = 1;
            render.announce(render.state, render.reason);
            await until('the HUD alone: no choice', () => choice.visible === false && MIRROR_ROWS.every((n) => byName[n].visible === true));
            render.cluster = 1;
            render.hud = 0;
            render.announce(render.state, render.reason);
            await until('the cluster again: the choice back', () => choice.visible === true);
            /* a render without the copy again: its rows gone */
            render.mirror = null;
            render.announce(render.state, render.reason);
            await until('none of its rows', () => MIRROR_ROWS.concat(MIRROR_DETAIL).every((n) => byName[n].visible === false) &&
                choice.visible === false && byName.wocMap.text === 'Cluster map: Working' && choice.enabled === false);
            render.received.length = 0;
            console.log('ok   the copy of the centre screen: none of its rows with a render without it; with one, On the cluster on the main ' +
                'page (gone while Show on leaves the cluster out) and Screen copy on More, a pick and each press one command to the render ' +
                'and none to patchd; the main page\'s line with the copy and during a test, the choice greyed then');
        }

        /* ---- the copy with its fine-tune: the crops of a render that has it in turn; the fine-tune's line and buttons under Crop
         * only while the copy is chosen, each press one command to the render alone ---- */
        {
            const choice = byName.wocMirror, crop = byName.wocMirrorCrop, line = byName.wocMirrorTune;
            const larger = byName.wocMirrorLarger, smaller = byName.wocMirrorSmaller, higher = byName.wocMirrorHigher;
            const lower = byName.wocMirrorLower, reset = byName.wocMirrorReset;
            const tuneShown = (v) => MIRROR_TUNE.every((n) => byName[n].visible === v);
            const tuneCmds = () => render.received.filter((m) => m.cmd === 'mirror' && ('zoom' in m || 'shift' in m));
            const patchBefore = patch.received.length;
            const MORE_COPY = (tune) => GENERAL_COPY.concat(MIRROR_ROWS.slice(0, 3), tune ? MIRROR_TUNE : [], MIRROR_ROWS.slice(3),
                ['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocAaMore', 'wocHeadChecks', 'wocMapDetail'], MIRROR_DETAIL, ['wocLogs']);
            render.received.length = 0;
            render.mirror = { mode: 'off', crop: 'map', fps: 10, state: 'off', tune: true };
            render.announce(render.state, render.reason);
            await until('the copy with its fine-tune, the phone\'s map chosen: no fine-tune', () => choice.visible === true &&
                crop.text === 'Crop: Map only (auto), without a route' && tuneShown(false) && line.text === 'Scale: 0, shift: None');
            table('a render with the fine-tune, the phone\'s map', MAIN_ALWAYS.concat(['wocMore']), MORE_COPY(false));
            await sleep(450);
            choice.pick(1);
            await until('the copy chosen: the fine-tune', () => render.mirror.mode === 'carplay' && tuneShown(true) &&
                line.text === 'Scale: 0, shift: None' && larger.text === 'Larger' && smaller.text === 'Smaller' && higher.text === 'Higher' &&
                lower.text === 'Lower' && reset.text === 'Reset' && [larger, smaller, higher, lower].every((b) => b.enabled === true) &&
                reset.enabled === false);
            table('the copy chosen with its fine-tune', MAIN_ALWAYS.concat(['wocMore']), MORE_COPY(true));
            larger.press();
            await until('larger', () => line.text === 'Scale: +1, shift: None' && reset.enabled === true);
            higher.press();
            await until('higher', () => line.text === 'Scale: +1, shift: up 1');
            smaller.press();
            await until('smaller', () => line.text === 'Scale: 0, shift: up 1');
            lower.press();
            await until('lower', () => line.text === 'Scale: 0, shift: None' && reset.enabled === false);
            await sleep(450);   /* past the press debounce */
            lower.press();
            await until('lower again', () => line.text === 'Scale: 0, shift: down 1' && reset.enabled === true);
            /* the render's ends: greyed */
            Object.assign(render.mirror, { zoom: 5, dy: -10 });
            render.announce(render.state, render.reason);
            await until('at the top ends', () => line.text === 'Scale: +5, shift: up 10' && larger.enabled === false && higher.enabled === false &&
                smaller.enabled === true && lower.enabled === true);
            Object.assign(render.mirror, { zoom: -5, dy: 10 });
            render.announce(render.state, render.reason);
            await until('at the bottom ends', () => line.text === 'Scale: -5, shift: down 10' && smaller.enabled === false && lower.enabled === false &&
                larger.enabled === true && higher.enabled === true);
            await sleep(450);
            smaller.press();
            lower.press();
            await sleep(100);
            assert.strictEqual(tuneCmds().length, 5, 'a greyed button pressed: nothing sent');
            reset.press();
            await until('reset', () => line.text === 'Scale: 0, shift: None' && reset.enabled === false);
            assert.deepStrictEqual(tuneCmds(), [{ cmd: 'mirror', zoom: '+1' }, { cmd: 'mirror', shift: 'up' }, { cmd: 'mirror', zoom: '-1' },
                { cmd: 'mirror', shift: 'down' }, { cmd: 'mirror', shift: 'down' }, { cmd: 'mirror', zoom: '0' }, { cmd: 'mirror', shift: 'reset' }],
            'each press one command to the render, Reset the scale and the shift');
            /* the crops in turn */
            for (const [want, text] of [['map_cards', "Crop: Map with Google's cards"], ['full', 'Crop: Whole screen'],
                ['map', 'Crop: Map only (auto), without a route']]) {
                await sleep(450);
                crop.press();
                await until(want, () => render.mirror.crop === want && crop.text === text);
            }
            render.guide(true);
            await until('with a route', () => crop.text === 'Crop: Map only (auto), with a route');
            render.mirror.crop = '160,0,1600,680';
            render.announce(render.state, render.reason);
            await until('one of its own', () => crop.text === 'Crop: Custom');
            await sleep(450);
            crop.press();
            await until('back to the first', () => render.mirror.crop === 'map' && crop.text === 'Crop: Map only (auto), with a route');
            /* the phone's map: the fine-tune gone */
            await sleep(450);
            choice.pick(0);
            await until('the phone\'s map: no fine-tune', () => render.mirror.mode === 'off' && tuneShown(false));
            assert(!patch.received.slice(patchBefore).some((m) => m.cmd === 'mirror'), 'none to patchd');
            render.mirror = null;
            render.announce(render.state, render.reason);
            await until('no copy: none of its rows', () => MIRROR_ROWS.concat(MIRROR_DETAIL, MIRROR_TUNE).every((n) => byName[n].visible === false) &&
                choice.visible === false && byName.wocMap.text === 'Cluster map: Working');
            render.received.length = 0;
            console.log('ok   the copy with its fine-tune: the crops Map only (auto), Map with Google\'s cards and Whole screen in turn; the ' +
                'fine-tune\'s line and buttons only while the copy is chosen, each press one command to the render, greyed at its ends, Reset');
        }

        /* ---- CarPlay's Test variant stays gone: no row; a test view (wide, classic) a test build left in effect reads
         * Update needed, the main page's Patch sends view map (one press back); with map saved Patch sends no view ---- */
        {
            const applies = () => patch.received.filter((m) => m.cmd === 'apply');
            assert(!Object.keys(byName).some((n) => /^wocView/.test(n)), 'no Test variant row on any page');
            Object.assign(patch, { view: 'wide', viewApplied: 'wide', viewSpacingMs: 0 });
            patch.announce('patched', 'high', null);
            await until('wide in effect: Update needed, Patch on both pages', () => byName.wocStatus.text === 'Status: Update needed' &&
                byName.wocFix.visible === true && byName.wocFix.enabled === true && byName.wocEnable.visible === true);
            table('a test view in effect', MAIN_ALWAYS.concat(['wocFix', 'wocMore']),
                GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocEnable', 'wocDisable', 'wocAaMore'], CHECKS));
            const before = applies().length;
            await sleep(450);   /* past the press debounce */
            byName.wocFix.press();
            await until('one press: the map\'s view', () => applies().length === before + 1 && patch.view === 'map' &&
                patch.viewApplied === 'map' && !patch.busy && byName.wocStatus.text === 'Status: Patched' &&
                byName.wocFix.visible === false && byName.wocEnable.visible === false);
            assert.deepStrictEqual(applies()[before], { cmd: 'apply', panel: 'high', mode: 'avb', view: 'map' }, 'Patch: view map');
            table('the map\'s view again', MAIN_ALWAYS.concat(['wocMore']),
                GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocAaMore'], CHECKS));
            patch.announce('original', null, null);
            await until('not patched: Patch', () => byName.wocEnable.visible === true && byName.wocEnable.enabled === true);
            await sleep(450);
            byName.wocEnable.press();
            await until('patched, map saved', () => applies().length === before + 2 && !patch.busy && byName.wocStatus.text === 'Status: Patched');
            assert.deepStrictEqual(applies()[before + 1], { cmd: 'apply', panel: 'high', mode: 'avb' }, 'map saved: Patch sends no view');
            assert(!render.received.some((m) => 'view' in m), 'nothing to the render with a view');
            Object.assign(patch, { view: null, viewApplied: null });
            patch.announce('patched', 'high', null);
            console.log('ok   CarPlay\'s Test variant stays gone: no row on any page; a test view left in effect reads Update needed and the ' +
                'main page\'s Patch puts the map\'s view back in one press; with map saved Patch sends no view');
        }

        /* ---- the snapshot of the centre screen: none of its rows with a render without it; with one, the button, its note and
         * its line under For checks, each press one snapshot command to the render alone ---- */
        {
            const snap = byName.wocSnapshot, note = byName.wocSnapshotNote;
            const line = ['wocSnapshotStatus'].concat(SNAPSHOT_MORE).map((n) => byName[n]);
            const rows = () => line.map((l) => (l.visible ? l.text : '-')).join('|');
            const snapshots = () => render.received.filter((m) => m.cmd === 'snapshot').length;
            const patchBefore = patch.received.length;
            assert([snap, note].concat(line).every((r) => r.visible === false) && snap.enabled === false, 'a render without the snapshot: none of its rows');
            Object.assign(render.snapshotMs, { settle: 60, take: 60 });
            render.snapshot = { state: 'none' };
            render.centre = false;
            render.announce(render.state, render.reason);
            await until('the snapshot\'s rows', () => snap.visible === true && snap.enabled === true && snap.text === 'Snapshot of the centre screen' &&
                note.visible === true && note.text === 'Everything on the screen goes into the snapshot' && rows() === 'Snapshot: —|-|-');
            table('a render with the snapshot', MAIN_ALWAYS.concat(['wocMore']), GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocAaMore',
                'wocHeadChecks', 'wocMapDetail', 'wocSnapshot', 'wocSnapshotNote', 'wocSnapshotStatus', 'wocLogs']));
            snap.press();
            await until('waiting for CarPlay', () => rows() === 'Snapshot: Open CarPlay on the centre screen — snapshot in 2 s|-|-');
            render.centreScreen(true);
            await until('taken: ready, the render\'s words on a second row', () =>
                rows() === 'Snapshot: Ready, goes into the logs|— 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05|-');
            /* failed: the render's words over the rows */
            render.snapshotFails = 'grabber exit 1: wl_display_connect: could not connect to wayland-0 (Permission denied) after 3 tries';
            await sleep(450);
            snap.press();
            await until('failed', () => line[0].text.startsWith('Snapshot: Not taken: grabber exit 1:') && line[1].visible === true);
            assert.strictEqual(line.filter((l) => l.visible).map((l) => l.text).join(' '), `Snapshot: Not taken: ${render.snapshotFails}`, 'all of it, in order');
            assert(line.every((l) => l.text.length <= 70), 'rows of at most 70');
            /* greyed while one is taken */
            render.snapshotFails = null;
            render.snapshotMs.take = 1500;
            await sleep(450);
            snap.press();
            await until('taking: greyed', () => rows() === 'Snapshot: Taking…|-|-' && snap.enabled === false);
            await sleep(450);
            snap.press();
            await sleep(100);
            assert.strictEqual(snapshots(), 3, 'a greyed press sends nothing');
            await until('taken again', () => snap.enabled === true && rows() === 'Snapshot: Ready, goes into the logs|— 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05|-');
            /* during the copy: taken, the copy paused for it, the crop at the end of the render's words */
            render.snapshotMs.take = 60;
            render.mirror = { mode: 'carplay', crop: 'map', fps: 10, state: 'showing', source: 'mirror', tune: true };
            snap.press();
            await until('taken during the copy', () => rows() === 'Snapshot: Ready, goes into the logs|— 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05, free|-' &&
                render.copyHolds === 1 && snap.enabled === true);
            assert(!render.received.some((m) => m.cmd === 'mirror'), 'nothing to the copy for it');
            render.mirror = null;
            assert.deepStrictEqual(render.received.filter((m) => m.cmd === 'snapshot'), Array(4).fill({ cmd: 'snapshot' }), 'each press one snapshot command');
            assert(!patch.received.slice(patchBefore).some((m) => m.cmd === 'snapshot'), 'none to patchd');
            /* a render without the snapshot again: its rows gone */
            render.snapshot = null;
            render.announce(render.state, render.reason);
            await until('none of its rows', () => [snap, note].concat(line).every((r) => r.visible === false) && snap.enabled === false &&
                line[0].text === 'Snapshot: —' && byName.wocMap.text === 'Cluster map: Working');
            render.received.length = 0;
            console.log('ok   the snapshot of the centre screen: none of its rows with a render without it; with one, the button, its note and ' +
                'its line under For checks, each press one command to the render and none to patchd, the line waiting, ready, failed (over ' +
                'its rows), the button greyed while one is taken; during the copy taken, the copy paused');
        }

        /* ---- where the map shows, and the HUD ---- */
        const showOn = byName.wocShowOn;
        const size = byName.wocHudSize;
        const hudRows = () => ['wocHudKeep', 'wocHudSize', 'wocHudLeft', 'wocHudRight', 'wocHudUp', 'wocHudDown'].map((n) => byName[n].enabled);
        const hudShown = (v) => HUD_ROWS.every((n) => byName[n].visible === v);
        const own = byName.wocProfile;
        const sync = OnlineApp.instance._profiles;
        const mapWrites = () => patch.received.filter((m) => ['cluster', 'hud', 'hud-size', 'hud-pos', 'hud-keep-shown'].includes(m.cmd));

        const profileLine = byName.wocProfileStatus;
        /* no driver with own settings: the shared settings are the only
         * ones; with no driver profile read (an empty value), Show on acts,
         * its writes name no profile, and no line says the profile is unreadable */
        await until('reads with nothing to go by', () => sync.unreadable());
        assert(showOn.enabled === true && own.enabled === false && profileLine.visible === false,
            'no own settings: Show on acts without a driver profile, no line about it');
        assert(hudShown(false), 'Show on Cluster: the HUD\'s rows hidden');
        await sleep(450);
        showOn.pick(3);
        await until('Off, saved without a profile', () => render.cluster === 0 && patch.map.cluster === 0 &&
            JSON.stringify(mapWrites().slice(-1)) === JSON.stringify([{ cmd: 'cluster', on: 0 }]));
        await sleep(450);
        showOn.pick(0);
        await until('the cluster again', () => render.cluster === 1 && patch.map.cluster === 1 && showOn.shown() === 'Show on: Cluster');
        console.log('ok   no driver with own settings: Show on acts with no driver profile read, its writes name none');

        /* another driver with own settings (patchd says so): until a driver
         * profile is read, Show on, the HUD's rows and Own greyed, the line
         * says the profile cannot be read; a pick or press saves nothing */
        patch.own['a1b2c3d4-0000-4000-8000-000000000009'] = Object.assign({}, patch.map);
        patch._broadcast(patch._status());
        await until('greyed, the line shown', () => showOn.enabled === false && profileLine.visible === true &&
            profileLine.text === "Driver profile can't be read");
        assert(hudRows().every((e) => e === false) && own.enabled === false && own.selected === false &&
            own.text === 'Own settings for this driver', 'greyed until a driver profile is settled');
        assert.strictEqual(patch.count('profile'), 0, 'an empty value tells patchd nothing');
        const writesBefore = mapWrites().length;
        render.received.length = 0;
        await sleep(450);
        showOn.pick(1);
        await until('a greyed drop-down picked: back where it was', () => showOn.shown() === 'Show on: Cluster');
        own.press();
        await until('a greyed checkbox pressed: unticked again', () => own.selected === false);
        await sleep(100);
        assert.deepStrictEqual(render.received, [], 'a pick before the profile is settled: nothing to the render');
        assert.strictEqual(mapWrites().length, writesBefore, 'a pick before the profile is settled: nothing saved');
        assert.strictEqual(patch.count('profile-own'), 0, 'a greyed checkbox pressed asks nothing');
        assert(hudShown(false), 'the HUD\'s rows still hidden');
        /* the guest profile, on the shared settings */
        sessionUser = GUEST;
        await until('the guest profile settled', () => sync.profile === GUEST && showOn.enabled === true && profileLine.visible === false);
        await sleep(450);
        console.log('ok   another driver with own settings: until a driver profile is settled, Show on, the HUD\'s rows and Own greyed, ' +
            'the line says the profile cannot be read; a pick sends and saves nothing');

        await until('the cluster, the HUD off', () => showOn.shown() === 'Show on: Cluster' && showOn.enabled === true &&
            byName.wocHud.text === 'HUD map: Off' && size.text === 'Size: Standard' && size.cells['0:Value'] === 5 &&
            byName.wocHudPos.text === 'Position: Centre');
        assert(hudRows().every((e) => e === false) && byName.wocHudCentre.enabled === false, 'the size and position greyed while off');
        render.received.length = 0;
        size.turn(1);
        await until('a greyed slider turned: back where it was', () => size.cells['0:Value'] === 5);
        assert.deepStrictEqual(render.received, [], 'nothing sent');
        showOn.pick(1);
        await until('the HUD alone', () => render.hud === 1 && render.cluster === 0 && showOn.shown() === 'Show on: HUD (experimental)' &&
            byName.wocHud.text === 'HUD map: Showing' && byName.wocMapDetail.text === 'Details: Off' &&
            byName.wocMap.text === 'Cluster map: Working on the HUD' && byName.wocGuide.enabled === false && hudShown(true));
        assert.deepStrictEqual(mapWrites().slice(-2), [{ cmd: 'hud', on: 1, profile: GUEST, own: 0 }, { cmd: 'cluster', on: 0, profile: GUEST, own: 0 }],
            'each write names the driver profile and the settings the page showed');
        await until('the size and position enabled', () => hudRows().every((e) => e === true));
        table('the HUD alone', MAIN_ALWAYS.concat(['wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable'], HUD_ROWS, ['wocAaMore'], CHECKS));
        assert.deepStrictEqual(render.received, [{ cmd: 'hud', on: '1' }, { cmd: 'cluster', on: '0' }], 'the HUD on, then the cluster off');
        await until('saved', () => patch.map.hud === 1 && patch.map.cluster === 0);
        {
            /* the HUD's turn arrow: with a render that draws it, its checkbox and line among the HUD's rows */
            const arrow = byName.wocHudTurn, arrowLine = byName.wocHudTurnStatus;
            assert(arrow.visible === false && arrowLine.visible === false && arrow.enabled === false, 'a render without it: none, greyed');
            /* the turn card's example (10 s) over first: its end is a manoeuvre too */
            for (let i = 0; i < 1200 && OnlineApp.instance._control._turnCardExample; i++) await sleep(10);
            assert(!OnlineApp.instance._control._turnCardExample, 'the example over');
            render.maneuver = null;
            render.hudTurn = 1;
            render.announce(render.state, render.reason);
            await until('the arrow\'s rows', () => arrow.visible === true && arrowLine.visible === true && arrow.selected === true &&
                arrow.enabled === true && arrow.text === 'Turn arrow on the HUD' && arrowLine.text === 'HUD arrow: No route');
            table('the HUD alone, with its turn arrow', MAIN_ALWAYS.concat(['wocMore']),
                GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable'], HUD_ROWS.slice(0, 3), HUD_TURN, HUD_ROWS.slice(3), ['wocAaMore'], CHECKS));
            render.maneuver = { kind: 'right', distance: '1,5 km', at: Date.now() };
            render.announce(render.state, render.reason);
            await until('shown', () => arrowLine.text === 'HUD arrow: Shown');
            arrow.ticks.length = 0;
            arrow.press();
            await until('off through the render', () => render.hudTurn === 0 && arrow.selected === false && arrowLine.text === 'HUD arrow: Turned off');
            await sleep(450);
            arrow.press();
            await until('on again', () => render.hudTurn === 1 && arrow.selected === true && arrowLine.text === 'HUD arrow: Shown');
            assert.deepStrictEqual(render.received.filter((m) => m.cmd === 'turn_card'), [{ cmd: 'turn_card', hud: '0' }, { cmd: 'turn_card', hud: '1' }],
                'one command a press, to the render');
            assert(!patch.received.some((m) => m.cmd === 'turn_card'), 'none to patchd');
            /* Show on without the HUD (the render's own): gone with the HUD's rows */
            render.cluster = 1;
            render.hud = 0;
            render.announce(render.state, render.reason);
            await until('the cluster alone: no arrow', () => arrow.visible === false && arrowLine.visible === false && hudShown(false));
            render.cluster = 0;
            render.hud = 1;
            render.announce(render.state, render.reason);
            await until('the HUD again: the arrow back', () => arrow.visible === true && hudShown(true) && arrowLine.text === 'HUD arrow: Shown');
            render.maneuver = null;
            render.hudTurn = null;
            render.announce(render.state, render.reason);
            await until('a render without it again', () => arrow.visible === false && arrowLine.visible === false && arrow.enabled === false &&
                arrowLine.text === 'HUD arrow: —');
            render.received = render.received.filter((m) => m.cmd !== 'turn_card');
            console.log('ok   the HUD\'s turn arrow: with a render that draws it, its checkbox and line among the HUD\'s rows, ticked as the render ' +
                'says, each press one command to the render alone, the line as the render says it; gone while Show on leaves the HUD out');
        }
        size.turn(1);
        await until('larger', () => size.text === 'Size: 60 %' && render.hudWidth === 60 && size.cells['0:Value'] === 6);
        await until('saved', () => patch.received.some((m) => m.cmd === 'hud-size' && m.hud_width_pct === 60));
        size.turn(-1);
        size.turn(-1);
        await until('smaller', () => size.text === 'Size: 50 %' && render.hudWidth === 50);
        /* the widest the render's HUD shows: on the 800x480 HUD 85 %, the slider's end goes back to it and the
         * line says so, a step past it sends nothing; on the F Series HUD's 480x240 the slider's end, 100 % */
        render.hudMax = 85;
        render.announce(render.state, render.reason);
        size.setStepValue(HUD_SIZE_STEPS);
        await until('85 %, the widest there', () => size.text === 'Size: 85 % (widest)' && render.hudWidth === 85 && size.cells['0:Value'] === 11);
        await until('85 % saved', () => patch.received.some((m) => m.cmd === 'hud-size' && m.hud_width_pct === 85));
        await sleep(350);
        render.received.length = 0;
        size.turn(1);
        await until('a step past it: back to 85 %', () => size.cells['0:Value'] === 11 && size.text === 'Size: 85 % (widest)');
        await sleep(100);
        assert.deepStrictEqual(render.received, [], 'a step past the widest at the widest: nothing sent');
        render.hudMax = 100;
        render.announce(render.state, render.reason);
        await until('85 %, not the widest on the F Series HUD', () => size.text === 'Size: 85 %');
        size.setStepValue(HUD_SIZE_STEPS);
        await until('100 % there', () => size.text === 'Size: 100 % (widest)' && render.hudWidth === 100 && size.cells['0:Value'] === HUD_SIZE_STEPS);
        await until('100 % saved', () => patch.received.some((m) => m.cmd === 'hud-size' && m.hud_width_pct === 100));
        await until('the whole width: Move left and right greyed, up and down not', () => byName.wocHudLeft.enabled === false &&
            byName.wocHudRight.enabled === false && byName.wocHudUp.enabled === true && byName.wocHudDown.enabled === true);
        size.setStepValue(4);
        await until('50 % again', () => size.text === 'Size: 50 %' && render.hudWidth === 50 && size.cells['0:Value'] === 4);
        render.hudMax = undefined;
        render.announce(render.state, render.reason);
        console.log('ok   the HUD map size: up to 100 % on the F Series HUD; on the 800x480 HUD the slider\'s end goes back to 85 %, the widest, said');
        byName.wocHudLeft.emit('action');
        await until('moved', () => byName.wocHudPos.text === 'Position: 10 px left' && byName.wocHudCentre.enabled === true);
        /* the HUD map over BMW's pop-ups: gives way by default; a press keeps it shown, the render's answer ticks it, patchd saves it */
        const keep = byName.wocHudKeep;
        await until('the move at the render', () => render.hudX === -10);
        assert(keep.enabled === true && keep.selected === false && keep.text === "Keep HUD map over BMW's pop-ups", 'gives way by default');
        render.received.length = 0;
        keep.press();
        await until('kept shown', () => render.hudKeep === 1 && keep.selected === true);
        assert.deepStrictEqual(render.received, [{ cmd: 'hud', hud_keep_shown: '1' }], 'one command to the render');
        await until('saved', () => patch.received.some((m) => m.cmd === 'hud-keep-shown' && m.on === 1) && patch.map.hud_keep_shown === 1);
        await sleep(450);
        keep.press();
        await until('gives way again', () => render.hudKeep === 0 && keep.selected === false && patch.map.hud_keep_shown === 0);
        render.hudKeep = null;   /* a render without the setting */
        render.announce(render.state, render.reason);
        await until('a render without it: greyed, unticked', () => keep.enabled === false && keep.selected === false);
        render.received.length = 0;
        await sleep(450);
        keep.press();
        await until('a greyed checkbox pressed: unticked again', () => keep.selected === false);
        await sleep(100);
        assert.deepStrictEqual(render.received, [], 'nothing sent');
        render.hudKeep = 0;
        render.announce(render.state, render.reason);
        await until('enabled again', () => keep.enabled === true);
        await sleep(450);
        showOn.pick(2);
        await until('both', () => render.cluster === 1 && showOn.shown() === 'Show on: Cluster and HUD (experimental)' &&
            byName.wocGuide.enabled === true && hudShown(true) && byName.wocMap.text === 'Cluster map: Working on the cluster and the HUD');
        render.hudState = 'disabled';
        render.announce(render.state, render.reason);
        await until('disabled after errors', () => byName.wocHud.text === 'HUD map: Disabled after errors' &&
            showOn.shown() === 'Show on: Cluster and HUD (experimental)' && hudRows().every((e) => e === false) && byName.wocHudCentre.enabled === false &&
            hudShown(true));
        render.hudState = null;
        /* why the HUD map is not shown, from a render that says it: on the HUD map row and at the end of the map's line,
         * no row more or less */
        render.announce(render.state, render.reason);
        await until('the HUD map shown again', () => byName.wocHud.text === 'HUD map: Showing' &&
            byName.wocMap.text === 'Cluster map: Working on the cluster and the HUD');
        const rowsBefore = [shownRows(MAIN), shownRows(MORE)];
        render.hudWhy = 'stream_lost';
        render.hudReason = 'Stream lost: the stream arrives with nothing decoded since 00:19:58';
        render.hudState = 'idle';
        render.announce(render.state, render.reason);
        await until('the phone\'s map lost on the HUD', () => byName.wocHud.text === "HUD map: Phone's map lost — reconnect the phone" &&
            byName.wocMap.text === 'Cluster map: Working · HUD: Reconnect the phone');
        assert.deepStrictEqual([shownRows(MAIN), shownRows(MORE)], rowsBefore, 'the same rows as before');
        render.hudWhy = 'slot_stock';
        render.announce(render.state, render.reason);
        await until('the HUD taken by BMW', () => byName.wocHud.text === 'HUD map: HUD taken by BMW' &&
            byName.wocMap.text === 'Cluster map: Working · HUD: Taken by BMW');
        render.hudWhy = null;
        render.hudReason = '';
        render.announce(render.state, render.reason);
        await until('a render that does not say: as before', () => byName.wocHud.text === 'HUD map: Waiting for the phone' &&
            byName.wocMap.text === 'Cluster map: Working');
        assert.deepStrictEqual([shownRows(MAIN), shownRows(MORE)], rowsBefore, 'the same rows as before');
        render.hudState = null;
        render.announce(render.state, render.reason);
        await until('the HUD map shown', () => byName.wocHud.text === 'HUD map: Showing');
        await sleep(450);
        render.received.length = 0;
        showOn.pick(2);
        await sleep(100);
        assert.deepStrictEqual(render.received, [], 'the choice it has: nothing sent');
        await sleep(450);
        showOn.pick(0);
        await until('the cluster again', () => render.hud === 0 && showOn.shown() === 'Show on: Cluster' && byName.wocHud.text === 'HUD map: Off' &&
            hudShown(false));
        render.received.length = 0;
        /* Off: the map on neither, both rows Off, the HUD's rows and the turn box greyed, saved; both again, Off from
         * both, Cluster again */
        const offShown = () => showOn.shown() === 'Show on: Off' && byName.wocMap.text === 'Cluster map: Turned off in Show on' &&
            byName.wocMapDetail.text === 'Details: Off' &&
            byName.wocHud.text === 'HUD map: Off' && byName.wocGuide.enabled === false && hudRows().every((e) => e === false) &&
            byName.wocHudCentre.enabled === false && showOn.enabled === true && hudShown(false);
        const saves = () => patch.received.filter((m) => /^(cluster|hud)$/.test(m.cmd)).length;
        let saved = saves();
        await sleep(450);
        showOn.pick(3);
        await until('off from the cluster', () => render.cluster === 0 && render.hud === 0 && offShown());
        assert.deepStrictEqual(render.received, [{ cmd: 'cluster', on: '0' }], 'only the cluster off');
        await until('off saved', () => saves() === saved + 1);
        assert.deepStrictEqual(patch.received.slice(-1), [{ cmd: 'cluster', on: 0, profile: GUEST, own: 0 }]);
        render.received.length = 0;
        size.turn(1);
        byName.wocHudLeft.emit('action');
        await sleep(100);
        assert.deepStrictEqual(render.received, [], 'greyed while off: nothing sent');
        await sleep(450);
        showOn.pick(2);
        await until('both from off', () => render.cluster === 1 && render.hud === 1 &&
            showOn.shown() === 'Show on: Cluster and HUD (experimental)' && hudRows().every((e) => e === true) && byName.wocGuide.enabled === true &&
            hudShown(true));
        render.received.length = 0;
        saved = saves();
        await sleep(450);
        showOn.pick(3);
        await until('off from both', () => render.cluster === 0 && render.hud === 0 && offShown());
        assert.deepStrictEqual(render.received, [{ cmd: 'cluster', on: '0' }, { cmd: 'hud', on: '0' }], 'both off');
        await until('off from both saved', () => saves() === saved + 2);
        await sleep(450);
        showOn.pick(0);
        await until('the cluster from off', () => render.cluster === 1 && render.hud === 0 && showOn.shown() === 'Show on: Cluster' &&
            byName.wocGuide.enabled === true && byName.wocMap.text === 'Cluster map: Working');
        render.received.length = 0;
        /* the render on neither (its own configuration): Off shown, a choice to make */
        render.cluster = 0;
        render.announce(render.state, render.reason);
        await until('neither', () => showOn.shown() === 'Show on: Off' && showOn.enabled === true &&
            showOn.cells['1:ItemText'] === 'HUD (experimental)');
        await sleep(450);
        showOn.pick(0);
        await until('the cluster', () => render.cluster === 1 && showOn.shown() === 'Show on: Cluster');
        render.received.length = 0;
        console.log('ok   where the map shows: a drop-down, Cluster by default, each choice through the render and patchd, the HUD on first, ' +
            'Off for neither, the HUD\'s rows and the turn box greyed then; the HUD\'s rows only while Show on includes the HUD; ' +
            'the HUD: off by default with its size and position greyed; ' +
            'the size slider, Position and Keep HUD map over BMW\'s pop-ups change it, the checkbox greyed for a render without it; ' +
            'Disabled after errors greys them; why the HUD map is not shown on its row and at the end of the map\'s line, no new row');

        /* ---- own settings per driver profile ---- */
        sessionUser = 'a1b2c3d4-0000-4000-8000-000000000001';
        await until('driver A: enabled, unticked', () => sync.profile === sessionUser && own.enabled === true && own.selected === false);
        await sleep(450);
        own.ticks.length = 0;
        own.press();
        await until('ticked', () => patch.received.some((m) => m.cmd === 'profile-own' && m.id === sessionUser && m.on === 1) &&
            own.selected === true && own.enabled === true);
        await sleep(100);
        assert(own.ticks.every((v) => v === true), `ticked from the press on, never unticked meanwhile: ${JSON.stringify(own.ticks)}`);
        await sleep(450);
        showOn.pick(1);
        await until('A: the HUD alone, saved', () => render.hud === 1 && render.cluster === 0 && showOn.shown() === 'Show on: HUD (experimental)' &&
            patch.map.hud === 1 && patch.map.cluster === 0);
        sessionUser = 'a1b2c3d4-0000-4000-8000-000000000002';
        await until('B, without its own: the shared settings, the cluster', () => render.cluster === 1 && render.hud === 0 &&
            showOn.shown() === 'Show on: Cluster' && own.selected === false && own.enabled === true && hudShown(false));
        sessionUser = 'a1b2c3d4-0000-4000-8000-000000000001';
        await until('A again: its HUD, ticked', () => render.hud === 1 && render.cluster === 0 && showOn.shown() === 'Show on: HUD (experimental)' &&
            own.selected === true && hudShown(true));
        /* patchd put B's settings in effect before A's page write reached it
         * (the profile sync racing the page): refused, nothing saved, the
         * render back to the stored settings, the profile told again */
        const aOwn = JSON.stringify(patch.own[sessionUser]), shared = JSON.stringify(patch.shared);
        patch.current = 'a1b2c3d4-0000-4000-8000-000000000002';
        patch.active = null;
        patch.map = patch.shared;
        const toldBefore = patch.count('profile');
        await sleep(450);
        showOn.pick(3);
        await until('refused: the render back to the stored settings, A told again and its own on the render', () =>
            patch.count('profile') > toldBefore && patch.current === sessionUser && render.hud === 1 && render.cluster === 0 &&
            showOn.shown() === 'Show on: HUD (experimental)');
        assert(mapWrites().slice(-1)[0].profile === sessionUser && mapWrites().slice(-1)[0].own === 1, 'the write named A\'s own settings');
        assert(render.received.some((m) => m.cmd === 'hud' && m.on === '0'), 'the render had taken the pick');
        assert.strictEqual(JSON.stringify(patch.own[sessionUser]), aOwn, 'A\'s own settings unchanged');
        assert.strictEqual(JSON.stringify(patch.shared), shared, 'the shared settings unchanged');
        console.log('ok   a page write patchd refuses (another driver profile in effect): nothing saved, the render back to the ' +
            'stored settings, the profile told again');
        await sleep(450);
        own.press();
        await until('unticked: the shared settings back', () => own.selected === false && own.enabled === true && render.cluster === 1 &&
            render.hud === 0 && showOn.shown() === 'Show on: Cluster');
        const told = patch.count('profile');
        sessionUser = '';
        await until('empty reads: greyed, the line shown', () => own.enabled === false && showOn.enabled === false &&
            byName.wocProfileStatus.visible === true);
        assert(patch.count('profile') === told && showOn.shown() === 'Show on: Cluster', 'empty reads tell patchd nothing and keep what is shown');
        sessionUser = 'a1b2c3d4-0000-4000-8000-000000000001';
        await until('read again: enabled, the line hidden', () => own.enabled === true && showOn.enabled === true &&
            byName.wocProfileStatus.visible === false);
        render.received.length = 0;
        console.log('ok   Own settings for this driver: greyed until a profile is read; ticked, the profile keeps its own map settings; ' +
            'a switch moves the render to the other profile\'s or the shared settings; unticked, the shared ones back; empty reads grey the page under the line until the profile reads again');

        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: false });
        await until('sockets closed', () => render._clients.size === 0 && patch._clients.size === 0);
        console.log('ok   hiding the page closes both sockets');

        render.stream(false);
        patch.announce('patched', 'high', null);
        /* the render shows other settings than the ones stored for the driver
         * in effect (the shared ones, on the cluster): the page opened, it is
         * moved to them */
        render.cluster = 0;
        render.hud = 1;
        render.received.length = 0;
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: true });
        await until('page reads the current state', () => status.text === 'Status: Patched' &&
            byName.wocMapDetail.text === 'Details: Waiting for the phone' &&
            byName.wocMap.text === 'Cluster map: Waiting for the map — open it in CarPlay');
        await until('the stored settings on the render and the page', () => render.cluster === 1 && render.hud === 0 &&
            showOn.shown() === 'Show on: Cluster');
        console.log('ok   the More page opened: the render moved to the settings stored for the driver profile in effect');

        /* a driver switch while the app is in the background, its poll not
         * yet come: back in focus, the page loads the new driver's stored
         * settings at once */
        const B = 'a1b2c3d4-0000-4000-8000-000000000002';
        patch.own[B] = { cluster: 0, hud: 1, hud_width_pct: 0, hud_offset_x: 0, hud_offset_y: 0, hud_keep_shown: 0 };
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: false });
        await until('hidden', () => render._clients.size === 0 && patch._clients.size === 0);
        sync._pollMs = 600000;
        await until('no read on its way', () => !sync._polling);
        clearTimeout(sync._timer);
        sessionUser = B;
        const t0 = Date.now();
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: true });
        await until('B\'s own settings: the HUD alone', () => sync.profile === B && render.hud === 1 && render.cluster === 0 &&
            showOn.shown() === 'Show on: HUD (experimental)' && showOn.enabled === true);
        assert(Date.now() - t0 < 1500, `at once, not at a poll: ${Date.now() - t0} ms`);
        console.log('ok   back in focus after a driver switch in the background: the new driver\'s stored settings at once');
        /* the main page leaves the render alone; from it to the More page after a driver switch, its poll not yet come:
         * the More page loads that driver's stored settings at once */
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: false });
        await sleep(50);
        byName.ST_OnlineApps_WazeCluster.emit('visible', { visible: true });
        await until('the main page, the render\'s control socket given back', () => render._clients.size === 0 && patch._clients.size === 1);
        await until('no read on its way', () => !sync._polling);
        clearTimeout(sync._timer);
        sessionUser = 'a1b2c3d4-0000-4000-8000-000000000001';
        await sleep(200);
        assert(sync.profile === B && render.hud === 1 && render.cluster === 0, 'the main page: the render as it was');
        const t1 = Date.now();
        byName.ST_OnlineApps_WazeCluster.emit('visible', { visible: false });
        await sleep(50);
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: true });
        await until('A\'s settings once the More page shows', () => sync.profile === sessionUser && render.cluster === 1 && render.hud === 0 &&
            showOn.shown() === 'Show on: Cluster');
        assert(Date.now() - t1 < 1500, `at once, not at a poll: ${Date.now() - t1} ms`);
        console.log('ok   from the main page to the More page after a driver switch: that driver\'s stored settings at once');
        sessionUser = 'a1b2c3d4-0000-4000-8000-000000000001';
        sync._pollMs = 20;
        sync.load();
        await until('A again', () => sync.profile === sessionUser && render.cluster === 1 && hudShown(false));
        console.log('ok   a page opened again reads the render\'s current state');
        /* a pick on the More page, then Back to the main page while the driver profile's check before its write still
         * runs: shown and saved for that driver all the same, then the render's control socket given back */
        await sleep(450);
        sessionMs = 300;
        const writesA = mapWrites().length;
        showOn.pick(2);
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: false });
        byName.ST_OnlineApps_WazeCluster.emit('visible', { visible: true });
        await until('both, saved for A, then the main page\'s sockets alone', () => render.cluster === 1 && render.hud === 1 &&
            patch.map.hud === 1 && render._clients.size === 0 && patch._clients.size === 1);
        assert.deepStrictEqual(mapWrites().slice(writesA), [{ cmd: 'hud', on: 1, profile: sessionUser, own: 0 }], 'the pick\'s write, for A');
        sessionMs = 0;
        byName.ST_OnlineApps_WazeCluster.emit('visible', { visible: false });
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: true });
        await until('the More page: both', () => render._clients.size === 1 && showOn.shown() === 'Show on: Cluster and HUD (experimental)' &&
            showOn.enabled === true);
        await sleep(450);
        showOn.pick(0);
        await until('the cluster alone again', () => render.cluster === 1 && render.hud === 0 && patch.map.hud === 0 && hudShown(false) &&
            showOn.shown() === 'Show on: Cluster');
        console.log('ok   a pick on the More page, Back to the main page while the driver profile is checked before its write: shown ' +
            'and saved all the same, then the render\'s control socket given back');

        /* The patch the install wrote, from the daemon: its line, Patch
         * hidden, Remove patch and the restart offered on both pages. */
        patch.pending = 'apply';
        patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
        await until('pending on screen', () => status.text === 'Status: Patched after restart' &&
            byName.wocMap.text === 'Cluster map: Restart iDrive to finish' && byName.wocMapDetail.text === 'Details: Waiting for the phone' &&
            byName.wocEnable.enabled === false && byName.wocDisable.enabled === true && byName.wocEnable.visible === false &&
            byName.wocDisable.visible === true && byName.wocFix.visible === false &&
            byName.wocRestart.visible === true && byName.wocRestart.enabled === true && byName.wocRestart2.visible === true &&
            byName.wocRestart2.enabled === true);
        table('a patch waiting for the restart', MAIN_ALWAYS.concat(['wocRestart', 'wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocRestart2', 'wocAaMore'], CHECKS));
        console.log('ok   a pending patch from the daemon: its line, Patch hidden, Remove patch and the restart offered on both pages');

        /* Before the head-unit start that starts the daemon: from the marker, on the main page. */
        byName.ST_OnlineApps_WazeClusterMore.emit('visible', { visible: false });
        await until('closed', () => patch._clients.size === 0 && render._clients.size === 0);
        await patch.close();
        fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply' }) + '\n');
        byName.ST_OnlineApps_WazeCluster.emit('visible', { visible: true });
        await until('pending from the marker', () => status.text === 'Status: Patched after restart' &&
            byName.wocMap.text === 'Cluster map: Connects after a restart' &&
            byName.wocEnable.enabled === false && byName.wocDisable.enabled === false && byName.wocRestart.visible === false &&
            byName.wocEnable.visible === false && byName.wocDisable.visible === false && byName.wocFix.visible === false &&
            byName.wocAaStatus.text === 'Status: Unavailable');
        console.log('ok   installed, the daemon not yet running: the marker\'s pending patch, every button gone');

        /* The daemon up with the pending patch: the restart press reboots once. */
        patch = new FakePatch(PSOCK);
        await patch.listen();
        patch.pending = 'apply';
        patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
        await until('restart offered', () => byName.wocRestart.visible === true && byName.wocRestart.enabled === true &&
            byName.wocRestartStatus.visible === false && byName.wocRestart2.visible === true && byName.wocRestartStatus2.visible === false);
        /* NSM does not take it: the reason on the restart's lines, CarPlay's line as it was */
        patch.rebootFails = 'refused';
        byName.wocRestart.emit('action');
        await until('failed on screen', () => byName.wocRestartStatus.text === 'Restart: Failed, not accepted' &&
            byName.wocRestartStatus.visible === true && byName.wocRestartStatus2.text === 'Restart: Failed, not accepted' &&
            byName.wocRestartStatus2.visible === true && status.text === 'Status: Patched after restart' && byName.wocRestart.enabled === true);
        table('a restart failed', MAIN_ALWAYS.concat(['wocRestart', 'wocRestartStatus', 'wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocDisable', 'wocRestart2', 'wocRestartStatus2', 'wocAaMore'], CHECKS));
        console.log('ok   a failed restart: its reason on the restart\'s own lines, CarPlay\'s line unchanged, the button back');
        patch.rebootFails = null;
        await sleep(450);
        byName.wocRestart2.emit('action');
        await until('rebooted once more', () => patch.reboots === 2);
        await until('restarting on screen', () => byName.wocRestartStatus.text === 'Restart: In progress' && byName.wocRestart.enabled === false &&
            byName.wocRestartStatus2.text === 'Restart: In progress' && byName.wocRestart2.enabled === false &&
            status.text === 'Status: Patched after restart');
        await sleep(450);
        byName.wocRestart.emit('action');
        byName.wocRestart2.emit('action');
        await sleep(100);
        assert.strictEqual(patch.count('reboot'), 2, 'a greyed button pressed sends nothing');
        console.log('ok   pressing either page\'s restart button restarts the unit once; pressed again while greyed, nothing');

        /* CarPlay's Wi-Fi band: its row on the More page while patchd knows
         * it, the line on the main page on 2.4 GHz only, neither without patchd. */
        const wifi = byName.wocWifi, hint = byName.wocWifiHint;
        assert.deepStrictEqual([wifi.visible, hint.visible], [false, false], 'no band: neither row');
        patch.setWifi({ band: '5', iface: 'p2p-wlan0-0', freq: 5785 });
        await until('5 GHz', () => wifi.visible === true && wifi.text === 'CarPlay Wi-Fi: 5 GHz' && hint.visible === false);
        assert(/^[A-Z][A-Za-z -]+: [0-9]/.test(wifi.text), 'CarPlay Wi-Fi as Name: Value');
        patch.setWifi({ band: '2.4', iface: 'p2p-wlan0-1', freq: 2462 });
        await until('2.4 GHz', () => wifi.text === 'CarPlay Wi-Fi: 2.4 GHz' && wifi.visible === true && hint.visible === true &&
            hint.text === 'Audio may cut out. On your iPhone, turn Wi-Fi off and on.');
        table('2.4 GHz, a restart under way', MAIN_ALWAYS.concat(['wocRestart', 'wocRestartStatus', 'wocWifiHint', 'wocMore']),
            GENERAL.concat(['wocHeadCarPlay', 'wocStatus', 'wocWifi', 'wocRestart2', 'wocRestartStatus2', 'wocAaMore'], CHECKS));
        patch.setWifi({ band: '6', iface: 'p2p-wlan0-1', freq: 5955 });
        await until('a band the app does not know', () => wifi.visible === false && hint.visible === false);
        patch.setWifi({ band: '2.4', iface: 'p2p-wlan0-1', freq: 2462 });
        await until('2.4 GHz again', () => wifi.visible === true && hint.visible === true);
        patch.setWifi(null);
        await until('unknown', () => wifi.visible === false && hint.visible === false);
        console.log('ok   CarPlay Wi-Fi: 5 GHz alone, 2.4 GHz with the line on the main page; neither while the band is unknown');

        /* Through every state above, only the rows of CONDITIONAL came or
         * went, and each button was greyed and enabled in place. */
        assert.deepStrictEqual([...shownOrHidden].sort(), Object.keys(CONDITIONAL).sort(),
            'the rows shown and hidden: exactly those of the visibility table');
        Object.values(UI.containers).forEach((c) => Object.values(c.components)
            .filter((d) => !(d.name in CONDITIONAL) && d.type !== 'title')
            .forEach((d) => assert.strictEqual(byName[d.name].visible, true, `${d.name} stays on its page`)));
        ['wocEnable', 'wocDisable', 'wocFix', 'wocAaEnable', 'wocAaDisable', 'wocAaZoomOut', 'wocAaZoomIn', 'wocAaCard', 'wocGuide', 'wocShowOn',
            'wocProfile', 'wocHudSize', 'wocHudLeft', 'wocHudCentre', 'wocHudKeep', 'wocRestart', 'wocRestart2', 'wocTurnCard', 'wocTurnCardShow',
            'wocMirror', 'wocMirrorCrop', 'wocMirrorFps', 'wocMirrorTest', 'wocSnapshot', 'wocHudTurn'].concat(MIRROR_TUNE.slice(1))
            .forEach((n) => assert.deepStrictEqual([...byName[n].enabledSeen].sort(), [false, true], `${n} greyed and enabled in place`));
        const valueRow = /^[A-Z][A-Za-z ]+: [A-Z0-9—]/;
        ['wocStatus', 'wocAaStatus', 'wocAaZoom', 'wocMap', 'wocMapDetail', 'wocHud', 'wocHudSize', 'wocHudPos', 'wocRestartStatus', 'wocRestartStatus2',
            'wocMirrorStatus', 'wocMirrorDetail', 'wocSnapshotStatus', 'wocHudTurnStatus', 'wocMirrorTune']
            .forEach((n) => assert(valueRow.test(byName[n].text), `${n}: "${byName[n].text}" as Name: Value`));
        console.log('ok   only the rows of the visibility table came or went; the buttons were greyed and enabled in place; ' +
            'info rows as Name: Value');

        /* ---- the More page and the Logs page ---- */
        const lserver = new FakeLogs(LSOCK);
        await lserver.listen();
        const main = byName.ST_OnlineApps_WazeCluster;
        const morePage = byName.ST_OnlineApps_WazeClusterMore;
        const logsState = byName.ST_OnlineApps_WazeClusterLogs;
        /* back to the main page first: the render's control socket given back, patchd's kept */
        morePage.emit('visible', { visible: false });
        await sleep(50);
        main.emit('visible', { visible: true });
        const connectionsBefore = render.connections;
        await until('the main page: the render\'s control socket given back', () => render._clients.size === 0 && patch._clients.size === 1 &&
            !OnlineApp.instance._control.connectedRender());
        const inactiveBefore = inactiveReports;
        byName.wocMore.emit('action');
        await until('More opened', () => rhmi.opened.indexOf('ST_OnlineApps_WazeClusterMore') >= 0);
        main.emit('visible', { visible: false });
        await sleep(100);
        morePage.emit('visible', { visible: true });
        await sleep(900);
        assert.strictEqual(inactiveReports, inactiveBefore, 'moving to the More page keeps the app shown');
        assert(patch._clients.size === 1 && render._clients.size === 1, 'and its sockets open, the render\'s control socket too');
        assert.strictEqual(render.connections, connectionsBefore + 1, 'one connection to the render for the More page');
        assert.strictEqual(lserver._clients.size, 0, 'no logs socket on the More page');
        console.log('ok   More opens the More page; the app stays shown, its sockets open while it shows, the render\'s control socket too; ' +
            'the main page gives that one back');
        await until('the Logs button', () => byName.wocLogs.visible === true);
        byName.wocLogs.emit('action');
        await until('Logs opened', () => rhmi.opened.indexOf('ST_OnlineApps_WazeClusterLogs') >= 0);
        await until('capture on the Logs page', () => byName.wocCapture.text === 'Start capture' &&
            byName.wocCaptureStatus.text === 'Capture: Unavailable');
        morePage.emit('visible', { visible: false });
        await sleep(100);
        logsState.emit('visible', { visible: true });
        await until('logs socket open', () => lserver._clients.size === 1);
        await sleep(900);
        assert.strictEqual(inactiveReports, inactiveBefore, 'moving to the Logs page keeps the app shown');
        assert.strictEqual(patch._clients.size, 1, 'and its sockets open');
        assert.strictEqual(render._clients.size, 0, 'the Logs page gives the render\'s control socket back');
        await until('logs state shown', () => byName.wocLogsStatus.text === 'Saved logs: None' &&
            byName.wocLogsUrl.text === `Address: ${lserver.url}` && byName.wocLogsSave.enabled === true);
        const qr1 = byName.wocLogsQr.text;
        assert(qr1 && rhmi.handles.has(qr1), 'the QR code shown through a resource handle');
        assert.deepStrictEqual(fs.readFileSync(qr1).slice(0, 8), Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]));
        assert.strictEqual(fs.statSync(qr1).mode & 0o777, 0o644, 'the HMI reads it');
        console.log('ok   Logs opens the Logs page from More; the app stays shown; the page shows the address and its QR code');

        byName.wocLogsSave.emit('action');
        ['wocCaptureStatus', 'wocLogsStatus', 'wocLogsUrl'].forEach((n) => assert(/^[A-Z][a-z ]+: [A-Z0-9h]/.test(byName[n].text), byName[n].text));
        await until('saved', () => byName.wocLogsStatus.text === 'Saved logs: 1' &&
            /^woc-logs-\d{8}T\d{6}Z\.tar\.gz · 412 KB$/.test(byName.wocLogsRow1.text));
        assert.strictEqual(lserver.count('save'), 1);
        assert.strictEqual(byName.wocLogsRow2.text, '');
        console.log('ok   Save logs saves once and lists the archive');

        lserver.url = 'http://172.16.222.97:8475/fedcba9876543210fedcba9876543210/';
        lserver.announce();
        await until('a new QR code', () => byName.wocLogsUrl.text === `Address: ${lserver.url}` && byName.wocLogsQr.text !== qr1);
        await until('the old one gone', () => !fs.existsSync(qr1) && !rhmi.handles.has(qr1));
        lserver.url = null;
        lserver.announce();
        await until('no address', () => byName.wocLogsUrl.text === 'Address: Wi-Fi hotspot off');
        const blank = byName.wocLogsQr.text;
        await until('blank code', () => rhmi.handles.has(blank) && fs.existsSync(blank));
        console.log('ok   a new address gets a new QR code, the old one removed; no address: a blank one');

        /* an overlay takes the screen (ROOT_APP gone) and gives it back; the
         * Logs page says nothing of its own */
        lserver.url = 'http://172.16.222.97:8475/0123456789abcdef0123456789abcdef/';
        lserver.announce();
        rhmi.emit('applicationStackChanged', { OVERLAY: 1 });
        await until('hidden: logs socket closed', () => lserver._clients.size === 0);
        rhmi.emit('applicationStackChanged', { ROOT_APP: 1 });
        await until('back: logs socket open', () => lserver._clients.size === 1 && byName.wocLogsUrl.text === `Address: ${lserver.url}` &&
            byName.wocLogsStatus.text !== 'Saved logs: Connecting…');
        console.log('ok   back from an overlay on the Logs page, the logs socket opens again');

        /* back to More, then to the main page */
        logsState.emit('visible', { visible: false });
        morePage.emit('visible', { visible: true });
        await until('logs socket closed', () => lserver._clients.size === 0);
        rhmi.emit('applicationStackChanged', { OVERLAY: 1 });
        await sleep(50);
        rhmi.emit('applicationStackChanged', { ROOT_APP: 1 });
        await sleep(200);
        assert.strictEqual(lserver._clients.size, 0, 'back on the More page: no logs socket');
        assert.strictEqual(patch._clients.size, 1, 'the More page keeps the sockets');
        await until('back on the More page: the render\'s control socket again', () => render._clients.size === 1);
        morePage.emit('visible', { visible: false });
        main.emit('visible', { visible: true });
        await sleep(900);
        assert.strictEqual(patch._clients.size, 1, 'back on the main page: patchd\'s socket open');
        assert.strictEqual(render._clients.size, 0, 'and the render\'s control socket given back');

        /* left from the Logs page, launched again from the tile: the main
         * page, no logs socket (which would start the page server) */
        byName.wocMore.emit('action');
        main.emit('visible', { visible: false });
        morePage.emit('visible', { visible: true });
        byName.wocLogs.emit('action');
        morePage.emit('visible', { visible: false });
        logsState.emit('visible', { visible: true });
        await until('on the Logs page', () => lserver._clients.size === 1);
        rhmi.emit('applicationStackChanged', { OTHER_APP: 1 });
        await until('left: logs socket closed', () => lserver._clients.size === 0);
        rhmi.emit('applicationStackChanged', { ROOT_APP: 1 });
        OnlineApp.instance.emit('entryPointExecute', APP_JSON.application.entryPoints[0].uuid);
        await sleep(400);
        assert.strictEqual(lserver._clients.size, 0, 'a tile launch opens no logs socket');
        assert.strictEqual(patch._clients.size, 1, 'the main page\'s sockets are open');
        assert.strictEqual(render._clients.size, 0, 'and no render control socket');
        console.log('ok   launched from the tile after leaving on the Logs page: the main page, no logs socket');
        assert.strictEqual(patch._clients.size, 1, 'the main page keeps its sockets');
        console.log('ok   leaving the Logs page closes the logs socket');

        /* the display language: every row in its words, English for a word it lacks */
        assert.deepStrictEqual(hmiContexts, ['de.bmw.infotainment.hmi.hmicontext.HMIContext HMI_CID'], 'HMIContext HMI_CID followed');
        const de = require('../src/locales.js').find((l) => l.code === 'de');
        const deWords = de.words;
        de.words = { Patch: 'Patchen', 'Remove patch': 'Patch entfernen', General: 'Allgemein', 'Save logs': 'Logs speichern',
            'Status: {0}': 'Zustand: {0}', 'Saved logs: {0}': 'Gespeicherte Logs: {0}', "Hide BMW's turn box": 'BMW-Abbiegebox ausblenden',
            'HUD map: {0}': 'Karte im HUD: {0}', 'Show on': 'Anzeigen auf', 'HUD (experimental)': 'HUD (experimentell)', 'Move left': 'Nach links',
            'More: Android Auto, drivers, logs': 'Mehr: Android Auto, Fahrer, Protokolle' };
        const before = ['wocStatus', 'wocAaStatus', 'wocMap', 'wocLogsStatus', 'wocHud', 'wocMapDetail'].map((n) => byName[n].text);
        displayLanguage('DEUTSCH');
        await until('German', () => byName.wocEnable.text === 'Patchen' && byName.wocFix.text === 'Patchen' &&
            byName.wocAaDisable.text === 'Patch entfernen' && byName.wocHeadGeneral.text === 'Allgemein' &&
            byName.wocLogsSave.text === 'Logs speichern' && byName.wocMore.text === 'Mehr: Android Auto, Fahrer, Protokolle' &&
            byName.wocGuide.text === 'BMW-Abbiegebox ausblenden' && byName.wocStatus.text === before[0].replace(/^Status:/, 'Zustand:') &&
            byName.wocAaStatus.text === before[1].replace(/^Status:/, 'Zustand:') && byName.wocLogsStatus.text.startsWith('Gespeicherte Logs: ') &&
            byName.wocHud.text === before[4].replace(/^HUD map:/, 'Karte im HUD:') && byName.wocShowOn.cells.HeaderText === 'Anzeigen auf' &&
            byName.wocShowOn.cells['1:ItemText'] === 'HUD (experimentell)' && byName.wocShowOn.cells['0:ItemText'] === 'Cluster' &&
            byName.wocHeadHud.text === 'HUD (experimentell)' && byName.wocHudLeft.text === 'Nach links');
        assert.strictEqual(byName.wocMap.text, before[2], 'a word German lacks: its English');
        assert.strictEqual(byName.wocMapDetail.text, before[5], 'a word German lacks: its English');
        assert.strictEqual(byName.wocAaZoomIn.text, 'Zoom in', 'a word German lacks: its English');
        assert.strictEqual(byName.wocPointer.text, 'Map settings: Cat Clusters \u203a Map', 'a word German lacks: its English');
        de.words = deWords;
        /* Russian, as locales/ru.json has it */
        assert.deepStrictEqual([before[2], before[5]], ['Cluster map: Restart iDrive to finish', 'Details: Off'], 'the lines before the change');
        displayLanguage('RUSSISCH');
        await until('Russian', () => byName.wocMap.text === 'Карта на приборах: нужен перезапуск iDrive' &&
            byName.wocShowOn.cells.HeaderText === 'Показывать на' && byName.wocGuide.text === 'Скрыть подсказки поворотов BMW' &&
            byName.wocFix.text === 'Подключить карту' && byName.wocEnable.text === 'Подключить карту' &&
            byName.wocDisable.text === 'Отключить карту' && byName.wocRestart.text === 'Перезапустить iDrive' &&
            byName.wocRestart2.text === 'Перезапустить iDrive' && byName.wocMore.text === 'Ещё: Android Auto, водители, журналы' &&
            byName.wocPointer.text === 'Настройки карты — в Cat Clusters \u203a Карта' &&
            byName.wocHeadGeneral.text === 'Карта на приборах' && byName.wocHeadHud.text === 'HUD (экспериментально)' &&
            byName.wocAaMore.text === 'Android Auto: показать' && byName.wocHeadChecks.text === 'Для проверки' &&
            byName.wocLogs.text === 'Журналы' && byName.wocStatus.text === 'Состояние: подключится после перезапуска' &&
            byName.wocRestartStatus.text === 'Перезапуск: выполняется' && byName.wocMapDetail.text === 'Подробно: Выкл.' &&
            byName.wocMirror.cells.HeaderText === 'На приборах' && byName.wocMirror.cells['0:ItemText'] === '—' &&
            byName.wocMirror.cells['1:ItemText'] === 'Копия экрана CarPlay' && byName.wocHeadMirror.text === 'Копия экрана (экспериментально)' &&
            byName.wocMirrorStatus.text === 'Копия экрана: —' && byName.wocMirrorCrop.text === 'Обрезка: —' &&
            byName.wocMirrorFps.text === 'Частота: —' && byName.wocMirrorTest.text === 'Проверить без CarPlay (15 мин)' &&
            byName.wocMirrorDetail.text === 'Копия: —' && byName.wocMirrorTune.text === 'Масштаб: —, сдвиг: —' &&
            byName.wocMirrorLarger.text === 'Крупнее' && byName.wocMirrorSmaller.text === 'Мельче' && byName.wocMirrorHigher.text === 'Выше' &&
            byName.wocMirrorLower.text === 'Ниже' && byName.wocMirrorReset.text === 'Сбросить' &&
            byName.wocHudTurn.text === 'Стрелка поворота на HUD' && byName.wocHudTurnStatus.text === 'Стрелка на HUD: —' &&
            byName.wocSnapshot.text === 'Снимок центрального экрана' &&
            byName.wocSnapshotNote.text === 'В снимок попадёт всё, что на экране' && byName.wocSnapshotStatus.text === 'Снимок: —');
        displayLanguage('ENGLISCH__US');
        await until('English again', () => byName.wocEnable.text === 'Patch' && byName.wocHeadGeneral.text === 'General' &&
            byName.wocLogsSave.text === 'Save logs' && byName.wocGuide.text === "Hide BMW's turn box" && byName.wocStatus.text === before[0] &&
            byName.wocHud.text === before[4] && byName.wocHudLeft.text === 'Move left' && byName.wocMap.text === before[2] &&
            byName.wocMore.text === 'More: Android Auto, drivers, logs' && byName.wocPointer.text === 'Map settings: Cat Clusters \u203a Map');
        console.log('ok   a display language change writes every row of every page again in its words, English for a word it lacks; ' +
            'Russian as locales/ru.json has it');
        await lserver.close();
    } finally {
        await render.close();
        await patch.close();
        [RSOCK, PSOCK, PENDING, LSOCK, SFILE, `${SFILE}.tmp`].forEach((p) => { try { fs.unlinkSync(p); } catch (e) { /* gone */ } });
    }
}

/* The app's sockets keep retrying, so the run ends here. */
main().then(() => {
    console.log('all passed');
    exit(0);
}, (err) => {
    console.log(`FAIL ${err && err.stack}`);
    exit(1);
});
