// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: a simpler main page (the
// map's state in plain words, Show on, the turn box, Patch only when needed, the restart,
// More) and the More page with the rest; Remove patch takes a second press. 2026-12-14,
// DrStranger: the HUD size slider shows the control's step after the SDK's own write; Move
// left and right greyed at the whole width (canMoveHud). 2026-12-14, DrStranger: the copy of the
// centre screen: On the cluster on the main page, the More page's Screen copy (experimental) rows
// and the For checks line (Copy, in three rows), all only with a render that has the copy.
// 2026-12-15, DrStranger: CarPlay's Test variant (a drop-down of patchd's views) with the hint
// under it, and For checks' Snapshot of the centre screen, its note and its line in three rows.
// 2026-12-15, DrStranger: Test variant and its hint gone again; under Screen copy the fine-tune (the
// scale and shift line, Larger, Smaller, Higher, Lower, Reset) while the copy is chosen, with a
// render that has it; under HUD the Turn arrow on the HUD checkbox and its line.
// 2026-12-19, DrStranger: the main page points to Cat Clusters' Map: the map's line, Map settings (where they are), Patch
// and the restart only when needed, the Wi-Fi line and More: Android Auto, drivers, logs; Show on, On the cluster and Hide
// BMW's turn box move to the top of the More page; the render's control socket only while the More page shows (the main
// and Logs pages read the render's status file and talk to patchd alone).
/**
 * robertn_waze_cluster - the control panel for the native
 * waze-on-cluster tool, which puts the CarPlay cluster map on the instrument
 * cluster. It drives the tool entirely from the HMI, so no shell is needed.
 *
 * The main page, one LT_State_Wide list, no section headers, points to Cat
 * Clusters, where the map's settings are: Cluster map (the map in a few
 * plain words, waze_cluster_control.js summary(); no focus), Map settings
 * (Cat Clusters › Map; no focus), Patch (CarPlay's, shown only while its
 * state asks for it: canFix), Restart head unit and the Restart row, the
 * line to turn the iPhone's Wi-Fi off and on (2.4 GHz), and More: Android
 * Auto, drivers, logs, which opens the More page. It takes no render
 * control socket: the map's line comes from the render's status file and
 * patchd (waze_cluster_control.js watch()).
 *
 * The More page (a child of the main page): General with Show on (a
 * drop-down of Cluster, HUD, both and Off; the first row the controller
 * stops on), On the cluster (a drop-down of the phone's map and the copy of
 * the CarPlay screen; shown only while the render has the copy and Show on
 * includes the cluster), the Hide BMW's turn box checkbox (the render's
 * setting; a press asks the render to flip it), the turn card's
 * rows and the line under them (what to change while a cluster setting
 * keeps the card's manoeuvres away; that there is no card while a Cat
 * Clusters theme hosts the map, which greys the card's rows) and Own
 * settings for this driver (profile_sync.js) with its line; Screen copy
 * (experimental), shown only while the render has the copy: what the copy
 * does, Crop, the fine-tune (the scale and shift line, Larger, Smaller,
 * Higher, Lower and Reset: shown only while the copy is chosen or tested,
 * with a render that has the fine-tune), Frame rate and the test (a press
 * each, sent to the render alone); CarPlay:
 * Status, Patch (shown only while it can act), Remove patch
 * (shown while it can act; the first press only asks for a second within ARM_MS),
 * CarPlay Wi-Fi, and the restart's two rows again; HUD (experimental):
 * HUD map, Keep HUD map over BMW's pop-ups, Turn arrow on the HUD (a
 * checkbox, sent to the render alone) and its line (shown only with a
 * render that draws the arrow), the Size slider, Position with
 * Move left, Move right, Move up, Move down and Centre, all shown only
 * while Show on includes the HUD; Android Auto: show / hide (none where
 * Android Auto is not supported or built in and no patch of ours is left
 * to remove: aaOffered), which shows or hides its
 * Status, Patch, Remove patch (a second press too), Zoom with Zoom out and
 * Zoom in, and the Hide phone's turn card checkbox; For checks: Details
 * (the render's own words), Copy (the render's words about the copy, with
 * the copy only, in three rows: one row shows about 70 characters, the
 * words run to 200), Snapshot of the centre screen (one picture for the
 * logs, sent to the render alone), the line that it holds everything on the
 * screen and the Snapshot line in up to three rows, all only with a render
 * that takes the snapshot, and Logs. While any driver has own settings,
 * Show on and the HUD's checkbox, slider and position buttons are greyed
 * until the driver profile is settled (profile_sync.js), and the line under
 * Own settings says when it cannot be read. Info rows read "Name: Value";
 * every on/off setting is a checkbox; one that cannot act now is greyed,
 * and while patchd runs any operation every operation is. Once patched,
 * the render puts the map on the cluster whenever the phone streams it,
 * with no button.
 *
 * The Logs page (logs_control.js; a child of the More page): Start capture and the Capture row, Save
 * logs and the Saved logs row, the QR code of the address a phone on the
 * car's hotspot downloads the saved archives from, that address, and the
 * archives. The app holds the logs socket while the page is visible; the QR
 * code is a PNG in QR_DIR (RAM), replaced when the address changes.
 *
 * CarPlay's Patch button is enabled for an unpatched or unknown state and Remove
 * patch for a patch, both only with no change pending (waze_cluster_control.js
 * canEnable/canDisable). Android Auto's rows are offered also while one of
 * its changes waits for the next head-unit start, which applies the last:
 * Patch over a waiting Remove patch, Remove patch over a waiting change of
 * the patch, Zoom and the turn card while the patch is planned
 * (canEnableAa, canDisableAa, canZoom, canToggleCard);
 * capture is enabled while the patch daemon is
 * reachable. The app connects patchd's socket while one of its pages is
 * visible, and the render's control socket (one client at a time) only while
 * the More page is the page shown; the main and Logs pages read the render's
 * status file instead. It closes them when it is hidden or the app shuts
 * down; the tools keep running. Moving between its pages hides one before
 * the other shows, so a hide counts only after HIDE_SETTLE_MS, and the
 * sockets follow the page shown last. waze_cluster_control.js holds the
 * protocol.
 *
 * Every word on the pages is in the HMI's display language (src/i18n.js),
 * read from HMIContext at start and on each change, which writes every row
 * again; English until then, and without it. The tile's name and the More
 * and Logs pages' titles are string ids the HMI shows itself (the RHMI text
 * files).
 */
'use strict';

const fs = require('fs');
const os = require('os');
const path = require('path');
const OnlineApp = require('oap-sdk/src/core/OnlineApp.js');
const logging = require('oap-sdk/src/logging/logging');
const someipBuilders = require('oap-sdk/src/someip/someipBuilders');
const i18n = require('./i18n.js');
const { WazeClusterControl, ZOOM_STEP, SHOWN_ON, MIRROR_MODES, MIRROR_DETAIL_ROWS, SNAPSHOT_ROWS } = require('./waze_cluster_control.js');
const { LogsControl, ROWS: LOGS_ROWS } = require('./logs_control.js');
const { ProfileSync, sessionReader } = require('./profile_sync.js');

