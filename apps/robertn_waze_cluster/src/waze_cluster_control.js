// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: summary(), the main
// page's line in plain words, canFix(), hostedMap(), detailText() and aaOffered() for the
// simpler page; _carplay() sorts CarPlay's state for them. 2026-12-14, DrStranger: the HUD
// map's size to 100 %, held to the widest the render's HUD shows (hudMaxPct), said there;
// the render's size and place as asked in renderShows(), moveHud() and canCentreHud(); canMoveHud().
// 2026-12-14, DrStranger: the copy of the centre screen (the render's mirror): its choice
// (mirrorMode, setMirror), the More page's mirror*() rows (mirrorDetailRows: the render's words
// in rows) and summary()'s lines for it while the phone's map shows; sent to the render only.
// 2026-12-15, DrStranger: CarPlay's view, the variant of the patch to test in the car (view(),
// setView(): patchd's apply with "view", shown as asked until its status has it, the hint after a
// change); a view's plan is not outdated; the snapshot of the centre screen (takeSnapshot(),
// snapshotRows()). The views offered also while CarPlay's Patch can act (map one pick away after
// a removal or boot recovery); a snapshot refused for the copy says to switch the copy off.
// 2026-12-15, DrStranger: CarPlay's view no longer offered (patchd keeps it; a test view, wide or classic,
// saved or running counts as a patch to update and Patch sends "view":"map", one press back to the map's
// plan); the copy's crops of a render with its fine-tune (map, map_cards, full; mirrorCropText()
// with the auto crop's choice) and the fine-tune (mirrorTune*(): Larger, Smaller, Higher, Lower, Reset
// and the scale and shift line); the HUD's turn arrow (hudTurnCard(), its line); a snapshot during
// the copy is taken (the render pauses the copy for it), no longer refused for it.
// 2026-12-16, DrStranger: the HUD map line says why the HUD map is not shown (the render's hud_why), the words of
// before with a render that does not say, or while the HUD's feed starts; the main page's line ends with it in short while
// Show on is both and the cluster's part works (not during the copy's test), says it with the HUD alone, and says the
// phone's map is lost (reconnect the phone) when the render's reason is the stream's "Stream lost".
// 2026-12-19, DrStranger: watch(): patchd's socket and the render's status file (STATUS_PATH) without the render's control
// socket, for the pages that only show the map's state; open() takes the control socket as before; after open(), the
// control socket is given back once the map settings already asked are sent, and nothing new is sent to the render;
// patchd's answers that come after it are kept for no later open().
/**
 * waze_cluster_control - the app's client of the two native waze-on-cluster
 * sockets. No OAP runtime: the app opens both while its More page is
 * visible (open()); while only its main or Logs page is, patchd's socket and
 * the render's status file (watch(): the render's control socket takes one
 * client, so it stays free for another app, Cat Clusters' Map); it closes
 * them when it is hidden, and renders the status texts and the can*() flags.
 *
 * LineSocket holds the connection: a Unix stream socket, newline-delimited
 * JSON, one object per line, with retry while open. One drives the render
 * control socket, one the root patch daemon.
 *
 *   Render control socket (RENDER_PATH)
 *     app  -> tool  {"cmd":"guide","hide":0|1}  BMW's turn box hidden while the map shows, or not
 *                   {"cmd":"cluster"|"hud","on":"0"|"1"}, {"cmd":"hud","hud_width_pct"|"hud_x","hud_y"|"hud_keep_shown"}
 *                    the map's settings (patchd saves them)
 *                   {"cmd":"mirror","mode":"off"|"carplay"} | {"cmd":"mirror","test":"15"|"0"} |
 *                    {"cmd":"mirror","crop":"map"|"map_cards"|"full"} | {"cmd":"mirror","fps":"5"|"10"|"15"}
 *                    the copy of the centre screen (the render saves them; a test is never saved); a render
 *                    before the fine-tune takes the crops "dock_left"|"dock_right"|"full" instead
 *                   {"cmd":"mirror","zoom":"+1"|"-1"|"0"} | {"cmd":"mirror","shift":"up"|"down"|"left"|"right"|"reset"}
 *                    the copy's fine-tune, from a render that has it: each +1 shows the map larger, -1 smaller,
 *                    0 as the crop is; a shift moves what the copy shows a step that way, reset back (the render
 *                    saves them)
 *                   {"cmd":"turn_card","hud":"0"|"1"}  the HUD's turn arrow off or on (the render saves it)
 *                   {"cmd":"snapshot"}  one picture of the centre screen, once CarPlay is on it, for the logs
 *                    (during the copy the render pauses the copy for it)
 *     tool -> app   {"ev":"status","state":"idle"|"starting"|"showing"|"frozen"|"error"|"unsupported",
 *                    "target","page","reason","hide_bmw_guidance","guide_disabled","cluster","hud",
 *                    "hud_state","hud_width_pct","hud_x","hud_y","hud_keep_shown"; a newer one also
 *                    "hud_max_pct" and the size and place as asked: "hud_width_asked","hud_x_asked","hud_y_asked"}
 *                   (hud_keep_shown 0|1, absent from a tool before it)
 *                   (hosted 1 while an app hosts the map in its own layout, absent otherwise)
 *                   (unsupported: the head unit refuses the tool, which stays idle)
 *                   (idle's reason: why a live stream shows no map; hide_bmw_guidance 0|1,
 *                    absent from a tool before the switch; guide_disabled 1: the cluster
 *                    renderer keeps BMW's turn box shown whatever the switch)
 *                   (turn_card_blocked "off"|"assisted_driving_view": only while the
 *                    turn card is on, its map shows on the cluster, the navigation guides and the cluster's
 *                    Central display area setting keeps its manoeuvres away)
 *                   (the copy of the centre screen, only from a render that has it: "source" "phone"|"mirror"
 *                    (what the cluster's feed shows), "mirror" "off"|"carplay"|"test", "mirror_state"
 *                    "off"|"waiting"|"starting"|"showing"|"retrying"|"failed", "mirror_why" (its reason, a
 *                    code or ''), "mirror_screen", "mirror_crop", "mirror_fps", "mirror_rate" (pictures a
 *                    second), "mirror_test_min" (minutes the test has left), "mirror_retry_s", "mirror_detail"
 *                    (the render's own words); none of them from a render without it; from a render with the
 *                    fine-tune also "mirror_zoom" (-5..5), "mirror_dx", "mirror_dy" (steps, -10..10; up and left
 *                    negative), "mirror_rect" ("X,Y,W,H" on the centre screen, as shown) and "mirror_crop_now"
 *                    ("route" or "free": what the crop "map" shows now, '' for another crop))
 *                   (the snapshot, only from a render that has it: "snapshot" "none"|"waiting"|"taking"|"ok"|
 *                    "failed"|"busy" and "snapshot_detail", the render's short words about it)
 *                   (the HUD's turn arrow, only from a render that has it: "hud_turn_card" 0|1, the setting, and
 *                    "hud_card" "on"|"off"|"no_route"|"no_map": shown, turned off, no manoeuvre, no live map on the HUD)
 *                   (why the HUD map is not shown, only from a render that says it: "hud_why" '' (shown), "off",
 *                    "disabled", "no_renderer", "refused", "no_phone_stream", "stream_lost", "no_picture", "blank",
 *                    "frozen", "slot_stock", "slot_foreign", "under_alert", "waiting", "stalled" or "shared" (shown,
 *                    another app's layers on the HUD too); "hud_reason", the render's own words about it; "hud_others",
 *                    the apps with layers shown on the HUD, only when there are any)
 *                   {"ev":"log"}, {"ev":"slots"}   ignored here
 *
 *   Patch daemon socket (PATCH_PATH; root helper, group tm_oap_app)
 *     app    -> daemon  {"cmd":"status"}
 *                       {"cmd":"apply","panel":"high","mode":"avb"}  (CarPlay's Patch: the view patchd saved;
 *                        patchd also takes "view":"map"|"wide"|"classic": the app sends "view":"map" only
 *                        while a test view, wide or classic, is saved or running, to put map back)
 *                       {"cmd":"revert"}
 *                       {"cmd":"aa-apply"} | {"cmd":"aa-revert"}
 *                       {"cmd":"aa-density","value":n} | {"cmd":"aa-card","value":"shown"|"hidden"}
 *                       {"cmd":"reboot"}  activate a deferred change, CarPlay's or
 *                        Android Auto's, with a normal head-unit restart
 *     daemon -> app     {"ev":"status","state":"original"|"patched"|"unknown"|
 *                        "busy"|"error","panel":"high"|"mid"|null,"mode","res","safe",
 *                        "carplay","reason","pending","conflict","recovered","busy","restart","aa","wifi"}
 *                       res "WxH" and safe "WxH+X+Y": the advertised size and
 *                       its safe area, safe null while it is the default the
 *                       daemon plans for that build (a daemon before the safe
 *                       area omits safe)
 *                       carplay "deferred": the patch is written but takes effect
 *                       only at the next head-unit start (a restart is needed)
 *                       pending "apply" | "revert": which change waits for it
 *                       conflict: why the install left carplay as it was
 *                       recovered: boot recovery removed the patch (after that
 *                        many failed head-unit starts); also in aa
 *                       aa: Android Auto's patch, {"state":"original"|"patched"|
 *                        "unknown"|"absent"|"busy"|"error","reason","conflict",
 *                        "recovered","recoveredWhy" ("crash": removed after the
 *                        patched aapd crashed; else after failed head-unit starts),
 *                        "pending","aapd","dpi","diskCard","runDpi","runCard","density",
 *                        "card","densities":[min,max,step],"changeAt","error"}
 *                        (dpi and diskCard on disk; runDpi and runCard what runs
 *                        while a change is pending; changeAt: when a density or
 *                        card change is taken again; error: the last change failed)
 *                       busy: "carplay" | "aa" | "restart" while an operation runs
 *                       restart: {"state":"idle"|"restarting"|"failed","code",
 *                        "possibleAt"} (code refused | stayed | error; possibleAt:
 *                        when the restart limit takes a request again)
 *                       wifi: {"band":"5"|"2.4","iface","freq"} while CarPlay runs
 *                        over Wi-Fi and its band is known, else null (absent from
 *                        a daemon before it)
 *                       view: "map"|"wide"|"classic", the view saved, and view_applied:
 *                        the one the running patched carplay was planned with, or null
 *                        (both absent from a daemon before the views)
 *                       {"ev":"reboot-reply","ok":true|false,"reason"}
 *                       {"ev":"refused","cmd","reason"}  a command not taken
 *                       {"ev":"capture","capture":{"state","error"}}
 *                       {"ev":"log"}  ignored here
 *
 *   Render status file (STATUS_PATH; world-readable): the render's last
 *     status line as one JSON object, the same as its socket's, written again
 *     whenever it changes (each second while the map shows, its frame count
 *     changing). Read every STATUS_READ_MS while watching; a showing status
 *     not written again for STATUS_STALE_MS counts as a render not reachable.
 *
 *   Pending markers (PENDING_PATH for CarPlay, AA_PENDING_PATH for Android
 *     Auto; world-readable JSON {"action":"apply"|"revert","boot"}) written with
 *     the change, so a patch the install wrote is shown before the next
 *     head-unit start starts the daemon. One with an earlier boot's id is
 *     done; one without a boot id (an older patchd's) counts.
 *
 * The render runs from boot and maps the map into the native central-map slot
 * whenever the CarPlay stream flows, and takes it down when the stream stops,
 * whether or not this app is open; its status says which. CarPlay's Patch button applies
 * the one patch configuration (high panel, the resolution SIZE the render
 * displays with the daemon's default safe area, the stock media-bus sink), and
 * Remove patch reverts it, which is what turns the map off. Installing the tool
 * writes the same patch, which takes effect at the next head-unit start. The
 * patch daemon is a new root service that may not be running until then, so
 * an unreachable patch socket is reported, not an error, and retried like the
 * render socket.
 */
'use strict';

const EventEmitter = require('events');
const fs = require('fs');
const net = require('net');
const os = require('os');
const { t } = require('./i18n.js');

const RENDER_PATH = '/dev/shm/waze-on-cluster/ctl.sock';
const PATCH_PATH = '/dev/shm/waze-on-cluster/patch.sock';
const STATUS_PATH = '/run/waze-on-cluster/status.json';
const STATUS_READ_MS = 1000;
const STATUS_STALE_MS = 10000;
const PENDING_PATH = '/dev/shm/waze-on-cluster/activation-pending';
const AA_PENDING_PATH = '/dev/shm/waze-on-cluster/aa-pending';
const BOOT_ID_PATH = '/proc/sys/kernel/random/boot_id';
const RETRY_MS = 1000;
/* One Zoom in or Zoom out press, in dpi: the densities' own step. */
const ZOOM_STEP = 10;
/* The turn card over the map: where the render draws it, in the order the
 * app's button steps through, and how long the example stays. */
const TURN_CARD_MODES = ['off', 'bottom', 'top'];
const TURN_CARD_EXAMPLE_MS = 10000;
/* Why a restart failed, by patchd's code (English keys of src/i18n.js). */
const RESTART_FAILED = { refused: 'not accepted', stayed: 'the head unit stayed on', error: 'command failed' };