let qrPngFn = null;
function getQrPng() {
    if (!qrPngFn) {
        qrPngFn = require('./qr.js').qrPng;
    }
    return qrPngFn;
}

const logger = logging.getSDKLogger();

const STATE_NAME = 'ST_OnlineApps_WazeCluster';
const STATUS_NAME = 'wocStatus';
const MAP_NAME = 'wocMap';
const POINTER_NAME = 'wocPointer';
const ENABLE_NAME = 'wocEnable';
const DISABLE_NAME = 'wocDisable';
const RESTART_NAME = 'wocRestart';
const RESTART_STATUS_NAME = 'wocRestartStatus';
const WIFI_NAME = 'wocWifi';
const WIFI_HINT_NAME = 'wocWifiHint';
const AA_STATUS_NAME = 'wocAaStatus';
const AA_ENABLE_NAME = 'wocAaEnable';
const AA_DISABLE_NAME = 'wocAaDisable';
const AA_ZOOM_NAME = 'wocAaZoom';
const AA_ZOOM_OUT_NAME = 'wocAaZoomOut';
const AA_ZOOM_IN_NAME = 'wocAaZoomIn';
const AA_CARD_NAME = 'wocAaCard';
const GUIDE_NAME = 'wocGuide';
const TURN_CARD_NAME = 'wocTurnCard';
const TURN_CARD_SHOW_NAME = 'wocTurnCardShow';
const TURN_CARD_HINT_NAME = 'wocTurnCardHint';
const HEAD_GENERAL_NAME = 'wocHeadGeneral';
const HEAD_HUD_NAME = 'wocHeadHud';
const HUD_NAME = 'wocHud';
const HUD_KEEP_NAME = 'wocHudKeep';
const SHOW_ON_NAME = 'wocShowOn';
const PROFILE_NAME = 'wocProfile';
const PROFILE_STATUS_NAME = 'wocProfileStatus';
const HUD_SIZE_NAME = 'wocHudSize';
const HUD_POS_NAME = 'wocHudPos';
const HUD_MOVE_NAMES = { left: 'wocHudLeft', right: 'wocHudRight', up: 'wocHudUp', down: 'wocHudDown' };
const HUD_CENTRE_NAME = 'wocHudCentre';
const CAPTURE_NAME = 'wocCapture';
const CAPTURE_STATUS = 'wocCaptureStatus';
const LOGS_NAME = 'wocLogs';
const LOGS_STATE = 'ST_OnlineApps_WazeClusterLogs';
const LOGS_SAVE = 'wocLogsSave';
const LOGS_STATUS = 'wocLogsStatus';
const LOGS_QR = 'wocLogsQr';
const LOGS_URL = 'wocLogsUrl';
const LOGS_ROW_NAMES = Array.from({ length: LOGS_ROWS }, (_, i) => `wocLogsRow${i + 1}`);
const MORE_STATE = 'ST_OnlineApps_WazeClusterMore';
const MORE_NAME = 'wocMore';
const FIX_NAME = 'wocFix';
const RESTART2_NAME = 'wocRestart2';
const RESTART_STATUS2_NAME = 'wocRestartStatus2';
const HEAD_CARPLAY_NAME = 'wocHeadCarPlay';
const HEAD_AA_NAME = 'wocHeadAa';
const AA_MORE_NAME = 'wocAaMore';
const HEAD_CHECKS_NAME = 'wocHeadChecks';
const MAP_DETAIL_NAME = 'wocMapDetail';
/* The copy of the centre screen: the main page's choice, and the More page's rows (shown only while the
 * render has the copy; the choice also only while Show on includes the cluster). */
const MIRROR_NAME = 'wocMirror';
const HEAD_MIRROR_NAME = 'wocHeadMirror';
const MIRROR_STATUS_NAME = 'wocMirrorStatus';
const MIRROR_CROP_NAME = 'wocMirrorCrop';
const MIRROR_FPS_NAME = 'wocMirrorFps';
const MIRROR_TEST_NAME = 'wocMirrorTest';
/* the render's words about the copy, in MIRROR_DETAIL_ROWS rows (waze_cluster_control.js mirrorDetailRows) */
const MIRROR_DETAIL_NAMES = Array.from({ length: MIRROR_DETAIL_ROWS }, (_, i) => `wocMirrorDetail${i ? i + 1 : ''}`);
const MIRROR_ROW_NAMES = [HEAD_MIRROR_NAME, MIRROR_STATUS_NAME, MIRROR_CROP_NAME, MIRROR_FPS_NAME, MIRROR_TEST_NAME].concat(MIRROR_DETAIL_NAMES);
/* the copy's fine-tune: its line and buttons, shown only while the copy is chosen with a render that has it */
const MIRROR_TUNE_NAME = 'wocMirrorTune';
const MIRROR_ZOOM_NAMES = { larger: 'wocMirrorLarger', smaller: 'wocMirrorSmaller' };
const MIRROR_SHIFT_NAMES = { up: 'wocMirrorHigher', down: 'wocMirrorLower' };
const MIRROR_RESET_NAME = 'wocMirrorReset';
const MIRROR_TUNE_NAMES = [MIRROR_TUNE_NAME].concat(Object.values(MIRROR_ZOOM_NAMES), Object.values(MIRROR_SHIFT_NAMES), [MIRROR_RESET_NAME]);
/* the HUD's turn arrow: its checkbox and line, among the HUD's rows, shown only with a render that draws it */
const HUD_TURN_NAME = 'wocHudTurn';
const HUD_TURN_STATUS_NAME = 'wocHudTurnStatus';
/* the snapshot of the centre screen under For checks: the button, its note and its line in SNAPSHOT_ROWS rows */
const SNAPSHOT_NAME = 'wocSnapshot';
const SNAPSHOT_NOTE_NAME = 'wocSnapshotNote';
const SNAPSHOT_STATUS_NAMES = Array.from({ length: SNAPSHOT_ROWS }, (_, i) => `wocSnapshotStatus${i ? i + 1 : ''}`);
/* The More page's HUD rows, shown only while Show on includes the HUD; Android
 * Auto's, shown only while unfolded (Patch and Remove patch also only while they act). */
const HUD_ROW_NAMES = [HEAD_HUD_NAME, HUD_NAME, HUD_KEEP_NAME, HUD_SIZE_NAME, HUD_POS_NAME]
    .concat(Object.values(HUD_MOVE_NAMES), [HUD_CENTRE_NAME]);
const AA_ROW_NAMES = [HEAD_AA_NAME, AA_STATUS_NAME, AA_ZOOM_NAME, AA_ZOOM_OUT_NAME, AA_ZOOM_IN_NAME, AA_CARD_NAME];
const ROW_CHARS = 90;
const PRESS_DEDUPE_MS = 400;
/* Remove patch: how long after its first press a second one turns the map off. */
const ARM_MS = 5000;
const HIDE_SETTLE_MS = 800;
const LANG_INIT_WAIT_MS = 150;
const HMI_CONTEXT = ['de.bmw.infotainment.hmi.hmicontext.HMIContext', 'HMI_CID'];
const { t } = i18n;
const QR_DIR = path.join(fs.existsSync('/dev/shm') ? '/dev/shm' : os.tmpdir(),
    `robertn_waze_cluster_qr_${typeof process.getuid === 'function' ? process.getuid() : 'x'}`);

/* A line as one row: no line breaks, at most ROW_CHARS characters. */
function oneRow(line) {
    const flat = line.replace(/\s+/g, ' ');
    return flat.length > ROW_CHARS ? `${flat.slice(0, ROW_CHARS - 1)}…` : flat;
}

/* RHMI event values arrive as booleans, or as 1/0 on some HMIs. */
function isTrue(raw) {
    return raw === true || raw === 'true' || raw === 1 || raw === '1';
}

class WazeClusterApp extends OnlineApp {
    constructor() {
        super();
        this._state = null;
        this._rhmiReady = false;
        this._components = {};
        this._actionById = {};
        this._lastPress = {};
        this._written = {};
        this._visible = false;
        this._pages = { main: false, more: false, logs: false };
        this._shownPage = 'main';   /* the page last shown, which shows again when the app does */
        this._hideTimer = null;
        this._armed = {};           /* Remove patch pressed once: its timer, by component name */
        this._aaOpen = false;       /* Android Auto's rows unfolded on the More page, for this run */
        this._hudShown = false;     /* the HUD's rows shown: as Show on last said */
        this._clusterShown = true;  /* Show on includes the cluster: as it last said */
        this._mirrorShown = false;  /* the copy's rows shown: as the render last said whether it has the copy */
        this._tuneShown = false;    /* the copy's fine-tune shown: as the render last said (has it, the copy chosen) */
        this._hudTurnShown = false; /* the HUD's turn arrow shown: as the render last said whether it draws it */
        this._snapshotShown = false; /* the snapshot's rows shown: as the render last said whether it takes one */
        this._qr = { url: undefined, file: null, chain: Promise.resolve() };
        this._sawForeground = false;
        this._shutdownPromise = null;
        this._control = new WazeClusterControl({ log: logger });
        this._control.on('change', () => this._render());
        this._logs = new LogsControl({ log: logger });
        this._logs.on('change', () => this._renderLogs());
        /* the map settings per driver profile, page shown or not */
        this._profiles = new ProfileSync({ control: this._control, log: logger, readProfile: sessionReader(someipBuilders, logger) });
        this._profiles.on('change', () => this._render());
        this._control.setWriteTarget(() => this._profiles.writeTarget(), (w) => this._profiles.confirmWrite(w),
            () => this._profiles.loading());
        this._control.on('refused', () => this._profiles.load());
        this._control.patch.on('connect', () => this._profiles.load());

        this.on('initialized', () => {
            this._appInitialized()
                .catch((err) => logger.error(`robertn_waze_cluster init failed: ${err && err.message}`));
        });
        this.on('shutdown', (reason) => this._handleShutdown(reason));
        this.on('error', (err) => logger.warn(`OnlineApp error: ${err && err.message}`));
        this.on('entryPointExecute', (uuid) => this._onEntryPointExecute(uuid));
        this.on('changeVisibility', (data) => {
            if (data && data.visible === false) {
                this._setVisible(false);
            }
        });
    }

    _appInitialized() {
        logger.info(`robertn_waze_cluster ${this.getAppId()} v${this._packageJson.version} starting`);
        this._profiles.start();
        if (!this.rhmiApplication) {
            logger.info('no RhmiApplication for this start reason; initializing without a screen');
            return this.initialized();
        }
        const foregroundStart = this._startedForeground();
        const langReady = this._setupLanguage();
        return this._setupRhmi(langReady)
            .then(() => this._registerEntryPoints())
            .then(() => {
                // A foreground start declares itself ACTIVE before initialized()
                // reports the first app status, so the manager keeps it running.
                if (foregroundStart) {
                    this.registerActive();
                }
                return this.initialized();
            })
            .then(() => {
                if (foregroundStart) {
                    this._sawForeground = true;
                    this._setVisible(true);
                }
                const lastUuid = this.getLastExecutedEntryPointUuid &&
                    this.getLastExecutedEntryPointUuid();
                return lastUuid ? this._onEntryPointExecute(lastUuid) : undefined;
            });
    }

    _startedForeground() {
        const FOREGROUND_REASONS = ['ENTRY_POINT', 'LUM', 'BOOKMARK',
            'START_WIDGET', 'TRIGGER_HMI', 'SPEECH_COMMAND'];
        const data = this.getVisibilityData && this.getVisibilityData();
        const reason = (data && data.reason) || this.startReason;
        return FOREGROUND_REASONS.includes(reason);
    }