/* The native central-map slot's size, which the patch advertises to the phone. */
const SIZE = '1088x480';
/* The HUD map's size: HUD_STEP_PCT steps from HUD_MIN_PCT to HUD_MAX_PCT (the whole width, the widest the
 * F Series HUD's 480x240 shows), HUD_SIZE_STEPS of them; a step past the widest the render's HUD shows (its
 * status's hud_max_pct: 85 on the 800x480 HUD; HUD_OLD_MAX_PCT, the widest of every HUD before, from a render
 * that does not say) asks for that widest. Standard (0) counts as HUD_STANDARD_PCT, about what the fitted box is. */
const HUD_MIN_PCT = 30, HUD_MAX_PCT = 100, HUD_STEP_PCT = 5, HUD_STANDARD_PCT = 57, HUD_OLD_MAX_PCT = 85;
const HUD_SIZE_STEPS = (HUD_MAX_PCT - HUD_MIN_PCT) / HUD_STEP_PCT;
/* Where the map can show, the choices in their order on the page. */
const SHOWN_ON = ['cluster', 'hud', 'both', 'off'];
/* The HUD map moved from its centre, HUD_MOVE_PX a press, within +-HUD_MOVE_MAX; the render holds it inside the
 * HUD and reports the offset as far as it went. An asked size or place shows until the render's status has it,
 * HUD_ASKED_MS has passed, the render reconnects or patchd fails to save the size; then the render's own. */
const HUD_MOVE_PX = 10, HUD_MOVE_MAX = 400, HUD_ASKED_MS = 300;
/* how long a load waits for the render to show the stored settings */
const STORED_MS = 1000;
const MOVES = { left: [-1, 0], right: [1, 0], up: [0, -1], down: [0, 1] };
/* The render's reasons summary() reads: an app (a Cat Clusters theme) that hosts the
 * map hides it, and the render's own link to cluster-render, down for a while or not yet;
 * the phone's stream with nothing decoded (stream_health.cpp: the render restarted in the
 * middle of it, as an install during a CarPlay session does, or its decoder gave up). */
const HOST_HIDDEN = 'hidden by the app it is shown in';
const RENDERER_DOWN = 'cluster renderer not reachable';
const RENDERER_WAIT = 'waiting for the cluster renderer';
const STREAM_LOST = /^Stream lost/;
/* On the HUD alone, the main page's line for the render's hud_why where the HUD's own words say more than its
 * state's: 'lost' the phone's map lost, 'shared' Working with the theme over it, true the HUD map line's words.
 * The others keep the state's line: no_phone_stream and blank (open the map in CarPlay), waiting (Starting), frozen,
 * no_renderer, refused, disabled. */
const HUD_ALONE = { stream_lost: 'lost', shared: 'shared', no_picture: true, stalled: true, slot_stock: true, slot_foreign: true,
    under_alert: true };
/* For this long after the head unit starts, a render not yet reachable is still starting. */
const BOOT_WAIT_S = 180;
/* The copy of the centre screen (the render's mirror): the cluster's choices in their order on the main page
 * (the phone's map; the copy while CarPlay is on the centre screen), the crops and frame rates the More page's
 * buttons step through, the test's minutes (the copy whatever the centre screen shows, never saved), and how long
 * a choice shows before the render's status has it. */
const MIRROR_MODES = ['off', 'carplay'];
/* A render with the copy's fine-tune: "map" the map alone (the render picks the route's view or the map around
 * the car by itself), "map_cards" the map with Google Maps' cards, the whole screen; one before it: CarPlay's
 * dock on the left or the right cut off, the whole screen. */
const MIRROR_CROPS = ['map', 'map_cards', 'full'];
const MIRROR_OLD_CROPS = ['dock_left', 'dock_right', 'full'];
/* The fine-tune's ends, as the render holds them: the scale -5..5, the shift -10..10 steps each way. */
const MIRROR_ZOOM_MAX = 5, MIRROR_SHIFT_MAX = 10;
const MIRROR_FPS = [5, 10, 15];
const MIRROR_TEST_MIN = 15;
const MIRROR_ASKED_MS = 3000;
/* The For checks line's rows for the render's words about the copy (mirror_detail, up to 200 characters, the
 * screen grabber's last failure at their end): one row of the HMI shows about 70 characters and does not scroll. */
const MIRROR_DETAIL_ROWS = 3;
const MIRROR_DETAIL_CHARS = 70;
/* CarPlay's Patch: the high panel and the stock media-bus sink, the capture path the render joins. */
const APPLY = Object.freeze({ cmd: 'apply', panel: 'high', mode: 'avb' });
/* CarPlay's views (patchd's "view"): "map" the plan as it is; "wide" (a wider safe area) and "classic" (the URLs
 * left as releases before 0.9.11 left them) were variants of the patch to test in the car in one build, no longer
 * offered. patchd keeps the one chosen and plans it at every Patch without a view, so a test view saved or running
 * (testView) counts as a patch to update: Patch then sends "view":"map", one press back to the map's plan. */
const TEST_VIEWS = ['wide', 'classic'];

/* A test view saved in patchd (any view but map) or planning the running carplay (view_applied); a patchd before
 * the views says neither. */
function testView(ps) {
    return !!ps && ((typeof ps.view === 'string' && ps.view !== 'map') || TEST_VIEWS.indexOf(ps.view_applied) >= 0);
}
/* The snapshot's line under For checks: the render's words (up to 160 characters) in SNAPSHOT_ROWS rows of
 * about MIRROR_DETAIL_CHARS. */
const SNAPSHOT_ROWS = 3;

/* text in rows of at most width characters, broken between words (a word longer than a row inside it), n rows,
 * '' for those not needed; the last holds the rest. */
function wrapRows(text, width, n) {
    const rows = [];
    let rest = text.replace(/\s+/g, ' ').replace(/^ | $/g, '');
    while (rows.length < n - 1 && rest.length > width) {
        const space = rest.lastIndexOf(' ', width);
        const cut = space > 0 ? space : width;
        rows.push(rest.slice(0, cut));
        rest = rest.slice(cut).replace(/^ /, '');
    }
    rows.push(rest);
    while (rows.length < n) {
        rows.push('');
    }
    return rows;
}

/* A text's width in a row's characters: a CJK character or a Hangul syllable counts twice (the HMI draws it twice
 * as wide). */
function rowWidth(text) {
    let n = 0;
    for (const ch of text) {
        const c = ch.codePointAt(0);
        n += (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0xF900 && c <= 0xFAFF) ||
            (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE6) ? 2 : 1;
    }
    return n;
}

/* The main page's line, one row of the HMI that does not scroll: about 71 characters show (rowWidth). */
const SUMMARY_CHARS = 71;

/* One newline-delimited-JSON stream socket, reconnecting while open.
 * link: 'down' | 'up' | 'absent' (ENOENT) | 'refused' (ECONNREFUSED) | 'failed'.
 * Emits 'connect' and 'close'; each parsed object goes to onMessage(msg). */
class LineSocket extends EventEmitter {
    constructor(options) {
        super();
        const o = options || {};
        this.path = o.path;
        this.retryMs = o.retryMs || RETRY_MS;
        this._log = o.log || { info() {}, warn() {} };
        this._onMessage = o.onMessage || function () {};
        this.link = 'down';
        this.linkCode = null;
        this._open = false;
        this._socket = null;
        this._buf = '';
        this._retryTimer = null;
        this._waiters = [];
    }

    open() {
        if (!this._open) {
            this._open = true;
            this._connect();
        }
    }

    close() {
        this._open = false;
        clearTimeout(this._retryTimer);
        this._retryTimer = null;
        if (this._socket) {
            /* forgotten here, so its late events cannot touch a new connection */
            this._socket.end();
            this._socket = null;
        }
        this.link = 'down';
        this._failWaiters();
    }

    connected() {
        return this.link === 'up';
    }

    send(obj) {
        if (this._socket && this.link === 'up') {
            this._socket.write(JSON.stringify(obj) + '\n');
        }
    }

    /* One request over this open connection: resolves to the first message
     * done(msg) accepts, or null on timeout or close. */
    request(obj, done, ms) {
        if (!this.connected()) {
            return Promise.resolve(null);
        }
        return new Promise((resolve) => {
            const w = { done, resolve, timer: null };
            w.timer = setTimeout(() => {
                const i = this._waiters.indexOf(w);
                if (i >= 0) {
                    this._waiters.splice(i, 1);
                    resolve(null);
                }
            }, ms);
            this._waiters.push(w);
            this.send(obj);
        });
    }

    _failWaiters() {
        const list = this._waiters;
        this._waiters = [];
        list.forEach((w) => {
            clearTimeout(w.timer);
            w.resolve(null);
        });
    }

    _connect() {
        if (!this._open || this._socket) {
            return;
        }
        const socket = net.connect(this.path);
        this._socket = socket;
        this._buf = '';
        socket.setEncoding('utf8');
        socket.on('connect', () => {
            if (this._socket === socket) {
                this._log.info(`connected to ${this.path}`);
                this.link = 'up';
                this.linkCode = null;
                this.emit('connect');
            }
        });
        socket.on('data', (chunk) => {
            if (this._socket === socket) {
                this._onData(chunk);
            }
        });
        socket.on('error', (err) => {
            if (this._socket !== socket) {
                return;
            }
            const code = (err && err.code) || 'ERROR';
            this.link = code === 'ENOENT' ? 'absent' : code === 'ECONNREFUSED' ? 'refused' : 'failed';
            this.linkCode = code;
            this._log.warn(`${this.path}: ${code}`);
        });
        socket.on('close', () => {
            if (this._socket !== socket) {
                return;
            }
            this._socket = null;
            if (this.link === 'up') {
                this._log.info(`${this.path}: connection closed`);
                this.link = 'refused';
            }
            this._failWaiters();
            this.emit('close');
            this._retryTimer = setTimeout(() => {
                this._retryTimer = null;
                this._connect();
            }, this.retryMs);
        });
    }

    _onData(chunk) {
        this._buf += chunk;
        let nl;
        while ((nl = this._buf.indexOf('\n')) >= 0) {
            const line = this._buf.slice(0, nl).trim();
            this._buf = this._buf.slice(nl + 1);
            if (!line) {
                continue;
            }
            let msg = null;
            try {
                msg = JSON.parse(line);
            } catch (e) {
                this._log.warn(`bad line from ${this.path}: ${line.slice(0, 80)}`);
            }
            if (msg) {
                for (let i = 0; i < this._waiters.length; i += 1) {
                    if (this._waiters[i].done(msg)) {
                        const w = this._waiters.splice(i, 1)[0];
                        clearTimeout(w.timer);
                        w.resolve(msg);
                        break;
                    }
                }
                this._onMessage(msg, line);
            }
        }
    }
}

/* patchd 0.8.0's Android Auto status for a command it turned away: busy or
 * an error, with the refusal's reason. */
function olderAaRefusal(msg) {
    const aa = msg.aa;
    return !!aa && (aa.state === 'busy' || aa.state === 'error') &&
        /^(changed moments ago|another operation|a restart is in progress|patchd is stopping|density must|card must)/.test(aa.reason || '');
}

/* A head unit that refuses every part of the tool (patchd's head-unit
 * conflict): not supported whatever is on disk, and no Patch button. */