    /* ---- RHMI ---- */
    _setupRhmi(langReady) {
        const rhmi = this.rhmiApplication;
        this._state = rhmi.getByName(STATE_NAME);
        this._moreState = rhmi.getByName(MORE_STATE);
        this._logsState = rhmi.getByName(LOGS_STATE);
        if (!this._state || !this._moreState || !this._logsState) {
            return Promise.reject(new Error(`uiDescription has no ${STATE_NAME}, ${MORE_STATE} or ${LOGS_STATE}`));
        }
        const names = [STATUS_NAME, MAP_NAME, POINTER_NAME, RESTART_STATUS_NAME, ENABLE_NAME, DISABLE_NAME, WIFI_NAME, WIFI_HINT_NAME, AA_STATUS_NAME,
            AA_ENABLE_NAME, AA_DISABLE_NAME, AA_ZOOM_NAME, AA_ZOOM_OUT_NAME, AA_ZOOM_IN_NAME, AA_CARD_NAME, RESTART_NAME, GUIDE_NAME, TURN_CARD_NAME, TURN_CARD_SHOW_NAME, TURN_CARD_HINT_NAME,
            HEAD_GENERAL_NAME, HEAD_HUD_NAME, SHOW_ON_NAME, PROFILE_NAME, PROFILE_STATUS_NAME, HUD_NAME, HUD_KEEP_NAME, HUD_SIZE_NAME, HUD_POS_NAME]
            .concat(Object.values(HUD_MOVE_NAMES), [HUD_CENTRE_NAME, CAPTURE_NAME, CAPTURE_STATUS,
                LOGS_NAME, LOGS_SAVE, LOGS_STATUS, LOGS_QR, LOGS_URL], LOGS_ROW_NAMES,
            [MORE_NAME, FIX_NAME, RESTART2_NAME, RESTART_STATUS2_NAME, HEAD_CARPLAY_NAME, HEAD_AA_NAME, AA_MORE_NAME,
                HEAD_CHECKS_NAME, MAP_DETAIL_NAME, MIRROR_NAME], MIRROR_ROW_NAMES, MIRROR_TUNE_NAMES,
            [SNAPSHOT_NAME, SNAPSHOT_NOTE_NAME, HUD_TURN_NAME, HUD_TURN_STATUS_NAME], SNAPSHOT_STATUS_NAMES);
        names.forEach((name) => { this._components[name] = rhmi.getByName(name); });
        const missing = names.filter((name) => !this._components[name]);
        if (missing.length) {
            return Promise.reject(new Error(`uiDescription lacks ${missing.join(', ')}`));
        }
        this._bind(ENABLE_NAME, () => this._control.enableMap());
        /* the main page's Patch: CarPlay's, shown only while its state asks for it */
        this._bind(FIX_NAME, () => this._control.enableMap());
        this._bind(DISABLE_NAME, () => this._armedPress(DISABLE_NAME, () => this._control.canDisable(),
            () => this._control.disableMap()));
        this._bind(AA_ENABLE_NAME, () => this._control.enableAa());
        this._bind(AA_DISABLE_NAME, () => this._armedPress(AA_DISABLE_NAME, () => this._control.canDisableAa(),
            () => this._control.disableAa()));
        this._bind(AA_MORE_NAME, () => {
            this._aaOpen = !this._aaOpen;
            this._render();
        });
        this._bind(MORE_NAME, () => this._openState(MORE_STATE));
        this._bind(AA_ZOOM_OUT_NAME, () => this._control.zoom(-ZOOM_STEP));
        this._bind(AA_ZOOM_IN_NAME, () => this._control.zoom(ZOOM_STEP));
        this._bind(AA_CARD_NAME, () => {
            /* as for the turn box: patchd's answer decides the tick */
            delete this._written[`selected:${AA_CARD_NAME}`];
            this._control.toggleCard();
        });
        this._bind(RESTART_NAME, () => this._control.requestRestart());
        this._bind(RESTART2_NAME, () => this._control.requestRestart());
        this._bind(GUIDE_NAME, () => {
            /* the HMI ticks or unticks the box itself; the render's answer
             * decides what it shows */
            delete this._written[`selected:${GUIDE_NAME}`];
            this._control.toggleGuidance();
        });
        /* the turn card over the map: off, below the arrow, at the top, in turn */
        this._bind(TURN_CARD_NAME, () => this._control.nextTurnCard());
        this._bind(TURN_CARD_SHOW_NAME, () => this._control.showTurnCardExample());
        this._bind(HUD_KEEP_NAME, () => {
            /* as for the turn box: the render's answer decides the tick */
            delete this._written[`selected:${HUD_KEEP_NAME}`];
            this._control.toggleHudKeep();
            this._render();
        });
        this._bind(HUD_TURN_NAME, () => {
            /* as for the turn box: the render's answer decides the tick */
            delete this._written[`selected:${HUD_TURN_NAME}`];
            this._control.toggleHudTurnCard();
            this._render();
        });
        this._bind(PROFILE_NAME, () => {
            /* as for the turn box: patchd's answer decides the tick */
            delete this._written[`selected:${PROFILE_NAME}`];
            this._profiles.setOwn(!this._profiles.own);
            this._render();
        });
        /* The HMI moves the drop-down's choice and the slider itself; the
         * control's state, as asked and then as the render says, decides
         * what they show. */
        this._components[SHOW_ON_NAME].on('action', (ev) => this._press(SHOW_ON_NAME, () => {
            delete this._written[`cell:${SHOW_ON_NAME}:SelectedItem`];
            this._control.showOn(SHOWN_ON[ev && ev.row]);
            this._render();
        }));
        /* the cluster's choice: the phone's map or the copy, to the render alone */
        this._components[MIRROR_NAME].on('action', (ev) => this._press(MIRROR_NAME, () => {
            delete this._written[`cell:${MIRROR_NAME}:SelectedItem`];
            this._control.setMirror(MIRROR_MODES[ev && ev.row]);
            this._render();
        }));
        /* one picture of the centre screen, to the render alone; its next status says how it goes */
        this._bind(SNAPSHOT_NAME, () => this._control.takeSnapshot());
        /* the copy's crop and frame rate, each the next in turn, and the test; the render's next status shows them */
        this._bind(MIRROR_CROP_NAME, () => this._control.nextMirrorCrop());
        this._bind(MIRROR_FPS_NAME, () => this._control.nextMirrorFps());
        this._bind(MIRROR_TEST_NAME, () => this._control.testMirror());
        /* the copy's fine-tune, one command a press; the render's next status shows it */
        this._bind(MIRROR_ZOOM_NAMES.larger, () => this._control.zoomMirror(1));
        this._bind(MIRROR_ZOOM_NAMES.smaller, () => this._control.zoomMirror(-1));
        Object.keys(MIRROR_SHIFT_NAMES).forEach((dir) => this._bind(MIRROR_SHIFT_NAMES[dir], () => this._control.shiftMirror(dir)));
        this._bind(MIRROR_RESET_NAME, () => this._control.resetMirrorTune());
        /* the SDK writes the slider's new step after telling it: the slider
         * shows that step then, and the control's (a step past the widest
         * the HUD shows goes back to the widest) is written again after that */
        this._components[HUD_SIZE_NAME].on('changed', (step) => {
            if (step !== this._written[`cell:${HUD_SIZE_NAME}:0:Value`]) {
                logger.info(`SLIDER ${HUD_SIZE_NAME} ${step}`);
                delete this._written[`cell:${HUD_SIZE_NAME}:0:Value`];
                this._control.setHudSizeStep(step);
                setImmediate(() => {
                    this._written[`cell:${HUD_SIZE_NAME}:0:Value`] = step;
                    this._render();
                });
            }
        });
        Object.keys(HUD_MOVE_NAMES).forEach((dir) => this._bind(HUD_MOVE_NAMES[dir], () => this._control.moveHud(dir)));
        this._bind(HUD_CENTRE_NAME, () => this._control.centreHud());
        this._bind(CAPTURE_NAME, () => this._control.capture());
        this._bind(LOGS_NAME, () => this._openState(LOGS_STATE));
        this._bind(LOGS_SAVE, () => this._logs.save());
        // Presses also arrive as the application's raw 'userEvent'; both paths
        // land in _press, which keeps a press delivered twice to one.
        rhmi.on('userEvent', (ev) => {
            const entry = ev && ev.eventType === 'ACTION' && this._actionById[Number(ev.sourceId)];
            if (entry) {
                this._press(entry.name, entry.handler);
            }
        });
        rhmi.on('applicationStackChanged', (stack) => {
            // The app holds the foreground while the stack has a ROOT_APP slot;
            // the empty stack seen during startup is ignored.
            const keys = stack && typeof stack === 'object' ? Object.keys(stack) : [];
            if (!keys.length) {
                return;
            }
            if (Object.prototype.hasOwnProperty.call(stack, 'ROOT_APP')) {
                this._sawForeground = true;
                this._setVisible(true);
            } else if (this._sawForeground) {
                this._setVisible(false);
            }
        });
        rhmi.on('restoreHmi', () => {
            logger.info('RESTORE_HMI: re-pushing page content');
            this._written = {};
            this._qr.url = undefined;
            this._render();
            this._renderLogs();
        });
        this._state.on('visible', (event) => this._pageVisible('main', isTrue(event && event.visible)));
        this._moreState.on('visible', (event) => this._pageVisible('more', isTrue(event && event.visible)));
        this._logsState.on('visible', (event) => this._pageVisible('logs', isTrue(event && event.visible)));
        this._removeStaleQr();
        const waitLang = langReady ? Promise.race([langReady, new Promise((resolve) => {
            const tm = setTimeout(resolve, LANG_INIT_WAIT_MS);
            if (tm.unref) {
                tm.unref();
            }
        })]) : Promise.resolve();
        return Promise.all([this._state.updateResources(), this._moreState.updateResources(), this._logsState.updateResources(),
            waitLang]).then(() => {
            logger.info(`page ready: ${names.length} components found`);
            this._rhmiReady = true;
            this._render();
            this._renderLogs();
        });
    }

    /* The words follow the HMI's display language: read at start and on
     * each change; English until then, and without it. Never holds up the
     * start. */
    _setupLanguage() {
        logger.info(`languages: en ${i18n.codes().join(' ')}`);
        const [iface, instance] = HMI_CONTEXT;
        let proxy;
        return Promise.resolve()
            .then(() => someipBuilders.buildTypedProxy(iface, instance))
            .then((p) => { proxy = p; return proxy.init(); })
            .then(() => proxy.waitUntilAvailable())
            .then(() => proxy.currentDisplayLanguage.subscribe((v) => this._displayLanguage(v)))
            .then(() => proxy.currentDisplayLanguage.getValue())
            .then((v) => this._displayLanguage(v))
            .catch((err) => logger.warn(`display language unavailable from ${iface}: ${err && err.message}`));
    }

    _displayLanguage(value) {
        if (i18n.setHmiLanguage(value)) {
            logger.info(`display language ${value}: ${i18n.language()}`);
            if (this._rhmiReady) {
                this._render();
                this._renderLogs();
            }
        }
    }

    _bind(name, handler) {
        const comp = this._components[name];
        let id = null;
        try {
            id = comp.getId();
        } catch (e) {
            id = null;
        }
        if (id !== null) {
            this._actionById[Number(id)] = { name, handler };
        }
        logger.info(`BIND OK: ${name} (id ${id})`);
        comp.on('action', () => this._press(name, handler));
    }

    _press(name, handler) {
        const now = Date.now();
        if (now - (this._lastPress[name] || 0) < PRESS_DEDUPE_MS) {
            return;
        }
        this._lastPress[name] = now;
        logger.info(`BUTTON ACTION ${name}`);
        try {
            handler();
        } catch (err) {
            logger.warn(`${name} failed: ${err && err.message}`);
        }
    }

    _openState(name) {
        const rhmi = this.rhmiApplication;
        return Promise.resolve(rhmi.openState(name))
            .catch((err) => logger.warn(`openState ${name} failed: ${err && err.message}`));
    }

    /* A button that acts on its second press: the first, while can() holds,
     * changes its text for ARM_MS; a second within them runs act(). */
    _armedPress(name, can, act) {
        if (!can()) {
            this._disarm(name);
        } else if (this._armed[name]) {
            this._disarm(name);
            act();
        } else {
            this._armed[name] = setTimeout(() => {
                delete this._armed[name];
                this._render();
            }, ARM_MS);
        }
        this._render();
    }

    _disarm(name) {
        clearTimeout(this._armed[name]);
        delete this._armed[name];
    }

    /* The app manager inserts the public tile from application.json, with its
     * name and icon from the manager's own bundles, and hands it to the app at
     * start; the SDK emits 'entryPointExecute' on a tap. The app leaves the
     * name and icon alone: its own bundles end with its process, and a tile
     * pointing at them shows no name once the manager stops the app. */
    _registerEntryPoints() {
        const descriptions = (this.appDescription &&
            this.appDescription.application.entryPoints) || [];
        const ours = this.getEntryPoints().find(
            (ep) => descriptions.some((d) => d.uuid === ep.getDescription().uuid));
        if (!ours) {
            return Promise.reject(new Error('no entry point handed over by the manager'));
        }
        const description = ours.getDescription();
        return ours.init()
            .then(() => this.rhmiApplication.mapEntryState(description.uuid, this._state))
            .then(() => ours.setAvailability('ENABLED'))
            .then(() => logger.info(`entry point ${description.name} ENABLED`));
    }

    _onEntryPointExecute(uuid) {
        if (this._shutdownPromise || !this.rhmiApplication || !uuid) {
            return Promise.resolve();
        }
        this._sawForeground = true;
        /* the tile opens the main page, whichever page the app was left on;
         * its stack change may have come first and opened the Logs page's socket */
        this._shownPage = 'main';
        this._pages.more = false;
        this._pages.logs = false;
        this._logs.close();
        this._setVisible(true);
        return Promise.resolve(this.rhmiApplication.openEntryState(uuid))
            .catch((err) => logger.warn(`openEntryState failed: ${err && err.message}`));
    }

    /* ---- visibility ---- */
    /* One page shown or hidden. The logs socket follows the Logs page; the
     * app counts as hidden once no page has shown for HIDE_SETTLE_MS. */
    _pageVisible(page, visible) {
        if (this._shutdownPromise) {
            return;
        }
        this._pages[page] = visible;
        if (visible) {
            this._shownPage = page;
        }
        if (page === 'logs') {
            if (visible) {
                this._logs.open();
                this._renderLogs();
            } else {
                this._logs.close();
            }
        }
        clearTimeout(this._hideTimer);
        this._hideTimer = null;
        if (visible) {
            const wasVisible = this._visible;
            this._sawForeground = true;
            this._setVisible(true);
            /* the driver profile's settings, for the More page's Show on and HUD rows */
            if (this._control.connectedPatch() && !this._profiles.loading() && (page === 'more' || !wasVisible)) {
                this._profiles.load();
            }
        } else if (!this._pages.main && !this._pages.more && !this._pages.logs) {
            this._hideTimer = setTimeout(() => {
                this._hideTimer = null;
                this._setVisible(false);
            }, HIDE_SETTLE_MS);
        }
    }