function headUnitRefused(conflict) {
    return /^not supported on this car \(head unit:/.test(conflict || '');
}

/* A conflict no Patch can get past: a head unit that refuses our parts or
 * has no Android Auto, a cluster coding the patch is not made for (or one
 * that streams the map itself, built in), a build whose edit sites the
 * patcher cannot find or verify. It is shown whatever the section's state,
 * and Patch is not offered. */
function unsupported(conflict) {
    return headUnitRefused(conflict) || /^(no Android Auto|not supported on this cluster|built in on this cluster|not patchable)/.test(conflict || '') ||
        /no cluster display is coded/.test(conflict || '');
}

/* A conflict of the patch in memory that Patch plans again past (patchd
 * aaRetryable): a plan the patcher no longer reads as patched, or one the
 * library refused for the running process. */
function retryable(conflict) {
    return /^(not applied in memory|in-memory plan unusable)/.test(conflict || '');
}

/* A patch state the conflict keeps from being applied, in the words both
 * sections use; product names the section ('CarPlay', 'Android Auto').
 * patchd's reason itself goes to its log, never on screen. */
function conflictText(conflict, product) {
    return headUnitRefused(conflict) || /^no Android Auto/.test(conflict) ? t('Not supported on this head unit')
        : /no cluster display is coded/.test(conflict) ? t('Not supported — no cluster display')
        : /^not supported on this cluster/.test(conflict) ? t('Not supported — this cluster')
        : /^built in on this cluster/.test(conflict) ? t('Built in')
        : /^not patchable/.test(conflict) ? (product === 'CarPlay' ? t('Not supported — this CarPlay version') : t('Not supported — this Android Auto version'))
        : /unreadable/.test(conflict) ? t('Unavailable')
        : retryable(conflict) ? t('Failed — press Patch to try again')
        : t('Changed by another tool');
}

/* A change that failed: the conflict that refused it in the words both
 * sections use, else that it failed, and Patch where the section offers it. */
function failedText(st, product, canPatch) {
    const why = st.error || st.reason;
    if (st.conflict && why && why.indexOf(st.conflict) >= 0) {
        return conflictText(st.conflict, product);
    }
    if (why && /^(not supported|not patchable|built in)/.test(why)) {
        return conflictText(why, product);
    }
    return canPatch ? t('Failed — press Patch to try again') : t('Failed');
}

/* conflictText's state as summary() sorts it: 'builtIn', 'unsupported',
 * 'unavailable' (unreadable), 'fixable' (Patch plans again past it) or
 * 'broken' (changed by another tool). */
function conflictKind(conflict) {
    return /^built in on this cluster/.test(conflict || '') ? 'builtIn' : unsupported(conflict) ? 'unsupported'
        : /unreadable/.test(conflict || '') ? 'unavailable' : retryable(conflict) ? 'fixable' : 'broken';
}

/* failedText's state, sorted as conflictKind's. */
function failedKind(st, canPatch) {
    const why = st.error || st.reason;
    if (st.conflict && why && why.indexOf(st.conflict) >= 0) {
        return conflictKind(st.conflict);
    }
    if (why && /^(not supported|not patchable|built in)/.test(why)) {
        return conflictKind(why);
    }
    return canPatch ? 'fixable' : 'broken';
}

/* Where a render status shows the map: 'cluster', 'hud', 'both', 'off'
 * (neither), or null while it has not said. */
function shownOnOf(rs) {
    const said = (v) => v === 0 || v === 1;
    if (!said(rs.cluster) || !said(rs.hud)) {
        return null;
    }
    const cluster = rs.cluster === 1, hud = rs.hud === 1;
    return cluster && hud ? 'both' : cluster ? 'cluster' : hud ? 'hud' : 'off';
}

/* The render's commands for map settings as patchd keeps them: a display
 * turned on first, so a switch from one display to the other never passes
 * through neither, then the HUD's size, place and whether it stays shown
 * over BMW's pop-ups (from a patchd that has it). */
function renderCommands(s) {
    const on = (v) => (v ? '1' : '0');
    const shows = ['cluster', 'hud'].sort((a, b) => s[b] - s[a]);
    const hud = { cmd: 'hud', hud_width_pct: String(s.hud_width_pct), hud_x: String(s.hud_offset_x), hud_y: String(s.hud_offset_y) };
    if (s.hud_keep_shown === 0 || s.hud_keep_shown === 1) {
        hud.hud_keep_shown = on(s.hud_keep_shown);
    }
    return shows.map((d) => ({ cmd: d, on: on(s[d]) })).concat([hud]);
}

/* Whether the render's status shows map settings as patchd keeps them. A
 * render that says the HUD map's size and place as asked (hud_width_asked,
 * hud_x_asked, hud_y_asked) is compared by those: its HUD may hold the map to
 * less (a size to hud_max_pct, a wide map nearer the centre), which another
 * driver's settings could match too. An older one reports the size in
 * effect: one saved wider than its HUD shows as that HUD's widest
 * (hud_max_pct; HUD_OLD_MAX_PCT from a render that does not say, which holds
 * every HUD to it), or as saved while it does not know its HUD's size yet. */
function renderShows(rs, s) {
    let width, place;
    if (Number.isInteger(rs.hud_width_asked) && Number.isInteger(rs.hud_x_asked) && Number.isInteger(rs.hud_y_asked)) {
        width = rs.hud_width_asked === s.hud_width_pct;
        place = rs.hud_x_asked === s.hud_offset_x && rs.hud_y_asked === s.hud_offset_y;
    } else {
        const widest = Number.isInteger(rs.hud_max_pct) ? rs.hud_max_pct : HUD_OLD_MAX_PCT;
        width = rs.hud_width_pct === s.hud_width_pct || rs.hud_width_pct === Math.min(s.hud_width_pct, widest);
        place = rs.hud_x === s.hud_offset_x && rs.hud_y === s.hud_offset_y;
    }
    return rs.cluster === s.cluster && rs.hud === s.hud && width && place &&
        (!(s.hud_keep_shown === 0 || s.hud_keep_shown === 1) || rs.hud_keep_shown === undefined || rs.hud_keep_shown === s.hud_keep_shown);
}

/* After a zoom or turn-card value that waits for the next head-unit start. */
function afterRestart(waits) {
    return waits ? ` ${t('(after restart)')}` : '';
}

class WazeClusterControl extends EventEmitter {
    /* options: renderPath, patchPath, statusPath, pendingPath, aaPendingPath,
     * bootIdPath, retryMs, statusReadMs, log ({info, warn}). Emits 'change'
     * whenever a status text or a can*() flag may have changed. */
    constructor(options) {
        super();
        const o = options || {};
        this._log = o.log || { info() {}, warn() {} };
        this._uptime = o.uptime || (() => os.uptime());   /* seconds since the head unit started */
        this._pendingPath = o.pendingPath || PENDING_PATH;
        this._aaPendingPath = o.aaPendingPath || AA_PENDING_PATH;
        this._bootIdPath = o.bootIdPath || BOOT_ID_PATH;
        this._statusPath = o.statusPath || STATUS_PATH;
        this._statusReadMs = o.statusReadMs || STATUS_READ_MS;
        this._file = null;          /* while watching: the status file's {link, key, timer} */
        this._lastPatchCmd = 'apply';
        this._restartRequested = false;   /* a restart was asked for; waiting for the unit to go down */
        this._wakeTimer = null;
        this._forget();
        this.captureState = { state: 'unavailable' };
        this.renderStatus = null;   /* the render tool's last status while connected, or from its file while watching */
        /* what a map setting written now is for ({profile, own}), null while
         * none may be written; {} names none (a page without driver profiles) */
        this._writeTarget = () => ({});
        this._confirmWrite = () => Promise.resolve(true);
        this._loading = () => false;    /* the page loads the driver profile's settings: none shown */
        this._writeChain = Promise.resolve();
        this._stored = null;        /* map settings to show once the render has said what it shows */
        this._storedWaits = [];     /* showStored's, until the render shows them */
        this._isOpen = false;
        this._leave = null;         /* after watch(): the control socket goes once the writes asked are sent */
        this.writes = 0;            /* map settings written to patchd */
        this._askedMirror = null;   /* the copy's choice just sent to the render, until its status has it */
        this._askedMirrorTimer = null;

        this.render = new LineSocket({
            path: o.renderPath || RENDER_PATH,
            retryMs: o.retryMs,
            log: this._log,
            onMessage: (msg) => this._onRender(msg)
        });
        this.patch = new LineSocket({
            path: o.patchPath || PATCH_PATH,
            retryMs: o.retryMs,
            log: this._log,
            onMessage: (msg) => this._onPatch(msg)
        });

        /* a new connection's status decides: an asked change it never answered is dropped */
        const reset = () => {
            this.renderStatus = null;
            this._askedShownOn = null;
            this._clearAskedHud();
            this._clearAskedMirror();
            this.emit('change');
        };
        this.render.on('connect', reset);
        this.render.on('close', reset);
        this.patch.on('connect', () => { this._forget(); this.emit('change'); });
        this.patch.on('close', () => { this._forget(); this._restartRequested = false; this.emit('change'); });
    }

    /* target() -> {profile, own} for the driver profile's settings a map
     * setting is written for, {} for none named, or null while none may be
     * (greyed); confirm(w) -> Promise<bool>: w still holds, checked right
     * before the write is sent. */
    setWriteTarget(target, confirm, loading) {
        this._writeTarget = target;
        this._confirmWrite = confirm || (() => Promise.resolve(true));
        this._loading = loading || (() => false);
    }

    /* Map settings as [render command, patchd command] pairs, sent in the
     * order asked once confirm holds for their target; otherwise none is
     * sent and what was asked goes. */
    _write(pairs) {
        const w = this._writeTarget();
        if (!w) {
            return;
        }
        this._writeChain = this._writeChain.then(() => this._confirmWrite(w)).then((ok) => {
            if (!ok || !this.render.connected() || !this.connectedPatch()) {
                this._dropAsked();
                this.emit('change');
                return;
            }
            pairs.forEach(([r, msg]) => {
                this.render.send(r);
                this.writes++;
                this._inFlight++;
                this.patch.send('profile' in w ? Object.assign({}, msg, { profile: w.profile, own: w.own }) : msg);
            });
        }).catch((e) => this._log.warn(`map setting not written: ${e && e.message}`));
    }

    _dropAsked() {
        this._askedShownOn = null;
        this._clearAskedHud();
        clearTimeout(this._askedPosTimer);
        this._askedPos = null;
    }

    /* The render to the map settings stored for the driver profile in
     * effect, once it has said what it shows, unless it shows them. With
     * moved (patchd put other settings in effect, or refused a write), what
     * was asked and not yet shown gives way to them; without, a change asked
     * meanwhile keeps the render as it is. Resolves once the render shows
     * them, a change asked meanwhile keeps it, the page closes, or STORED_MS
     * has passed; at once, keeping nothing, once watch() has given the
     * control socket back (patchd's answers to the last writes come after
     * it): a later open() would push them over what changed meanwhile, and
     * the page loads the settings again when More shows. */
    showStored(settings, moved) {
        if (!this._isOpen && !this._leave) {
            return Promise.resolve();
        }
        this._stored = { settings, moved: !!moved || !!(this._stored && this._stored.moved) };
        const shown = new Promise((resolve) => {
            const w = { settings, resolve, timer: setTimeout(() => this._storedShown(w), STORED_MS) };
            this._storedWaits.push(w);
        });
        this._applyStored();
        this._storedShown();
        return shown;
    }

    /* The waits for stored settings the render shows now (w: that one, all: every one) end. */
    _storedShown(w, all) {
        const rs = this.renderStatus;
        this._storedWaits = this._storedWaits.filter((x) => {
            if (x === w || all || (rs && renderShows(rs, x.settings))) {
                clearTimeout(x.timer);
                x.resolve();
                return false;
            }
            return true;
        });
    }

    isOpen() {
        return this._isOpen;
    }

    _applyStored() {
        const st = this._stored, rs = this.renderStatus;
        if (!st || !rs || !this.render.connected() || shownOnOf(rs) === null) {
            return;
        }
        this._stored = null;
        const s = st.settings;
        const asked = !!this._askedShownOn || this._askedHud != null || !!this._askedPos;
        if (asked && !st.moved) {
            this._storedShown(null, true);
            return;
        }
        if (renderShows(rs, s)) {
            return;
        }
        this._dropAsked();
        renderCommands(s).forEach((m) => this.render.send(m));
        this.emit('change');
    }

    /* Open both sockets, each reconnecting while open; the status file is
     * no longer read. */
    open() {
        this._leave = null;
        this._stopFile();
        this._isOpen = true;
        this.render.open();
        this.patch.open();
    }

    /* Watch the map without the render's control socket: patchd's socket
     * (open, reconnecting) and the render's status file, read every
     * STATUS_READ_MS. Nothing new is sent to the render meanwhile (Show on
     * and the HUD's rows greyed, other commands dropped). After open(), the map settings already asked
     * go out first (each waits for its driver profile's check): the control
     * socket is closed, and the file read, once they have, unless the page
     * opened or closed again meanwhile. */
    watch() {
        this.patch.open();
        if (this._isOpen) {
            this._isOpen = false;
            const leave = this._leave = {};
            this._writeChain.then(() => {
                if (this._leave === leave) {
                    this._leave = null;
                    this._dropRender();
                    this._startFile();
                    this.emit('change');
                }
            });
            this.emit('change');
        } else if (!this._leave) {
            this._startFile();
        }
    }

    /* Close both and stop reading the file; the tools keep running. */
    close() {
        this._leave = null;
        this._dropRender();
        this._stopFile();
        this.patch.close();
        this._forget();
        clearTimeout(this._wakeTimer);
        this.emit('change');
    }

    /* The render's control socket closed, and what was asked of it dropped. */
    _dropRender() {
        clearTimeout(this._askedPosTimer);
        clearTimeout(this._turnCardExample);
        this._turnCardExample = null;
        this._askedPos = null;
        this._askedShownOn = null;
        this._stored = null;
        this._isOpen = false;
        this._storedShown(null, true);
        this._clearAskedHud();
        this._clearAskedMirror();
        this.render.close();
        this.renderStatus = null;
    }

    /* True while watching (watch(), not open()) with the control socket given back: the status file read. */
    watching() {
        return !!this._file;
    }

    /* The render's link as its status is read: the control socket's, or
     * while watching the status file's: 'down' until its first read, 'up'
     * with a status, 'absent' without the file, 'failed' for one that cannot
     * be read, holds no status, or shows the map but was not written again
     * for STATUS_STALE_MS (the render has stopped). */
    _renderLink() {
        return this._file ? this._file.link : this.render.link;
    }

    _startFile() {
        if (!this._file) {
            this._file = { link: 'down', key: null, timer: null };
            this._readFile(this._file);
        }
    }

    _stopFile() {
        if (this._file) {
            clearTimeout(this._file.timer);
            this._file = null;
            this.renderStatus = null;
        }
    }

    /* One read of the status file (its age, then its text); the next one
     * STATUS_READ_MS later, while still watching. */
    _readFile(f) {
        const done = (link, text, mtimeMs) => {
            if (this._file !== f) {
                return;
            }
            this._fileRead(f, link, text, mtimeMs);
            f.timer = setTimeout(() => this._readFile(f), this._statusReadMs);
        };
        fs.stat(this._statusPath, (err, st) => {
            if (err) {
                done(err.code === 'ENOENT' ? 'absent' : 'failed');
                return;
            }
            fs.readFile(this._statusPath, 'utf8', (err2, text) => {
                if (err2) {
                    done(err2.code === 'ENOENT' ? 'absent' : 'failed');
                } else {
                    done('up', text, st.mtimeMs);
                }
            });
        });
    }

    /* The file's read: its status in effect when it holds one and is not a
     * stale showing; 'change' only when the link or the status changed. */
    _fileRead(f, link, text, mtimeMs) {
        let msg = null;
        if (link === 'up') {
            try {
                msg = JSON.parse(text);
            } catch (e) {
                msg = null;
            }
            if (!msg || msg.ev !== 'status' || (msg.state === 'showing' && Date.now() - mtimeMs > STATUS_STALE_MS)) {
                link = 'failed';
                msg = null;
            }
        }
        const key = msg ? `up\n${text}` : link;
        if (key === f.key) {
            return;
        }
        if (link !== f.link) {
            this._log.info(`${this._statusPath}: ${link}`);
        }
        f.key = key;
        f.link = link;
        if (msg) {
            this._onRender(msg);
        } else {
            this.renderStatus = null;
            this.emit('change');
        }
    }

    connectedRender() {
        return this.render.connected();
    }

    /* The control socket connected and the page's to act on: open(), not
     * while watch() waits for the writes already asked to give it back. */
    _renderOwn() {
        return this._isOpen && this.render.connected();
    }

    /* A command to the render the page asks for: only after open(), not while watch() gives the socket back. */
    _send(msg) {
        if (this._isOpen) {
            this.render.send(msg);
        }
    }

    connectedPatch() {
        return this.patch.connected();
    }

    /* True while patchd runs an operation, CarPlay's, Android Auto's or a
     * restart, or a restart was asked for: no other is taken. */
    busy() {
        const ps = this.patchStatus;
        return this._restartRequested || !!(ps && (ps.busy || ps.state === 'busy' || (ps.aa && ps.aa.state === 'busy') ||
            (ps.restart && ps.restart.state === 'restarting')));
    }

    /* ---- CarPlay ---- */
    /* No view: patchd plans the one it saved; map while a test view is saved or running (testView). */
    enableMap() {
        if (this.canEnable()) {
            this._lastPatchCmd = 'apply';
            this.patch.send(testView(this.patchStatus) ? Object.assign({}, APPLY, { view: 'map' }) : APPLY);
        }
    }

    disableMap() {
        if (this.canDisable()) {
            this._lastPatchCmd = 'revert';
            this.patch.send({ cmd: 'revert' });
        }
    }

    /* ---- where the map shows: the cluster, the HUD (experimental), both or neither (Off) ---- */
    /* 'cluster', 'hud', 'both' or 'off': as just asked for until the render
     * reports it, else as the render last said; null while it has not. */
    shownOn() {
        if (this._loading()) {
            return null;
        }
        return this._askedShownOn || (this.renderStatus && shownOnOf(this.renderStatus));
    }

    /* Whether the map shows on the cluster / the HUD; null while the render has not said. */
    clusterOn() {
        return this._shows('cluster');
    }

    hudOn() {
        return this._shows('hud');
    }

    _shows(display) {
        const rs = this.renderStatus;
        if (!this._askedShownOn && !(rs && (rs[display] === 0 || rs[display] === 1))) {
            return null;
        }
        const on = this.shownOn();
        return on === null ? null : on === 'both' || on === display;
    }

    /* A choice goes to the render and is saved by patchd, for the driver
     * profile's settings in effect: both connected, the profile settled. */
    canChooseShownOn() {
        return this._renderOwn() && this.connectedPatch() && this.clusterOn() !== null && this.hudOn() !== null &&
            !!this._writeTarget();
    }

    /* Shows the map on the cluster, the HUD, both or neither ('off': BMW's
     * own content on both): the render at once, patchd saves it. A display
     * turned on goes first, so a switch from one display to the other never
     * passes through neither. */
    showOn(choice) {
        if (!SHOWN_ON.includes(choice) || !this.canChooseShownOn() || choice === this.shownOn()) {
            return;
        }
        const want = { cluster: choice === 'cluster' || choice === 'both', hud: choice === 'hud' || choice === 'both' };
        const changes = ['cluster', 'hud'].filter((d) => this._shows(d) !== want[d]).sort((a, b) => want[b] - want[a]);
        this._askedShownOn = choice;
        this._write(changes.map((d) => [{ cmd: d, on: want[d] ? '1' : '0' }, { cmd: d, on: want[d] ? 1 : 0 }]));
        this.emit('change');
    }

    /* True while cluster-render's mapping guard keeps the HUD off. */
    hudDisabled() {
        const rs = this.renderStatus;
        return !!(rs && rs.hud_state === 'disabled');
    }

    hudText() {
        return t('HUD map: {0}', this._hudState());
    }

    /* The HUD map line: unavailable, off, or as the render says it: why the HUD map is not shown (hud_why);
     * with a render that does not say, or a code the app does not know, by the HUD feed's state as before. */
    _hudState() {
        const on = this.hudOn();
        if (this._renderLink() !== 'up' || on === null) {
            return t('Unavailable');
        }
        if (!on) {
            return t('Off');
        }
        if (this._hudStarting()) {
            return this.renderStatus.hud_state === 'starting' ? t('Starting…') : t('Waiting for iDrive to start');
        }
        const why = this._hudWhyText(this.renderStatus.hud_why);
        if (why !== null) {
            return why;
        }
        if (this.hudDisabled()) {
            return t('Disabled after errors');
        }
        switch (this.renderStatus.hud_state) {
        case 'showing':
            return t('Showing');
        case 'starting':
            return t('Starting…');
        case 'error':
            return t('Error');
        case 'frozen':
            return t('Frozen');
        case 'off':
            return t('Off');
        default:
            return t('Waiting for the phone');
        }
    }

    /* True while the HUD's feed has no link to cluster-render yet (hud_why no_renderer) in its first seconds
     * (hud_state starting) or while iDrive starts (BOOT_WAIT_S): cluster-render not up yet, no reason to name. */
    _hudStarting() {
        const rs = this.renderStatus;
        return !!rs && rs.hud_why === 'no_renderer' && (rs.hud_state === 'starting' || this._uptime() < BOOT_WAIT_S);
    }

    /* The HUD map line's words for the render's hud_why ('' while the map shows), null for none or a code the
     * app does not know. */
    _hudWhyText(why) {
        const words = {
            '': t('Showing'),
            off: t('Off'),
            disabled: t('Disabled after errors'),
            no_renderer: t('No link to Cluster renderer'),
            refused: t('Refused by Cluster renderer'),
            no_phone_stream: t('The phone sends no cluster map'),
            stream_lost: t("Phone's map lost — reconnect the phone"),
            no_picture: t('Waiting for the first frame'),
            blank: t('The phone sends a blank map'),
            frozen: t('Frozen'),
            slot_stock: t('HUD taken by BMW'),
            slot_foreign: t('HUD taken by another app'),
            under_alert: t('A HUD test runs over it'),
            waiting: t('Waiting for its turn'),
            stalled: t('The phone stopped sending frames'),
            shared: t('A Cat Clusters HUD theme draws over it')
        };
        return typeof why === 'string' && Object.prototype.hasOwnProperty.call(words, why) ? words[why] : null;
    }

    /* Why the HUD map is not shown in short, for the end of the main page's line (no "HUD" twice there); null
     * while it shows or is off, and for none or a code the app does not know. */
    _hudWhyShort(why) {
        const short = {
            stream_lost: t('Reconnect the phone'),
            slot_stock: t('Taken by BMW'),
            slot_foreign: t('Taken by another app'),
            under_alert: t('Test running'),
            shared: t('Cat Clusters theme over it')
        };
        if (why === '' || why === 'off') {
            return null;
        }
        return Object.prototype.hasOwnProperty.call(short, why) ? short[why] : this._hudWhyText(why);
    }

    /* The main page's line while the cluster's part works (text): with Show on both and the HUD map not shown,
     * why, in short, at its end; the cluster's part as Working where the whole line would not fit its row. Not
     * while the HUD's feed starts (_hudStarting). */
    _withHud(text) {
        const rs = this.renderStatus;
        const hud = this.shownOn() === 'both' && rs && !this._hudStarting() ? this._hudWhyShort(rs.hud_why) : null;
        if (!hud) {
            return text;
        }
        const line = t('{0} · HUD: {1}', text, hud);
        return rowWidth(t('Cluster map: {0}', line)) <= SUMMARY_CHARS ? line : t('{0} · HUD: {1}', t('Working'), hud);
    }

    /* ---- the HUD map's size ---- */
    hudWidth() {
        if (this._loading()) {
            return null;
        }
        if (this._askedHud != null) {
            return this._askedHud;
        }
        const v = this.renderStatus && this.renderStatus.hud_width_pct;
        return typeof v === 'number' ? v : null;
    }

    /* At the widest the render's HUD shows, the line says so: a slider step
     * past it goes back to it. */
    hudSizeText() {
        const w = this.hudWidth();
        return t('Size: {0}', w == null ? '—' : w === 0 ? t('Standard') : w === this.hudMaxPct() ? t('{0} % (widest)', w) : t('{0} %', w));
    }

    /* The size and place change only while the HUD is on and not disabled. */
    canChangeHudSize() {
        return this.canChooseShownOn() && this.hudOn() === true && !this.hudDisabled();
    }

    /* The size as a slider position, 0 (HUD_MIN_PCT) to HUD_SIZE_STEPS
     * (HUD_MAX_PCT); Standard sits at the step at or below its ~57 %. Null
     * while the render has not said. */
    hudSizeStep() {
        const w = this.hudWidth();
        if (w == null) {
            return null;
        }
        const pct = Math.max(HUD_MIN_PCT, Math.min(HUD_MAX_PCT, w || HUD_STANDARD_PCT));
        return Math.floor((pct - HUD_MIN_PCT) / HUD_STEP_PCT);
    }

    /* The widest the render's HUD shows: its status's hud_max_pct (once the
     * HUD map's feed knows the HUD's size), otherwise HUD_OLD_MAX_PCT (a
     * render that does not say holds every HUD to it). */
    hudMaxPct() {
        const m = this.renderStatus && this.renderStatus.hud_max_pct;
        return Number.isInteger(m) && m >= HUD_MIN_PCT && m <= HUD_MAX_PCT ? m : HUD_OLD_MAX_PCT;
    }

    /* The HUD map at a slider position: the render at once, patchd saves it.
     * A step past the widest asks for the widest; when that is the size
     * already, nothing is sent and the slider goes back to its step. */
    setHudSizeStep(step) {
        if (!Number.isInteger(step) || step < 0 || step > HUD_SIZE_STEPS || !this.canChangeHudSize() || step === this.hudSizeStep()) {
            return;
        }
        const pct = Math.min(HUD_MIN_PCT + step * HUD_STEP_PCT, this.hudMaxPct());
        if (pct === this.hudWidth()) {
            this.emit('change');
            return;
        }
        this._askedHud = pct;
        clearTimeout(this._askedHudTimer);
        this._askedHudTimer = setTimeout(() => {
            this._askedHud = null;
            this.emit('change');
        }, HUD_ASKED_MS);
        this._write([[{ cmd: 'hud', hud_width_pct: String(pct) }, { cmd: 'hud-size', hud_width_pct: pct }]]);
        this.emit('change');
    }

    _clearAskedHud() {
        clearTimeout(this._askedHudTimer);
        this._askedHud = null;
    }

    /* ---- where the HUD map is: moved from its centre, in HUD pixels ---- */
    hudOffset() {
        if (this._loading()) {
            return null;
        }
        if (this._askedPos) {
            return this._askedPos;
        }
        const s = this.renderStatus;
        return s && typeof s.hud_x === 'number' ? [s.hud_x, s.hud_y] : null;
    }
    /* Whether a move that way can change anything: as the size, except sideways at the whole
     * width (100 % where the render's HUD shows 100 %, the F Series HUD: no room sideways). */
    canMoveHud(dir) {
        const d = MOVES[dir];
        return !!d && this.canChangeHudSize() && !(d[0] && this.hudWidth() === HUD_MAX_PCT && this.hudMaxPct() === HUD_MAX_PCT);
    }
    /* Moves it a step (left / right / up / down): the render moves it at once, patchd saves it.
     * The way it moves goes from where it is, never against the press from the place asked (the
     * render's hud_x_asked / hud_y_asked): a place the HUD holds nearer the centre stays as asked
     * until a press the other way, which moves the map at once. The other way keeps the place as
     * asked, so a wide map the HUD holds keeps the driver's place for a narrower size. */
    moveHud(dir) {
        const d = MOVES[dir];
        const at = this.hudOffset();
        if (!d || !at || !this.canMoveHud(dir)) {
            return;
        }
        const asked = this._askedPos || this._hudAskedPos() || at;
        const clamp = (v) => Math.max(-HUD_MOVE_MAX, Math.min(HUD_MOVE_MAX, v));
        const to = (i) => {
            if (!d[i]) {
                return asked[i];
            }
            const v = clamp(at[i] + d[i] * HUD_MOVE_PX);
            return d[i] > 0 ? Math.max(asked[i], v) : Math.min(asked[i], v);
        };
        const x = to(0), y = to(1);
        if (x !== asked[0] || y !== asked[1]) {
            this._setHudPos(x, y);
        }
    }
    /* The place as asked, from a render that says it; null otherwise. */
    _hudAskedPos() {
        const s = this.renderStatus;
        return s && Number.isInteger(s.hud_x_asked) && Number.isInteger(s.hud_y_asked) ? [s.hud_x_asked, s.hud_y_asked] : null;
    }
    /* Offered while the map is moved, or a place is asked that the HUD holds nearer the centre. */
    canCentreHud() {
        const at = this.hudOffset();
        const asked = this._askedPos || this._hudAskedPos() || at;
        return this.canChangeHudSize() && !!at && (at[0] !== 0 || at[1] !== 0 || asked[0] !== 0 || asked[1] !== 0);
    }
    centreHud() {
        if (this.canCentreHud()) {
            this._setHudPos(0, 0);
        }
    }
    _setHudPos(x, y) {
        this._askedPos = [x, y];
        clearTimeout(this._askedPosTimer);
        this._askedPosTimer = setTimeout(() => {
            this._askedPos = null;
            this.emit('change');
        }, HUD_ASKED_MS);
        this._write([[{ cmd: 'hud', hud_x: String(x), hud_y: String(y) }, { cmd: 'hud-pos', hud_x: x, hud_y: y }]]);
        this.emit('change');
    }
    /* ---- the HUD map over BMW's pop-ups ---- */
    /* True while the HUD map stays shown over them, false while it gives way;
     * null while the render has not said. */
    hudKeepShown() {
        if (this._loading()) {
            return null;
        }
        const v = this.renderStatus && this.renderStatus.hud_keep_shown;
        return v === 0 || v === 1 ? v === 1 : null;
    }
    /* Changes as the size and place do. */
    canKeepHud() {
        return this.canChangeHudSize() && this.hudKeepShown() !== null;
    }
    /* Flips it: the render at once, patchd saves it; the render's next status shows it. */
    toggleHudKeep() {
        if (this.canKeepHud()) {
            const keep = !this.hudKeepShown();
            this._write([[{ cmd: 'hud', hud_keep_shown: keep ? '1' : '0' }, { cmd: 'hud-keep-shown', on: keep ? 1 : 0 }]]);
        }
    }

    /* ---- the HUD's turn arrow ---- */
    /* Whether the render draws it: true while its status has hud_turn_card, false for one without it (a render
     * before it), null while it has not said. */
    hudTurnCardSupported() {
        const rs = this.renderStatus;
        return this._renderLink() === 'up' && rs ? rs.hud_turn_card === 0 || rs.hud_turn_card === 1 : null;
    }

    /* The setting: true while on, false while off, null while not known. */
    hudTurnCard() {
        return this.hudTurnCardSupported() ? this.renderStatus.hud_turn_card === 1 : null;
    }

    /* The setting goes to the render alone (it saves it), whatever the HUD shows now. */
    canSetHudTurnCard() {
        return this._renderOwn() && this.hudTurnCard() !== null;
    }

    /* Flips it; the render's next status shows it. */
    toggleHudTurnCard() {
        if (this.canSetHudTurnCard()) {
            this.render.send({ cmd: 'turn_card', hud: this.hudTurnCard() ? '0' : '1' });
        }
    }

    /* The line under it: shown, turned off, no manoeuvre to show, or no live map on the HUD to show it over. */
    hudTurnCardText() {
        const v = this.hudTurnCardSupported() ? this.renderStatus.hud_card : null;
        const names = { on: t('Shown'), off: t('Turned off'), no_route: t('No route'), no_map: t('No map on the HUD') };
        const text = Object.prototype.hasOwnProperty.call(names, v) ? names[v] : this.hudTurnCard() === false ? names.off : '—';
        return t('HUD arrow: {0}', text);
    }

    hudPositionText() {
        const at = this.hudOffset();
        if (!at) {
            return t('Position: {0}', '—');
        }
        const [x, y] = at;
        if (!x && !y) {
            return t('Position: {0}', t('Centre'));
        }
        const h = x > 0 ? t('{0} px right', x) : x < 0 ? t('{0} px left', -x) : '';
        const v = y > 0 ? t('{0} px down', y) : y < 0 ? t('{0} px up', -y) : '';
        return t('Position: {0}', h && v ? t('{0}, {1}', h, v) : h || v);
    }

    /* CarPlay's Patch button is offered for an original (never patched, or reverted), an
     * unknown or failed state, or an outdated patch, with nothing pending. */
    canEnable() {
        const ps = this._idleStatus();
        return !!ps && !unsupported(ps.conflict) &&
            (['original', 'unknown', 'error'].includes(ps.state) || (ps.state === 'patched' && this._outdated(ps)));
    }

    /* Remove patch is offered while something of ours is on disk, pending
     * or not (patchd's removable); a daemon that does not say, while
     * patched, partly patched or failed with nothing pending. */
    canDisable() {
        const ps = this.patchStatus;
        if (!this.connectedPatch() || !ps || this.busy()) {
            return false;
        }
        return ps.removable !== undefined ? ps.removable : !this.pending() && ['patched', 'unknown', 'error'].includes(ps.state);
    }

    /* The daemon's status while a CarPlay change can start, else null. */
    _idleStatus() {
        const ps = this.patchStatus;
        return this.connectedPatch() && ps && !this.busy() && !this.pending() ? ps : null;
    }

    /* The change waiting for the next head-unit start: "apply", "revert",
     * "unknown" (a daemon that does not say which), or null. From the daemon,
     * else from its marker, which the install writes before the daemon runs. */
    pending() {
        const ps = this.patchStatus;
        if (this.patch.link === 'up') {
            return ps && ps.pending ? ps.pending : ps && ps.carplay === 'deferred' ? 'unknown' : null;
        }
        return this._marker(this._pendingPath);
    }

    statusText() {
        return t('Status: {0}', this._carplayState());
    }

    /* CarPlay's patch, in the words both sections use. */
    _carplayState() {
        return this._carplay().text;
    }

    /* CarPlay's patch: {kind, text}, the text in the words both sections
     * use, the kind as summary() and canFix() sort it: 'connecting',
     * 'unavailable', 'patchedAfterRestart', 'removedAfterRestart',
     * 'patching', 'removing', 'unsupported', 'builtIn', 'fixable' (Patch
     * puts it right), 'broken' or 'patched'. */
    _carplay() {
        const is = (kind, text) => ({ kind, text });
        const p = this.patch.link;
        if (p === 'down') {
            return is('connecting', t('Connecting…'));
        }
        const pending = this.pending(), ps = this.patchStatus;
        if (pending === 'apply' && ps && unsupported(ps.conflict)) {
            return is(conflictKind(ps.conflict), conflictText(ps.conflict, 'CarPlay'));
        }
        if (pending) {
            return pending === 'revert' ? is('removedAfterRestart', t('Removed after restart'))
                : is('patchedAfterRestart', t('Patched after restart'));
        }
        if (p !== 'up' || !ps) {
            return p === 'up' ? is('connecting', t('Connecting…')) : is('unavailable', t('Unavailable'));
        }
        if (ps.state === 'busy' || ps.busy === 'carplay') {
            return this._lastPatchCmd === 'revert' ? is('removing', t('Removing patch…')) : is('patching', t('Patching…'));
        }
        if (ps.state === 'error') {
            const canPatch = this.canEnable();
            return unsupported(ps.conflict) ? is(conflictKind(ps.conflict), conflictText(ps.conflict, 'CarPlay'))
                : is(failedKind(ps, canPatch), failedText(ps, 'CarPlay', canPatch));
        }
        if (ps.recovered && ps.state !== 'patched' && !unsupported(ps.conflict)) {
            return is('fixable', t('Removed — head unit kept restarting'));
        }
        if (ps.conflict && (ps.state !== 'patched' || unsupported(ps.conflict))) {
            return is(conflictKind(ps.conflict), conflictText(ps.conflict, 'CarPlay'));
        }
        if (ps.state === 'patched') {
            return this._outdated(ps) ? is('fixable', t('Update needed')) : is('patched', t('Patched'));
        }
        /* Not applied: turned off with Remove patch, or not yet (an install
         * that could not plan it, a car software update since). */
        return ps.state === 'original' ? is('fixable', ps.removed === 'user' ? t('Removed') : t('Not patched'))
            : is('broken', t('Partly patched'));
    }

    /* The main page's Patch: CarPlay's Patch while its state asks for it
     * (Not patched, Removed, Update needed, removed after failed starts, a
     * failure Patch tries again), not for one only Logs explain. */
    canFix() {
        return this.canEnable() && this._carplay().kind === 'fixable';
    }

    /* True while an app hosts the cluster map in its own layout (a Cat
     * Clusters theme): the render says so, or that the app hides it. */
    hostedMap() {
        const rs = this.renderStatus;
        return !!rs && (rs.hosted === 1 || rs.reason === HOST_HIDDEN);
    }

    /* The main page's line: the map in a few plain words, the same while
     * nothing but numbers change (no frame rates); the render's own words
     * go to detailText(). */
    summary() {
        return t('Cluster map: {0}', this._summary());
    }

    /* The first that holds: a change waiting for a restart; the copy of the
     * centre screen on the cluster (it needs no patch); CarPlay's patch not
     * there or under way (while Android Auto's is not in effect); Show on
     * Off; the render not reachable; the phone's map shown while the copy is
     * chosen, and why the copy is not; the map hosted, shown, starting,
     * frozen or wrong; the phone's map lost (reconnect the phone); on the HUD
     * alone why the HUD map is not shown (HUD_ALONE); else waiting for the
     * phone's map. Where the cluster's part works (the copy but for its test,
     * the phone's map, a theme's), why the HUD map is not shown at its end
     * while Show on is both (_withHud). */
    _summary() {
        if (this.restartNeeded()) {
            return t('Restart iDrive to finish');
        }
        if (this._mirrorOnCluster()) {
            /* the copy's test keeps its own line, minutes and all: the HUD's reason is on More */
            return this.mirrorTesting() ? t('Copy of the centre screen (test, {0} min left)', this._mirrorTestMin())
                : this._withHud(t('Copy of the centre screen'));
        }
        const cp = this._carplay().kind, viaAa = this._inEffect.androidAuto;
        if (!viaAa && cp === 'unsupported') {
            return t('Not supported in this car');
        }
        if (!viaAa && cp === 'builtIn') {
            return t('Built into this car');
        }
        if (!viaAa && cp === 'fixable') {
            return t('Not connected to CarPlay — press {0}', t('Patch'));
        }
        switch (cp) {
        case 'patchedAfterRestart':
            return t('Connects after a restart');
        case 'removedAfterRestart':
            return t('Restart iDrive to finish');
        case 'patching':
            return t('Connecting to CarPlay…');
        case 'removing':
            return t('Disconnecting from CarPlay…');
        default:
            break;
        }
        const on = this.shownOn();
        if (on === 'off') {
            return t('Turned off in {0}', t('Show on'));
        }
        const link = this._renderLink(), rs = this.renderStatus;
        const early = this._uptime() < BOOT_WAIT_S;
        if (link === 'down' || (link === 'up' && !rs)) {
            return t('Connecting…');
        }
        if (link !== 'up' || rs.reason === RENDERER_DOWN) {
            return early ? t('Waiting for iDrive to start') : t('No link to Cluster renderer — update it in the Store');
        }
        if (rs.reason === RENDERER_WAIT && early) {
            return t('Waiting for iDrive to start');
        }
        /* On the HUD alone the render has no cluster feed to give a reason
         * (state off) and passes on only the HUD feed's state, so a lost
         * link to cluster-render reads as a bare error: just after the head
         * unit started, most likely cluster-render not up yet; later it
         * stays Something is wrong (README: If the map doesn't show). */
        if (on === 'hud' && rs.state === 'off' && !rs.reason && rs.hud_state === 'error' && early) {
            return t('Waiting for iDrive to start');
        }
        /* only while the phone's map shows (in a theme's window or not): a frozen, lost or failed phone
         * map, and a theme's window that hides it, keep their own lines below */
        const phone = on !== 'hud' && rs.state === 'showing' ? this._mirrorPhoneText() : '';
        if (phone) {
            return this._withHud(phone);
        }
        if (on !== 'hud' && this.hostedMap() && (rs.state === 'showing' || rs.reason === HOST_HIDDEN)) {
            return this._withHud(t('Working inside the Cat Clusters theme'));
        }
        /* the phone's map lost (its stream with nothing decoded): only reconnecting the phone brings it back, on the
         * cluster and the HUD alike; so while the copy is chosen and this page, not CarPlay, is on the centre screen */
        if (on !== 'hud' && rs.state === 'idle' && STREAM_LOST.test(rs.reason || '')) {
            return this._phoneLost();
        }
        /* on the HUD alone this line is the HUD's: why its map is not shown, where the render says it and the HUD's
         * own words say more than its state's (the others keep the state's lines below) */
        const hudWhy = on === 'hud' && !this._hudStarting() && typeof rs.hud_why === 'string' &&
            Object.prototype.hasOwnProperty.call(HUD_ALONE, rs.hud_why) ? HUD_ALONE[rs.hud_why] : undefined;
        if (hudWhy === 'lost') {
            return this._phoneLost();
        }
        if (hudWhy === 'shared') {
            return t('{0} · HUD: {1}', t('Working'), this._hudWhyShort('shared'));
        }
        if (hudWhy) {
            return this._hudWhyText(rs.hud_why);
        }
        switch (on === 'hud' ? rs.hud_state : rs.state) {
        case 'showing':
            return on === 'hud' ? t('Working on the HUD')
                : this._withHud(on === 'both' && rs.hud_state === 'showing' ? t('Working on the cluster and the HUD') : t('Working'));
        case 'starting':
            return t('Starting…');
        case 'frozen':
            return t('Picture frozen — reconnect the phone');
        case 'unsupported':
            return t('Not supported in this car');
        case 'error':
        case 'disabled':
            return t('Something is wrong — see More › Logs');
        default:
            return cp === 'broken' ? t('Something is wrong — see More › Logs') : t('Waiting for the map — open it in CarPlay');
        }
    }

    /* The phone's map lost: reconnect the phone; in short where the whole line would not fit its row. */
    _phoneLost() {
        const lost = t("Phone's map lost — reconnect the phone");
        return rowWidth(t('Cluster map: {0}', lost)) <= SUMMARY_CHARS ? lost : t('Reconnect the phone');
    }

    /* The More page's line for checks: the render's own words, frame rate and all. */
    detailText() {
        return t('Details: {0}', this._mapState());
    }

    /* The cluster map row: the shared render's map, while CarPlay's patch
     * is in effect (on disk with nothing pending) or the running aapd runs
     * Android Auto's, as the last status outside a change said (a running
     * or failed change keeps it). */
    mapText() {
        return t('Cluster map: {0}', this._mapState());
    }

    _mapState() {
        if ((!this._inEffect.carplay && !this._inEffect.androidAuto) || this.clusterOn() === false) {
            return t('Off');
        }
        if (this._renderLink() !== 'up') {
            return t('Unavailable');
        }
        const rs = this.renderStatus;
        switch (rs && rs.state) {
        case 'starting':
            return t('Starting…');
        case 'showing':
            return t('Showing {0}', rs.page || t('map')) + (rs.reason ? ` — ${rs.reason}` : '');
        case 'error':
            return t('Error');
        case 'frozen':
            return t('Frozen');
        case 'unsupported':
            return t('Unavailable');
        default:
            return (rs && rs.reason) || t('Waiting for the phone');
        }
    }

    /* A patch other than the one CarPlay's Patch button writes: another capture sink,
     * panel or size, a safe area other than the daemon's default (which it reports as
     * none), the URLs the phone is asked for in a form an earlier release wrote, or a
     * test view's plan saved or running (testView: Patch puts map back). */
    _outdated(ps) {
        return !!((ps.mode && ps.mode !== 'avb') || (ps.panel && ps.panel !== 'high') ||
            (ps.res && ps.res !== SIZE) || ps.safe || ps.mapurl === 'outdated' || testView(ps));
    }

    /* ---- the turn card over the map ---- */
    /* Where the render draws the turn card, as it last said: 'off',
     * 'bottom' or 'top'; null while it has not (not connected, or a tool
     * without the card). */
    turnCard() {
        const v = this.renderStatus && this.renderStatus.turn_card;
        return TURN_CARD_MODES.indexOf(v) >= 0 ? v : null;
    }

    turnCardText() {
        const names = { off: t('Off'), bottom: t('Below the arrow'), top: t('At the top') };
        const mode = this.turnCard();
        return t('Turn card: {0}', mode === null ? '\u2014' : names[mode]);
    }

    /* The line under the turn card's rows: the setting to change while one
     * keeps the card's manoeuvres away (the tool's turn_card_blocked, "off"
     * or "assisted_driving_view"); '' otherwise, and with a tool that does
     * not report it. */
    turnCardHint() {
        if (this.hostedMap()) {
            return t('No turn card inside a Cat Clusters theme');
        }
        const v = this.renderStatus && this.renderStatus.turn_card_blocked;
        return v === 'off' || v === 'assisted_driving_view'
            ? t('Instrument cluster › Central display area: Map view or Route preview') : '';
    }

    /* The card follows the map on the cluster, in its own slot: none while
     * an app hosts the map. */
    canSetTurnCard() {
        return this.turnCard() !== null && this.clusterOn() !== false && !this.hostedMap();
    }

    /* The next of off, below the arrow, at the top; the render's next
     * status shows it. */
    nextTurnCard() {
        if (this.canSetTurnCard()) {
            const next = TURN_CARD_MODES[(TURN_CARD_MODES.indexOf(this.turnCard()) + 1) % TURN_CARD_MODES.length];
            this._send({ cmd: 'turn_card', mode: next });
        }
    }

    canShowTurnCardExample() {
        return this.canSetTurnCard() && this.turnCard() !== 'off';
    }

    /* An example manoeuvre on the card for TURN_CARD_EXAMPLE_MS, to see
     * where it lands on the cluster. */
    showTurnCardExample() {
        if (!this._isOpen || !this.canShowTurnCardExample()) {
            return;
        }
        this.render.send({ cmd: 'maneuver', kind: 'left', distance: '200 m', road: t('Example street') });
        clearTimeout(this._turnCardExample);
        this._turnCardExample = setTimeout(() => {
            this._turnCardExample = null;
            this.render.send({ cmd: 'maneuver', kind: 'none' });
        }, TURN_CARD_EXAMPLE_MS);
    }

    /* ---- the copy of the centre screen (the render's mirror) ---- */
    /* Whether the render has the copy: true while its status has the mirror
     * field, false for one without it (a render before the copy, or one with
     * it left out), null while the render has not said. Every row of the copy
     * follows it: none with a render without it. */
    mirrorSupported() {
        const rs = this.renderStatus;
        return this._renderLink() === 'up' && rs ? typeof rs.mirror === 'string' : null;
    }

    /* The cluster's choice: 'off' (the phone's map) or 'carplay' (the copy
     * while CarPlay is on the centre screen), as just asked until the
     * render's status has it, else as the render says; null while it has not
     * said, and while a test runs (the render does not say the choice then). */
    mirrorMode() {
        if (!this.mirrorSupported()) {
            return null;
        }
        if (this._askedMirror) {
            return this._askedMirror;
        }
        const m = this.renderStatus.mirror;
        return MIRROR_MODES.indexOf(m) >= 0 ? m : null;
    }

    /* True while the render runs the test: the copy whatever the centre screen shows. */
    mirrorTesting() {
        return !!this.mirrorSupported() && this.renderStatus.mirror === 'test';
    }

    /* The test's minutes left, at least 1 while it runs. */
    _mirrorTestMin() {
        const v = this.renderStatus && this.renderStatus.mirror_test_min;
        return Math.max(1, typeof v === 'number' && isFinite(v) ? Math.ceil(v) : 0);
    }

    /* The choice is made while the map shows on the cluster, not during a test (it has its own Stop). */
    canChooseMirror() {
        return !!this.mirrorSupported() && !this.mirrorTesting() && this.clusterOn() === true;
    }

    /* The copy or the phone's map on the cluster: one command to the render, which saves it. The choice
     * it has goes again while the copy has failed: that is what takes the render out of it (after too
     * many failures, or the render's restart during the copy). */
    setMirror(mode) {
        if (!this._isOpen || MIRROR_MODES.indexOf(mode) < 0 || !this.canChooseMirror() ||
                (mode === this.mirrorMode() && this.renderStatus.mirror_state !== 'failed')) {
            return;
        }
        this._askedMirror = mode;
        clearTimeout(this._askedMirrorTimer);
        this._askedMirrorTimer = setTimeout(() => {
            this._askedMirrorTimer = null;
            this._askedMirror = null;
            this.emit('change');
        }, MIRROR_ASKED_MS);
        this.render.send({ cmd: 'mirror', mode });
        this.emit('change');
    }

    _clearAskedMirror() {
        clearTimeout(this._askedMirrorTimer);
        this._askedMirrorTimer = null;
        this._askedMirror = null;
    }

    /* The crop, the frame rate and the test change while the render has the copy. */
    canSetMirror() {
        return !!this.mirrorSupported();
    }

    /* True while the copy is what the cluster's feed shows. */
    _mirrorOnCluster() {
        return !!this.mirrorSupported() && this.renderStatus.source === 'mirror' && this.clusterOn() !== false;
    }

    /* Why the copy is not on the cluster, in words; null for a code the app does not know. */
    _mirrorReason(why) {
        const reasons = {
            no_grabber: t('no screen grabber'),
            no_access: t('no access to the screen'),
            no_wayland: t('the screen is not ready yet'),
            exited: t('the screen grabber stopped'),
            no_frames: t('no frames from the screen grabber'),
            decoder: t('decoder error'),
            blank: t('the screen is black'),
            crash: t('map service restarted — choose the copy again'),
            too_many: t('too many failures'),
            resources: t('not enough resources')
        };
        return Object.prototype.hasOwnProperty.call(reasons, why) ? reasons[why] : null;
    }

    /* The main page's line while the copy is chosen (or tested) and the
     * phone's map shows instead: why, in a few words; '' when the copy is
     * off, or nothing about it is worth saying there. */
    _mirrorPhoneText() {
        if (!this.mirrorSupported()) {
            return '';
        }
        const rs = this.renderStatus;
        if ((rs.mirror !== 'carplay' && rs.mirror !== 'test') || rs.source === 'mirror') {
            return '';
        }
        switch (rs.mirror_state) {
        case 'waiting':
            return rs.mirror_why === 'other' ? t("Phone's map — CarPlay is not on the screen")
                : rs.mirror_why === 'unknown' ? t("Phone's map — can't tell what is on the screen")
                    : rs.mirror_why === 'not_hosted' ? t("Phone's map — the copy shows only in Cat Clusters")
                        : this._mirrorReason(rs.mirror_why) ? t("Phone's map — the copy is not working, see More") : '';
        case 'starting':
        case 'showing':
            return t("Phone's map — the copy is starting…");
        case 'retrying':
        case 'failed':
            return t("Phone's map — the copy is not working, see More");
        default:
            return '';
        }
    }

    /* The More page's line: what the copy is doing, and why not. */
    mirrorText() {
        return t('Screen copy: {0}', this._mirrorState());
    }

    _mirrorState() {
        if (!this.mirrorSupported()) {
            return '—';
        }
        const rs = this.renderStatus;
        const why = this._mirrorReason(rs.mirror_why) || rs.mirror_why || '—';
        const num = (v) => (typeof v === 'number' && isFinite(v) ? v : null);
        switch (rs.mirror_state) {
        case 'off':
            return t('Off');
        case 'waiting':
            return rs.mirror_why === 'unknown' ? t("Can't tell what is on the screen")
                : rs.mirror_why === 'not_hosted' ? t('Only in the Cat Clusters map window')
                    : rs.mirror_why === 'cluster_off' ? t('Cluster map turned off')
                        : this._mirrorReason(rs.mirror_why) ? t('Stopped: {0}', why) : t('Waiting for CarPlay on the screen');
        case 'starting':
            return t('Starting…');
        case 'showing': {
            const rate = num(rs.mirror_rate) !== null ? rs.mirror_rate : num(rs.mirror_fps);
            return t('Running, {0} fps', rate === null ? '—' : Math.round(rate));
        }
        case 'retrying': {
            const s = num(rs.mirror_retry_s);
            return s > 0 ? t('Stopped: {0} — retry in {1} s', why, Math.ceil(s)) : t('Stopped: {0}', why);
        }
        case 'failed':
            return t('Not working: {0}', why);
        default:
            return rs.mirror_state || '—';
        }
    }

    /* The crop. From a render with the fine-tune: the map alone (and what the render picks for it now: the
     * route's view while CarPlay guides, else the map around the car), the map with Google Maps' cards, the
     * whole screen, or another (a preset of the render's or one of its own). From one before it: CarPlay's dock
     * on the left or the right cut off, the whole screen, or one of the render's own. */
    mirrorCropText() {
        const c = this.mirrorSupported() ? this.renderStatus.mirror_crop : null;
        const has = (names) => Object.prototype.hasOwnProperty.call(names, c);
        if (this.mirrorTuneSupported()) {
            const names = { map: t('Map only (auto)'), map_cards: t("Map with Google's cards"), full: t('Whole screen') };
            const now = { route: t('with a route'), free: t('without a route') }[this.renderStatus.mirror_crop_now];
            const text = has(names) ? names[c] : typeof c === 'string' && c ? t('Custom') : '—';
            return t('Crop: {0}', c === 'map' && now ? t('{0}, {1}', text, now) : text);
        }
        const names = { dock_left: t('CarPlay, panel on the left'), dock_right: t('CarPlay, panel on the right'), full: t('Whole screen') };
        const text = has(names) ? names[c]
            : /^\d+,\d+,\d+,\d+$/.test(c || '') ? t('Custom') : '—';
        return t('Crop: {0}', text);
    }

    /* The next crop of the three the render takes; another goes to the first. */
    nextMirrorCrop() {
        if (this.canSetMirror()) {
            const crops = this.mirrorTuneSupported() ? MIRROR_CROPS : MIRROR_OLD_CROPS;
            const i = crops.indexOf(this.renderStatus.mirror_crop);
            this._send({ cmd: 'mirror', crop: crops[i < 0 ? 0 : (i + 1) % crops.length] });
        }
    }

    /* ---- the copy's fine-tune: larger or smaller, higher or lower ---- */
    /* Whether the render has it: true while its status has the copy and mirror_zoom, false for one with the copy
     * and without it (a render before it), null while the render has not said. */
    mirrorTuneSupported() {
        const has = this.mirrorSupported();
        return has ? Number.isInteger(this.renderStatus.mirror_zoom) : has;
    }

    /* Whether the More page offers it: a render that has it while the copy is chosen (or tested); null while the
     * render has not said. */
    mirrorTuneOffered() {
        const has = this.mirrorTuneSupported();
        return has ? this.mirrorMode() === 'carplay' || this.mirrorTesting() : has;
    }

    /* The scale (-5..5, larger above 0) and the shift ([dx, dy] in steps, up and left below 0) as the render says. */
    mirrorZoom() {
        const v = this.mirrorTuneSupported() ? this.renderStatus.mirror_zoom : 0;
        return Number.isInteger(v) ? v : 0;
    }

    mirrorShift() {
        const rs = this.mirrorTuneSupported() ? this.renderStatus : {};
        return [rs.mirror_dx, rs.mirror_dy].map((v) => (Number.isInteger(v) ? v : 0));
    }

    /* The line over the buttons: the scale and the shift; dashes while the render has not said them. */
    mirrorTuneText() {
        if (!this.mirrorTuneSupported()) {
            return t('Scale: {0}, shift: {1}', '—', '—');
        }
        const zoom = this.mirrorZoom(), [dx, dy] = this.mirrorShift();
        const parts = [dy < 0 ? t('up {0}', -dy) : dy > 0 ? t('down {0}', dy) : '', dx < 0 ? t('left {0}', -dx) : dx > 0 ? t('right {0}', dx) : '']
            .filter((p) => p);
        const shift = parts.length === 2 ? t('{0}, {1}', parts[0], parts[1]) : parts[0] || t('None');
        return t('Scale: {0}, shift: {1}', zoom > 0 ? `+${zoom}` : String(zoom), shift);
    }

    /* A step larger (+1) or smaller (-1), short of the render's end. */
    canZoomMirror(step) {
        const zoom = this.mirrorZoom() + step;
        return (step === 1 || step === -1) && this.canSetMirror() && this.mirrorTuneOffered() === true &&
            zoom >= -MIRROR_ZOOM_MAX && zoom <= MIRROR_ZOOM_MAX;
    }

    zoomMirror(step) {
        if (this.canZoomMirror(step)) {
            this._send({ cmd: 'mirror', zoom: step > 0 ? '+1' : '-1' });
        }
    }

    /* A step that way (up, down, left, right), short of the render's end. */
    canShiftMirror(dir) {
        const d = MOVES[dir];
        if (!d || !this.canSetMirror() || this.mirrorTuneOffered() !== true) {
            return false;
        }
        const at = this.mirrorShift();
        return [0, 1].every((i) => !d[i] || Math.abs(at[i] + d[i]) <= MIRROR_SHIFT_MAX);
    }

    shiftMirror(dir) {
        if (this.canShiftMirror(dir)) {
            this._send({ cmd: 'mirror', shift: dir });
        }
    }

    /* Reset: the scale back to 0 and the shift cleared, each sent only when it is not there yet. */
    canResetMirrorTune() {
        return this.canSetMirror() && this.mirrorTuneOffered() === true && (this.mirrorZoom() !== 0 || this.mirrorShift().some((v) => v !== 0));
    }

    resetMirrorTune() {
        if (this.canResetMirrorTune()) {
            if (this.mirrorZoom() !== 0) {
                this._send({ cmd: 'mirror', zoom: '0' });
            }
            if (this.mirrorShift().some((v) => v !== 0)) {
                this._send({ cmd: 'mirror', shift: 'reset' });
            }
        }
    }

    mirrorFpsText() {
        const v = this.mirrorSupported() ? this.renderStatus.mirror_fps : null;
        return t('Frame rate: {0}', typeof v === 'number' && isFinite(v) ? t('{0} fps', v) : '—');
    }

    /* The next frame rate up, from the highest back to the lowest. */
    nextMirrorFps() {
        if (this.canSetMirror()) {
            const v = this.renderStatus.mirror_fps;
            const next = MIRROR_FPS.find((f) => typeof v === 'number' && f > v) || MIRROR_FPS[0];
            this._send({ cmd: 'mirror', fps: String(next) });
        }
    }

    /* The test: the copy for MIRROR_TEST_MIN minutes whatever the centre screen shows; again, it stops. */
    testMirror() {
        if (this.canSetMirror()) {
            this._send({ cmd: 'mirror', test: this.mirrorTesting() ? '0' : String(MIRROR_TEST_MIN) });
        }
    }

    mirrorTestText() {
        return this.mirrorTesting() ? t('Stop the test ({0} min left)', this._mirrorTestMin()) : t('Test without CarPlay ({0} min)', MIRROR_TEST_MIN);
    }

    /* The For checks line: the render's own words about the copy (English, for a photo). */
    mirrorDetailText() {
        const d = this.mirrorSupported() ? this.renderStatus.mirror_detail : null;
        return t('Copy: {0}', typeof d === 'string' && d ? d : '—');
    }

    /* mirrorDetailText() in MIRROR_DETAIL_ROWS rows of at most MIRROR_DETAIL_CHARS characters (the last holds the
     * rest), '' for those not needed: the whole of it in a photo. */
    mirrorDetailRows() {
        return wrapRows(this.mirrorDetailText(), MIRROR_DETAIL_CHARS, MIRROR_DETAIL_ROWS);
    }

    /* ---- the snapshot of the centre screen (the render's snapshot) ---- */
    /* Whether the render takes it: true while its status has the snapshot
     * field, false for one without, null while it has not said. */
    snapshotSupported() {
        const rs = this.renderStatus;
        return this._renderLink() === 'up' && rs ? typeof rs.snapshot === 'string' : null;
    }

    /* Taken while the render has it and is not taking one (a press while it
     * waits for CarPlay starts the wait again). */
    canSnapshot() {
        return !!this.snapshotSupported() && this.renderStatus.snapshot !== 'taking';
    }

    takeSnapshot() {
        if (this.canSnapshot()) {
            this._send({ cmd: 'snapshot' });
        }
    }

    /* For checks' line: the snapshot's state in words, the render's own after them. */
    snapshotText() {
        return t('Snapshot: {0}', this._snapshotState());
    }

    _snapshotState() {
        if (!this.snapshotSupported()) {
            return '—';
        }
        const rs = this.renderStatus;
        const d = typeof rs.snapshot_detail === 'string' ? rs.snapshot_detail.replace(/\s+/g, ' ').trim() : '';
        switch (rs.snapshot) {
        case 'waiting':
            return t('Open CarPlay on the centre screen — snapshot in 2 s');
        case 'taking':
            return t('Taking…');
        case 'ok':
            return d ? t('Ready, goes into the logs — {0}', d) : t('Ready, goes into the logs');
        case 'failed':
            return t('Not taken: {0}', d || '—');
        case 'busy':
            /* another snapshot under way; during the copy the render pauses the copy for one, no longer busy for it */
            return d ? t('Busy, try again later — {0}', d) : t('Busy, try again later');
        case 'none':
            return '—';
        default:
            return rs.snapshot || '—';
        }
    }

    /* snapshotText() in SNAPSHOT_ROWS rows of at most MIRROR_DETAIL_CHARS characters (the last holds the rest), ''
     * for those not needed; a line wider than a row breaks first at its dash, the render's words after it. */
    snapshotRows() {
        const text = this.snapshotText();
        const dash = text.indexOf(' — ');
        if (rowWidth(text) > MIRROR_DETAIL_CHARS && dash > 0 && rowWidth(text.slice(0, dash)) <= MIRROR_DETAIL_CHARS) {
            return [text.slice(0, dash)].concat(wrapRows(text.slice(dash + 1), MIRROR_DETAIL_CHARS, SNAPSHOT_ROWS - 1));
        }
        return wrapRows(text, MIRROR_DETAIL_CHARS, SNAPSHOT_ROWS);
    }

    /* ---- BMW's turn box ---- */
    /* Whether BMW's turn box is hidden while the map shows, as the render
     * last said; null while it has not (not connected, or a tool without
     * the switch). */
    hideGuidance() {
        const rs = this.renderStatus;
        return rs && (rs.hide_bmw_guidance === 0 || rs.hide_bmw_guidance === 1) ? rs.hide_bmw_guidance === 1 : null;
    }

    /* True while the cluster renderer keeps BMW's turn box shown whatever
     * the switch says. */
    guidanceUnavailable() {
        const rs = this.renderStatus;
        return !!(rs && rs.guide_disabled === 1);
    }

    /* Flips the turn box's setting; the render's next status shows it.
     * Nothing while it is unavailable. */
    toggleGuidance() {
        const hide = this.hideGuidance();
        if (hide !== null && !this.guidanceUnavailable()) {
            this._send({ cmd: 'guide', hide: hide ? 0 : 1 });
        }
    }

    /* ---- Android Auto ---- */
    aa() {
        const ps = this.patchStatus;
        return this.connectedPatch() && ps && ps.aa ? ps.aa : null;
    }

    /* Nothing runs: a change may start, also while another one waits for
     * the next head-unit start (patchd then plans or turns off again, and
     * that start applies the last one). */
    _aaFree() {
        return !!this.aa() && !this.busy();
    }

    /* Android Auto's patch is planned for the next start: in effect with
     * nothing waiting, or a Patch, Zoom or card change waiting. */
    _aaArmed() {
        const aa = this.aa();
        return !!aa && (aa.pending ? aa.pending === 'apply' : aa.state === 'patched');
    }

    /* A density or card change is refused until aa.changeAt. */
    _aaSpaced() {
        const aa = this.aa();
        return !!aa && aa.changeAt > Date.now();
    }

    _aaBlocked() {
        const aa = this.aa();
        return !!aa && !!aa.conflict;
    }

    /* Patch: also over a Remove patch that waits for the next start. */
    canEnableAa() {
        const aa = this.aa();
        return this._aaFree() && (!this._aaBlocked() || retryable(aa.conflict)) && aa.pending !== 'apply' && ['original', 'unknown', 'error'].includes(aa.state);
    }

    /* A patch of ours on aapd that Remove patch would take off, while
     * nothing runs or not: patchd's removable, else (a patchd without it)
     * a patch state with nothing waiting. */
    _aaRemovable() {
        const aa = this.aa();
        if (!aa) {
            return false;
        }
        return aa.removable !== undefined ? aa.removable : !aa.pending && ['patched', 'unknown', 'error'].includes(aa.state);
    }

    canDisableAa() {
        return !this.busy() && this._aaRemovable();
    }

    /* Zoom out shows more map: a lower density, from the planned one. */
    canZoom(step) {
        const aa = this.aa();
        if (!this._aaFree() || this._aaSpaced() || this._aaBlocked() || !this._aaArmed() || !aa.densities || aa.dpi == null) {
            return false;
        }
        const next = aa.dpi + step;
        return next >= aa.densities[0] && next <= aa.densities[1];
    }

    canToggleCard() {
        const aa = this.aa();
        return this._aaFree() && !this._aaSpaced() && !this._aaBlocked() && this._aaArmed() && !!aa.diskCard;
    }

    /* The density on disk, marked when the one aapd runs until the next
     * head-unit start differs; none without Android Auto's patch. */
    zoomText() {
        const aa = this.aa();
        if (!aa || aa.dpi == null) {
            return t('Zoom: {0}', '—');
        }
        return t('Zoom: {0}', t('{0} dpi', aa.dpi)) + afterRestart(aa.pending === 'apply' && aa.runDpi !== aa.dpi);
    }

    cardText() {
        const aa = this.aa();
        return t("Hide phone's turn card") + afterRestart(aa && aa.diskCard && aa.pending === 'apply' && aa.runCard !== aa.diskCard);
    }

    /* The turn card checkbox's tick: the card a change asked for while it
     * runs (the HMI ticks the box itself on a press), else the one on disk. */
    cardHidden() {
        const aa = this.aa();
        return this._cardAsked ? this._cardAsked === 'hidden' : !!aa && aa.diskCard === 'hidden';
    }

    enableAa() {
        if (this.canEnableAa()) {
            this.patch.send({ cmd: 'aa-apply' });
        }
    }

    disableAa() {
        if (this.canDisableAa()) {
            this.patch.send({ cmd: 'aa-revert' });
        }
    }

    zoom(step) {
        if (this.canZoom(step)) {
            this.patch.send({ cmd: 'aa-density', value: this.aa().dpi + step });
        }
    }

    toggleCard() {
        if (this.canToggleCard()) {
            this._cardAsked = this.aa().diskCard === 'hidden' ? 'shown' : 'hidden';
            this.patch.send({ cmd: 'aa-card', value: this._cardAsked });
        }
    }

    aaStatusText() {
        return t('Status: {0}', this._aaState());
    }

    /* False where Android Auto's map cannot be (Not supported..., Built
     * in) and nothing of ours is left to remove: its section stays away;
     * true otherwise, also while unknown, and while a patch from before
     * (made while the coding could not be read, say) waits for Remove patch. */
    aaOffered() {
        const aa = this.aa();
        return !aa || this._aaRemovable() || !unsupported(aa.state === 'absent' ? aa.conflict || 'no Android Auto' : aa.conflict);
    }

    /* Android Auto's patch, in the words both sections use. */
    _aaState() {
        const aa = this.aa();
        if (!aa) {
            if (this.patch.link === 'down') {
                return t('Connecting…');
            }
            const marker = this.connectedPatch() ? null : this._marker(this._aaPendingPath);
            return marker === 'apply' ? t('Patched after restart') : marker === 'revert' ? t('Removed after restart') : t('Unavailable');
        }
        if (aa.state === 'busy') {
            return aa.reason === 'reverting' ? t('Removing patch…') : t('Patching…');
        }
        if (aa.state === 'error' || aa.error) {
            return unsupported(aa.conflict) ? conflictText(aa.conflict, 'Android Auto') : failedText(aa, 'Android Auto', this.canEnableAa());
        }
        if (aa.pending && !(aa.pending === 'apply' && unsupported(aa.conflict))) {
            return aa.pending === 'revert' ? t('Removed after restart') : t('Patched after restart');
        }
        if (aa.recovered && aa.state !== 'patched' && !unsupported(aa.conflict)) {
            return aa.recoveredWhy === 'crash' ? t('Removed — Android Auto crashed') : t('Removed — head unit kept restarting');
        }
        /* A conflict patchd refuses changes for is named also while patched,
         * since it greys Zoom and the turn card. */
        if (aa.state === 'absent' || (aa.conflict && (aa.state !== 'patched' || this._aaBlocked()))) {
            return conflictText(aa.conflict || 'no Android Auto', 'Android Auto');
        }
        return aa.state === 'patched' ? t('Patched') : aa.state === 'original' ? (aa.removed === 'user' ? t('Removed') : t('Not patched')) : t('Partly patched');
    }

    /* ---- CarPlay's Wi-Fi band ---- */
    /* '5' or '2.4' while CarPlay runs over Wi-Fi and patchd knows its band, else null. */
    wifiBand() {
        const w = this.connectedPatch() && this.patchStatus && this.patchStatus.wifi;
        return w && (w.band === '5' || w.band === '2.4') ? w.band : null;
    }

    /* The band's row; empty while it is not known. */
    wifiText() {
        const band = this.wifiBand();
        return band ? t('CarPlay Wi-Fi: {0}', band === '5' ? t('5 GHz') : t('2.4 GHz')) : '';
    }

    /* The line under it on 2.4 GHz; empty otherwise. */
    wifiHint() {
        return this.wifiBand() === '2.4' ? t('Audio may cut out. On your iPhone, turn Wi-Fi off and on.') : '';
    }

    /* ---- restart ---- */
    /* True while the daemon reports a written change, CarPlay's or Android
     * Auto's, that takes effect only at the next head-unit start. On a unit
     * where the service restarts at once this never holds. */
    restartNeeded() {
        const ps = this.patchStatus;
        return !!(ps && (ps.carplay === 'deferred' || (ps.aa && (ps.aa.aapd === 'deferred' || ps.aa.pending))));
    }

    restartRequested() {
        return this._restartRequested;
    }

    /* Minutes until the restart limit takes a request again, or 0. */
    _restartWaitMin() {
        const r = this.patchStatus && this.patchStatus.restart;
        const ms = r && r.possibleAt ? r.possibleAt - Date.now() : 0;
        return ms > 0 ? Math.ceil(ms / 60000) : 0;
    }

    /* Restart head unit is taken: a change waits, nothing runs, the limit allows it. */
    canRestart() {
        return this.connectedPatch() && this.restartNeeded() && !this.busy() && !this._restartWaitMin();
    }

    /* The restart's own row: under way, failed, or held by the limit; empty
     * when there is nothing to say. */
    restartText() {
        const r = (this.patchStatus && this.patchStatus.restart) || {};
        if (this._restartRequested || r.state === 'restarting') {
            return t('Restart: {0}', t('In progress'));
        }
        const wait = this._restartWaitMin();
        const held = wait && this.restartNeeded();
        if (r.state === 'failed') {
            const failed = t('Failed, {0}', t(RESTART_FAILED[r.code] || RESTART_FAILED.error));
            return t('Restart: {0}', held ? t('{0} — possible in {1} min', failed, wait) : failed);
        }
        return held ? t('Restart: {0}', t('Possible in {0} min', wait)) : '';
    }

    requestRestart() {
        if (this.canRestart()) {
            this._restartRequested = true;
            this.patch.send({ cmd: 'reboot' });
            this.emit('change');
        }
    }

    /* ---- capture ---- */
    canCapture() {
        return this.connectedPatch() && !this._restartRequested && this.captureState.state !== 'closing';
    }

    capture() {
        if (this.canCapture()) {
            const active = ['opening', 'open'].includes(this.captureState.state);
            this.patch.send({ cmd: active ? 'capture-stop' : 'capture-start' });
        }
    }

    captureButtonText() {
        return ['opening', 'open'].includes(this.captureState.state) ? t('Stop capture') : t('Start capture');
    }

    captureText() {
        const s = this.captureState;
        const value = s.state === 'unavailable' ? t('Unavailable') : s.state === 'open' ? t('On') : s.state === 'opening' ? t('Starting…')
            : s.state === 'closing' ? t('Stopping…') : s.error ? t('Failed') : t('Off');
        return t('Capture: {0}', value);
    }

    /* ---- internals ---- */
    /* A pending marker's action, or null; one with an earlier boot's id is
     * done. /dev/shm starts empty at every boot, so one without a boot id is
     * this boot's. */
    _marker(file) {
        let marker = null;
        try {
            marker = JSON.parse(fs.readFileSync(file, 'utf8'));
        } catch (e) {
            return null;
        }
        if (!marker || (marker.action !== 'apply' && marker.action !== 'revert')) {
            return null;
        }
        const boot = this._readText(this._bootIdPath).trim();
        return marker.boot && boot && marker.boot !== boot ? null : marker.action;
    }

    _readText(file) {
        try {
            return fs.readFileSync(file, 'utf8');
        } catch (e) {
            return '';
        }
    }

    /* A change once a time a status named has passed: the zoom spacing's
     * end, or the next minute of the restart limit. */
    _wake() {
        clearTimeout(this._wakeTimer);
        const ps = this.patchStatus;
        const now = Date.now();
        const at = [ps && ps.aa && ps.aa.changeAt, ps && ps.restart && ps.restart.possibleAt]
            .filter((t) => t > now)
            .map((t) => (t - now > 60000 ? now + ((t - now) % 60000 || 60000) : t));
        if (at.length) {
            this._wakeTimer = setTimeout(() => {
                this.emit('change');
                this._wake();
            }, Math.min.apply(null, at) - now + 50);
        }
    }

    /* patchd 0.8.0, which has no busy, restart or refused: its bare busy
     * status while a restart runs or a command is turned away, and its error
     * status for a failed restart, are the restart's state, not CarPlay's;
     * an Android Auto command it turns away (as busy or error) leaves
     * Android Auto's state as it was. */
    _fromOlder(msg, prev) {
        if (msg.restart || !prev) {
            return msg;
        }
        if (prev.aa && olderAaRefusal(msg)) {
            return Object.assign({}, msg, { aa: prev.aa });
        }
        if (msg.state === 'busy' && !msg.aa && /restart|another operation|stopping/.test(msg.reason || '')) {
            return /restarting the head unit/.test(msg.reason) ? Object.assign({}, prev, { restart: { state: 'restarting' } }) : prev;
        }
        if (msg.state === 'error' && /^reboot failed/.test(msg.reason || '')) {
            return Object.assign({}, msg, { state: prev.state, reason: prev.reason, restart: { state: 'failed', code: 'error' } });
        }
        return msg;
    }

    /* patchd's own_settings: whether any driver has own map settings. */
    noteOwnSettings(msg) {
        if (msg.own_settings === true || msg.own_settings === false) {
            this.ownSettings = msg.own_settings;
        }
    }

    /* No status from patchd: no patch known in effect, no turn card asked for. */
    _forget() {
        this.ownSettings = null;    /* unknown */
        this._inFlight = 0;         /* map settings sent and not yet answered */
        this.patchStatus = null;     /* the patch daemon's last status while connected */
        this._inEffect = { carplay: false, androidAuto: false };
        this._cardAsked = null;      /* the turn card an aa-card change asked for, while it runs */
    }

    /* From a status outside a change (neither busy nor an error): which
     * patch is in effect. While an Android Auto change waits for the next
     * head-unit start, what the running aapd runs (runDpi: null for none);
     * a patchd that does not say leaves it as it was. */
    _noteInEffect() {
        const ps = this.patchStatus;
        if (ps.state !== 'busy' && ps.state !== 'error' && ps.busy !== 'carplay') {
            this._inEffect.carplay = ps.state === 'patched' && !this.pending();
        }
        const aa = ps.aa;
        if (aa && aa.state !== 'busy' && aa.state !== 'error') {
            this._inEffect.androidAuto = !aa.pending ? aa.state === 'patched'
                : aa.runDpi !== undefined ? aa.runDpi !== null : this._inEffect.androidAuto;
        }
    }

    /* The asked turn card goes when its change ends: a status of Android
     * Auto that is not busy (the card on disk then shows, after a failure
     * too), or patchd 0.8.0's turn-away. */
    _noteCardAsked(msg) {
        if (msg.aa && (msg.aa.state !== 'busy' || olderAaRefusal(msg))) {
            this._cardAsked = null;
        }
    }

    _onRender(msg) {
        if (msg.ev === 'status') {
            this.renderStatus = msg;
            if (this._askedShownOn && this._askedShownOn === shownOnOf(msg)) {
                this._askedShownOn = null;
            }
            if (this._askedHud != null && (msg.hud_width_pct === this._askedHud || msg.hud_width_asked === this._askedHud)) {
                this._clearAskedHud();
            }
            /* the copy's choice: shown as asked until the render has it, or says it has no copy */
            if (this._askedMirror && (msg.mirror === this._askedMirror || typeof msg.mirror !== 'string')) {
                this._clearAskedMirror();
            }
            /* placed there, or taken as asked by a HUD that holds it nearer the centre */
            const a = this._askedPos;
            if (a && ((msg.hud_x === a[0] && msg.hud_y === a[1]) || (msg.hud_x_asked === a[0] && msg.hud_y_asked === a[1]))) {
                this._askedPos = null;
            }
            this._applyStored();
            this._storedShown();
            this.emit('change');
        }
    }

    _onPatch(msg) {
        if (msg.ev === 'capture') {
            this.captureState = msg.capture;
            this.emit('change');
        } else if (msg.ev === 'status') {
            this.noteOwnSettings(msg);
            /* A map-only event (no aa) keeps the last Android Auto status. */
            const prev = this.patchStatus;
            const status = this._fromOlder(msg, prev);
            this.patchStatus = !status.aa && prev && prev.aa ? Object.assign({}, status, { aa: prev.aa }) : status;
            this._noteInEffect();
            this._noteCardAsked(msg);
            this._wake();
            this.emit('change');
        } else if (/^(cluster|hud|hud-size|hud-pos|hud-keep-shown)-reply$/.test(msg.ev)) {
            if (!msg.ok) {
                this._log.info(`patchd did not save the setting: ${msg.reason || 'refused'}`);
            }
            this.noteOwnSettings(msg);
            this._inFlight = Math.max(0, this._inFlight - 1);
            /* the render ends on the settings patchd has stored: after the
             * last write, or at once for one not saved */
            const refused = !msg.ok && msg.refused === 'profile';
            if (msg.settings && (refused || this._inFlight === 0)) {
                this.showStored(msg.settings, !msg.ok);
            }
            if (refused) {
                this.emit('refused');
            }
            this.emit('change');
        } else if (msg.ev === 'reboot-reply') {
            /* A refused or failed request clears the asked flag; the status
             * that follows says why. A taken one leaves it set until the unit
             * restarts. */
            if (!msg.ok) {
                this._restartRequested = false;
            }
            this.emit('change');
        } else if (msg.ev === 'refused') {
            this._log.info(`patchd refused ${msg.cmd}: ${msg.reason}`);
            if (msg.cmd === 'aa-card') {
                this._cardAsked = null;
                this.emit('change');
            }
        }
    }
}

module.exports = {
    WazeClusterControl, LineSocket,
    RENDER_PATH, PATCH_PATH, STATUS_PATH, STATUS_STALE_MS, PENDING_PATH, AA_PENDING_PATH, BOOT_ID_PATH,
    SIZE, ZOOM_STEP, RESTART_FAILED, SHOWN_ON, HUD_SIZE_STEPS, BOOT_WAIT_S, renderCommands,
    MIRROR_MODES, MIRROR_CROPS, MIRROR_FPS, MIRROR_TEST_MIN, MIRROR_DETAIL_ROWS, MIRROR_DETAIL_CHARS,
    MIRROR_OLD_CROPS, MIRROR_ZOOM_MAX, MIRROR_SHIFT_MAX, APPLY, TEST_VIEWS, SNAPSHOT_ROWS
};