    _setVisible(visible) {
        if (!visible) {
            this._pages = { main: false, more: false, logs: false };
            this._logs.close();
            Object.keys(this._armed).forEach((name) => this._disarm(name));
        }
        if (this._shutdownPromise) {
            return;
        }
        if (this._visible === visible) {
            if (visible) {
                this._connect();
            }
            return;
        }
        this._visible = visible;
        logger.info(`page ${visible ? 'visible' : 'hidden'}`);
        this._reportVisibilityStatus(visible);
        if (visible) {
            this._connect();
            /* back from an overlay or another app on the Logs page, which
             * says nothing of its own */
            if (this._shownPage === 'logs') {
                this._pages.logs = true;
                this._logs.open();
                this._renderLogs();
            }
        } else {
            this._control.close();
        }
    }

    /* The sockets of the page shown last: both on the More page, whose rows
     * act through the render; on the main and Logs pages patchd's and the
     * render's status file, so the render's control socket stays free. */
    _connect() {
        if (this._shownPage === 'more') {
            this._control.open();
        } else {
            this._control.watch();
        }
    }

    _reportVisibilityStatus(visible) {
        if (!this._initialized || !this._appStatusService) {
            return;
        }
        const reports = visible ?
            [this.registerActive(), this.registerHmiVisible()] :
            [this.unregisterHmiVisible(), this.registerInactive()];
        reports.forEach((report) => Promise.resolve(report).catch((err) =>
            logger.warn(`app status report failed: ${err && err.message}`)));
    }

    /* ---- rendering ---- */
    /* Writes text into a component's row unless it already shows it. */
    _write(name, text) {
        if (this._written[name] !== text) {
            this._written[name] = text;
            Promise.resolve(this._components[name].setValue(0, 'Text', text, 'Text'))
                .catch((err) => logger.warn(`${name} render failed: ${err && err.message}`));
        }
    }

    /* Writes a cell unless it already holds that value: a cell of the
     * component's (row null) or of its row. The slider's value goes through
     * the slider's own setStepValue, which keeps its step in step with it. */
    _writeCell(name, cell, value, type, row) {
        const key = `cell:${name}:${row == null ? '' : `${row}:`}${cell}`;
        if (this._written[key] !== value) {
            this._written[key] = value;
            const comp = this._components[name];
            Promise.resolve(cell === 'Value' && comp.setStepValue ? comp.setStepValue(value)
                : row == null ? comp.setValue(cell, value, type) : comp.setValue(row, cell, value, type))
                .catch((err) => logger.warn(`${name} ${cell} failed: ${err && err.message}`));
        }
    }

    /* Enables a component unless it already holds that state (the
     * drop-down and the slider have no setEnabled, only the property). */
    _setEnabled(name, enabled) {
        const key = `enabled:${name}`;
        if (this._written[key] !== enabled) {
            this._written[key] = enabled;
            const comp = this._components[name];
            Promise.resolve(comp.setEnabled ? comp.setEnabled(enabled) : comp.setProperty('Enabled', enabled ? 1 : 0, 'UInt'))
                .catch((err) => logger.warn(`${name} enable failed: ${err && err.message}`));
        }
    }

    /* Shows or hides a component unless it already holds that state (the
     * slider has no setVisible, only the property). */
    _setVisibleComp(name, visible) {
        const key = `visible:${name}`;
        if (this._written[key] !== visible) {
            this._written[key] = visible;
            const comp = this._components[name];
            Promise.resolve(comp.setVisible ? comp.setVisible(visible) : comp.setProperty('Visible', visible ? 1 : 0, 'UInt'))
                .catch((err) => logger.warn(`${name} visibility failed: ${err && err.message}`));
        }
    }

    /* Ticks or unticks a checkbox unless it already holds that state. */
    _setSelected(name, selected) {
        const key = `selected:${name}`;
        if (this._written[key] !== selected) {
            this._written[key] = selected;
            Promise.resolve(this._components[name].setValue(0, 'eParam_RowSelected', selected, 'Bool'))
                .catch((err) => logger.warn(`${name} select failed: ${err && err.message}`));
        }
    }

    _render() {
        if (!this._state || this._shutdownPromise) {
            return;
        }
        const c = this._control;
        /* Remove patch asks for its second press only while it can act */
        if (this._armed[DISABLE_NAME] && !c.canDisable()) {
            this._disarm(DISABLE_NAME);
        }
        if (this._armed[AA_DISABLE_NAME] && !c.canDisableAa()) {
            this._disarm(AA_DISABLE_NAME);
        }
        const removeText = (name) => (this._armed[name] ? t('Press again — the map turns off') : t('Remove patch'));
        [[ENABLE_NAME, t('Patch')], [FIX_NAME, t('Patch')], [DISABLE_NAME, removeText(DISABLE_NAME)], [AA_ENABLE_NAME, t('Patch')],
            [AA_DISABLE_NAME, removeText(AA_DISABLE_NAME)],
            [AA_ZOOM_OUT_NAME, t('Zoom out')], [AA_ZOOM_IN_NAME, t('Zoom in')], [HEAD_GENERAL_NAME, t('General')], [LOGS_NAME, t('Logs')],
            [HEAD_HUD_NAME, t('HUD (experimental)')],
            [HUD_MOVE_NAMES.left, t('Move left')], [HUD_MOVE_NAMES.right, t('Move right')], [HUD_MOVE_NAMES.up, t('Move up')],
            [HUD_MOVE_NAMES.down, t('Move down')], [HUD_CENTRE_NAME, t('Centre')],
            [RESTART_NAME, t('Restart head unit')], [RESTART2_NAME, t('Restart head unit')],
            [MORE_NAME, t('More: Android Auto, drivers, logs')], [HEAD_CHECKS_NAME, t('For checks')],
            [POINTER_NAME, t('Map settings: Cat Clusters › Map')],
            [AA_MORE_NAME, this._aaOpen ? t('Android Auto: hide') : t('Android Auto: show')]].forEach(([name, text]) => this._write(name, text));
        this._write(STATUS_NAME, c.statusText());
        this._write(MAP_NAME, c.summary());
        this._write(MAP_DETAIL_NAME, c.detailText());
        this._write(AA_STATUS_NAME, c.aaStatusText());
        this._write(AA_ZOOM_NAME, c.zoomText());
        this._write(AA_CARD_NAME, c.cardText());
        this._setSelected(AA_CARD_NAME, c.cardHidden());
        this._write(CAPTURE_NAME, c.captureButtonText());
        this._write(CAPTURE_STATUS, c.captureText());
        [[ENABLE_NAME, c.canEnable()], [FIX_NAME, c.canFix()], [DISABLE_NAME, c.canDisable()],
            [AA_ENABLE_NAME, c.canEnableAa()], [AA_DISABLE_NAME, c.canDisableAa()],
            [AA_ZOOM_OUT_NAME, c.canZoom(-ZOOM_STEP)], [AA_ZOOM_IN_NAME, c.canZoom(ZOOM_STEP)],
            [AA_CARD_NAME, c.canToggleCard()], [CAPTURE_NAME, c.canCapture()], [RESTART_NAME, c.canRestart()],
            [RESTART2_NAME, c.canRestart()]]
            .forEach(([name, enabled]) => this._setEnabled(name, enabled));
        /* Patch and Remove patch: shown only while they can act; the main
         * page's Patch only while CarPlay's state asks for it */
        this._setVisibleComp(FIX_NAME, c.canFix());
        this._setVisibleComp(ENABLE_NAME, c.canEnable());
        this._setVisibleComp(DISABLE_NAME, c.canDisable());
        const restartText = c.restartText();
        [[RESTART_NAME, RESTART_STATUS_NAME], [RESTART2_NAME, RESTART_STATUS2_NAME]].forEach(([button, line]) => {
            this._setVisibleComp(button, c.restartNeeded() || c.restartRequested());
            this._write(line, restartText);
            this._setVisibleComp(line, restartText !== '');
        });
        /* the HUD's rows while Show on includes the HUD (as last said while it says nothing) */
        const shownOnNow = c.shownOn();
        if (shownOnNow !== null) {
            this._hudShown = shownOnNow === 'hud' || shownOnNow === 'both';
        }
        HUD_ROW_NAMES.forEach((name) => this._setVisibleComp(name, this._hudShown));
        this._renderHudTurn();
        this._renderMirror(shownOnNow);
        this._renderSnapshot();
        /* Android Auto: folded by default, gone where it is not supported and nothing is left to remove */
        const aaOffered = c.aaOffered(), aaRows = aaOffered && this._aaOpen;
        this._setVisibleComp(AA_MORE_NAME, aaOffered);
        AA_ROW_NAMES.forEach((name) => this._setVisibleComp(name, aaRows));
        this._setVisibleComp(AA_ENABLE_NAME, aaRows && c.canEnableAa());
        this._setVisibleComp(AA_DISABLE_NAME, aaRows && c.canDisableAa());
        const wifi = c.wifiText(), hint = c.wifiHint();
        this._write(WIFI_NAME, wifi);
        this._setVisibleComp(WIFI_NAME, wifi !== '');
        this._write(WIFI_HINT_NAME, hint);
        this._setVisibleComp(WIFI_HINT_NAME, hint !== '');
        const hide = c.hideGuidance();
        const unavailable = c.guidanceUnavailable();
        /* where the map shows: the choice, '—' in its place until the render has said */
        const shownOn = SHOWN_ON.indexOf(c.shownOn());
        this._writeCell(SHOW_ON_NAME, 'HeaderText', t('Show on'), 'Text');
        [t('Cluster'), t('HUD (experimental)'), t('Cluster and HUD (experimental)'), t('Off')].forEach((text, row) =>
            this._writeCell(SHOW_ON_NAME, 'ItemText', row === 0 && shownOn < 0 ? '—' : text, 'Text', row));
        this._writeCell(SHOW_ON_NAME, 'SelectedItem', Math.max(shownOn, 0), 'UInt');
        this._setEnabled(SHOW_ON_NAME, c.canChooseShownOn());
        const profiles = this._profiles;
        this._write(PROFILE_NAME, t('Own settings for this driver'));
        this._setSelected(PROFILE_NAME, profiles.ownShown());
        this._setEnabled(PROFILE_NAME, profiles.canChooseOwn());
        const unreadable = c.ownSettings === true && profiles.unreadable();
        this._write(PROFILE_STATUS_NAME, unreadable ? t("Driver profile can't be read") : '');
        this._setVisibleComp(PROFILE_STATUS_NAME, unreadable);
        /* the turn box's hold follows the map on the cluster */
        this._setEnabled(GUIDE_NAME, hide !== null && !unavailable && c.clusterOn() !== false);
        this._write(GUIDE_NAME, t("Hide BMW's turn box"));
        this._setSelected(GUIDE_NAME, !!hide && !unavailable);
        this._write(TURN_CARD_NAME, c.turnCardText());
        this._setEnabled(TURN_CARD_NAME, c.canSetTurnCard());
        this._write(TURN_CARD_SHOW_NAME, t('Show an example'));
        this._setEnabled(TURN_CARD_SHOW_NAME, c.canShowTurnCardExample());
        const cardHint = c.turnCardHint();
        this._write(TURN_CARD_HINT_NAME, cardHint);
        this._setVisibleComp(TURN_CARD_HINT_NAME, cardHint !== '');
        this._write(HUD_NAME, c.hudText());
        this._write(HUD_KEEP_NAME, t("Keep HUD map over BMW's pop-ups"));
        this._setSelected(HUD_KEEP_NAME, c.hudKeepShown() === true);
        this._setEnabled(HUD_KEEP_NAME, c.canKeepHud());
        /* the size slider and the place buttons: greyed while the HUD is off
         * or disabled (the HMI greys no label) */
        const adjust = c.canChangeHudSize();
        this._writeCell(HUD_SIZE_NAME, 'TextDescription', c.hudSizeText(), 'Text', 0);
        if (c.hudSizeStep() !== null) {
            this._writeCell(HUD_SIZE_NAME, 'Value', c.hudSizeStep(), 'SInt', 0);
        }
        this._setEnabled(HUD_SIZE_NAME, adjust);
        this._write(HUD_POS_NAME, c.hudPositionText());
        Object.keys(HUD_MOVE_NAMES).forEach((dir) => this._setEnabled(HUD_MOVE_NAMES[dir], c.canMoveHud(dir)));
        this._setEnabled(HUD_CENTRE_NAME, c.canCentreHud());
    }

    /* The copy of the centre screen: its rows while the render has it (as last said while it says nothing), the
     * main page's choice only while Show on includes the cluster; '—' in the choice's place until it is known. */
    _renderMirror(shownOnNow) {
        const c = this._control;
        const has = c.mirrorSupported();
        if (has !== null) {
            this._mirrorShown = has;
        }
        if (shownOnNow !== null) {
            this._clusterShown = shownOnNow === 'cluster' || shownOnNow === 'both';
        }
        MIRROR_ROW_NAMES.forEach((name) => this._setVisibleComp(name, this._mirrorShown));
        this._setVisibleComp(MIRROR_NAME, this._mirrorShown && this._clusterShown);
        const mode = MIRROR_MODES.indexOf(c.mirrorMode());
        this._writeCell(MIRROR_NAME, 'HeaderText', t('On the cluster'), 'Text');
        [t("Phone's map"), t('Copy of the CarPlay screen')].forEach((text, row) =>
            this._writeCell(MIRROR_NAME, 'ItemText', row === 0 && mode < 0 ? '—' : text, 'Text', row));
        this._writeCell(MIRROR_NAME, 'SelectedItem', Math.max(mode, 0), 'UInt');
        this._setEnabled(MIRROR_NAME, c.canChooseMirror());
        this._write(HEAD_MIRROR_NAME, t('Screen copy (experimental)'));
        this._write(MIRROR_STATUS_NAME, c.mirrorText());
        this._write(MIRROR_CROP_NAME, c.mirrorCropText());
        this._write(MIRROR_FPS_NAME, c.mirrorFpsText());
        this._write(MIRROR_TEST_NAME, c.mirrorTestText());
        const detail = c.mirrorDetailRows();
        MIRROR_DETAIL_NAMES.forEach((name, i) => this._write(name, detail[i]));
        [MIRROR_CROP_NAME, MIRROR_FPS_NAME, MIRROR_TEST_NAME].forEach((name) => this._setEnabled(name, c.canSetMirror()));
        /* the fine-tune: while the copy is chosen (or tested) with a render that has it, as last said while it says nothing */
        const tune = c.mirrorTuneOffered();
        if (tune !== null) {
            this._tuneShown = tune;
        }
        MIRROR_TUNE_NAMES.forEach((name) => this._setVisibleComp(name, this._mirrorShown && this._tuneShown));
        this._write(MIRROR_TUNE_NAME, c.mirrorTuneText());
        [[MIRROR_ZOOM_NAMES.larger, t('Larger'), c.canZoomMirror(1)], [MIRROR_ZOOM_NAMES.smaller, t('Smaller'), c.canZoomMirror(-1)],
            [MIRROR_SHIFT_NAMES.up, t('Higher'), c.canShiftMirror('up')], [MIRROR_SHIFT_NAMES.down, t('Lower'), c.canShiftMirror('down')],
            [MIRROR_RESET_NAME, t('Reset'), c.canResetMirrorTune()]].forEach(([name, text, enabled]) => {
            this._write(name, text);
            this._setEnabled(name, enabled);
        });
    }

    /* The HUD's turn arrow: its checkbox and line among the HUD's rows, with a render that draws it (as last said
     * while it says nothing); ticked as the render says. */
    _renderHudTurn() {
        const c = this._control;
        const has = c.hudTurnCardSupported();
        if (has !== null) {
            this._hudTurnShown = has;
        }
        [HUD_TURN_NAME, HUD_TURN_STATUS_NAME].forEach((name) => this._setVisibleComp(name, this._hudShown && this._hudTurnShown));
        this._write(HUD_TURN_NAME, t('Turn arrow on the HUD'));
        this._setSelected(HUD_TURN_NAME, c.hudTurnCard() === true);
        this._setEnabled(HUD_TURN_NAME, c.canSetHudTurnCard());
        this._write(HUD_TURN_STATUS_NAME, c.hudTurnCardText());
    }

    /* The snapshot of the centre screen: its rows while the render takes it (as last said while it says nothing),
     * the line's second and third rows only while it needs them. */
    _renderSnapshot() {
        const c = this._control;
        const has = c.snapshotSupported();
        if (has !== null) {
            this._snapshotShown = has;
        }
        this._write(SNAPSHOT_NAME, t('Snapshot of the centre screen'));
        this._write(SNAPSHOT_NOTE_NAME, t('Everything on the screen goes into the snapshot'));
        [SNAPSHOT_NAME, SNAPSHOT_NOTE_NAME].forEach((name) => this._setVisibleComp(name, this._snapshotShown));
        this._setEnabled(SNAPSHOT_NAME, c.canSnapshot());
        const rows = c.snapshotRows();
        SNAPSHOT_STATUS_NAMES.forEach((name, i) => {
            this._write(name, rows[i]);
            this._setVisibleComp(name, this._snapshotShown && (i === 0 || rows[i] !== ''));
        });
    }

    _renderLogs() {
        if (!this._logsState || this._shutdownPromise) {
            return;
        }
        this._write(LOGS_SAVE, t('Save logs'));
        this._write(LOGS_STATUS, this._logs.statusText());
        this._write(LOGS_URL, this._logs.urlText());
        this._setEnabled(LOGS_SAVE, this._logs.canSave());
        const rows = this._logs.rows();
        LOGS_ROW_NAMES.forEach((name, i) => this._write(name, oneRow(rows[i])));
        if (this._pages.logs) {
            this._showQr(this._logs.url());
        }
    }

    /* Writes url's QR code (none: a blank square) as a new file and shows it,
     * then removes the one it replaced. */
    _showQr(url) {
        const rhmi = this.rhmiApplication;
        if (this._qr.url === url || !rhmi) {
            return this._qr.chain;
        }
        this._qr.url = url;
        this._qr.chain = this._qr.chain.then(() => {
            /* the HMI reads the picture: the folder and the file world-readable */
            try {
                fs.mkdirSync(QR_DIR);
            } catch (e) {
                if (e.code !== 'EEXIST') {
                    throw e;
                }
            }
            fs.chmodSync(QR_DIR, 0o755);
            const file = path.join(QR_DIR, `qr_${Date.now()}.png`);
            fs.writeFileSync(file, getQrPng()(url).png);
            fs.chmodSync(file, 0o644);
            const bundle = rhmi.getResourceBundle();
            const old = this._qr.file;
            return Promise.resolve(bundle.createResourceHandles([file]))
                .then(() => this._components[LOGS_QR].setValue(0, 'Graphic', file, 'ResourceId'))
                .then(() => rhmi.flush())
                .then(() => {
                    this._qr.file = file;
                    return old ? this._retireQr(bundle, old) : undefined;
                });
        }).catch((err) => {
            this._qr.url = undefined;
            logger.warn(`QR code failed: ${err && err.message}`);
        });
        return this._qr.chain;
    }

    _retireQr(bundle, file) {
        return Promise.resolve()
            .then(() => bundle.destroyResourceHandles([file]))
            .catch((err) => logger.warn(`QR handle ${file}: ${err && err.message}`))
            .then(() => {
                try {
                    fs.unlinkSync(file);
                } catch (e) {
                    /* gone already */
                }
            });
    }

    _removeStaleQr() {
        try {
            fs.readdirSync(QR_DIR).filter((n) => /^qr_\d+\.png$/.test(n))
                .forEach((n) => fs.unlinkSync(path.join(QR_DIR, n)));
        } catch (e) {
            /* no folder yet */
        }
    }

    /* ---- shutdown ---- */
    _handleShutdown(reason) {
        if (this._shutdownPromise) {
            return this._shutdownPromise;
        }
        logger.info(`robertn_waze_cluster shutdown: ${JSON.stringify(reason)}`);
        clearTimeout(this._hideTimer);
        Object.keys(this._armed).forEach((name) => this._disarm(name));
        this._control.close();
        this._logs.close();
        this._profiles.stop();
        if (this._qr.file) {
            try {
                fs.unlinkSync(this._qr.file);
            } catch (e) {
                /* gone already */
            }
        }
        this._shutdownPromise = Promise.resolve()
            .then(() => this.destroyBundles().catch((err) =>
                logger.info(`destroyBundles: ${err && err.message}`)))
            .then(() => process.exit(0));
        return this._shutdownPromise;
    }
}

const app = new WazeClusterApp();
app.start().catch((err) => {
    /* Stays resident so the manager can stop or restart it. */
    logger.error(`robertn_waze_cluster failed to start: ${err && err.message}`);
});
