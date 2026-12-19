// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the render's hud_max_pct, the size
// held to it; the size and place as asked (hud_*_asked). 2026-12-14, DrStranger: the copy of the
// centre screen (mirror): its status fields and the mirror command, as the render takes it.
// 2026-12-15, DrStranger: patchd's CarPlay views (view, view_applied, an apply's view refused or
// spaced) and the render's snapshot of the centre screen as a state machine.
// 2026-12-15, DrStranger: the render's copy with its fine-tune (the crops map, map_route, map_free,
// map_cards; zoom and shift; the auto crop following CarPlay's guidance), a snapshot during the copy
// taken with the copy paused, the HUD's turn arrow (turn_card hud, hud_turn_card, hud_card) and the
// status's turn fields.
// 2026-12-16, DrStranger: the copy's map_free 396,176,1280,544 (Google's 3D view), its fine-tune's scale around the
// car there (1034,590); why the HUD map is not shown (hud_why, hud_reason, hud_others).
// 2026-12-19, DrStranger: the render's status file (useStatusFile: each status written to it, as the render writes its
// status.json) and each server's count of connections.
'use strict';
/**
 * Stand-ins for the two native waze-on-cluster sockets, for tests and desk
 * runs of the app's client (src/waze_cluster_control.js). Both speak
 * newline-delimited JSON on a Unix stream socket.
 *
 *   node tools/fakes.js [render-socket] [patch-socket]
 *
 * FakeRender speaks the render control protocol: on connect a status and the
 * log backlog. useStatusFile(file) also writes each status to that file (at
 * once, then with each change), whole, as the render writes its status.json.
 * Each server counts the connections it took (`connections`). Like the render, it maps on its own: stream(true) -> starting,
 * then showing the "map" page at 30 updates/s; stream(false) -> idle. The map
 * stays when the connection closes. With `statusDelayMs` set, its status
 * after a cluster or hud command comes that much later. guide -> the status with the new
 * hide_bmw_guidance (none with `hide` null, as a tool before the switch).
 * `mirror` null is a render without the copy of the centre screen (no mirror
 * field); { mode, crop, fps, state, why, screen, source, rate, test_min,
 * retry_s, detail } one with it, said as the status's source and mirror_*
 * fields (screen: 'carplay', 'other', the default, or 'unknown'); mirror
 * takes mode, test, crop and fps as the render does (src/mirror.cpp,
 * src/mirror_setting.cpp): a mode ends a test; test "15" starts one of 15
 * minutes, again from 15 while one runs; "0" ends it, back to the mode
 * chosen; a mode or a test takes the copy out of failed, a crop or a frame
 * rate only out of the grabber's own failures (not crash or resources);
 * after a mode or a test the copy is off with the mode off, starting in a
 * test or with CarPlay on the screen (still on the cluster if it was), else
 * waiting for CarPlay with the phone's map on the cluster. Its status comes
 * `statusDelayMs` late when set, and none of them with `mirrorMute` set (a
 * command it turns down).
 * With `mirror.tune` set the render has the copy's fine-tune (the render's
 * mirror_setting.cpp and mirror.cpp of this release): its crops are also map
 * (the default: map_route while CarPlay guides, else map_free), map_route,
 * map_free and map_cards; zoom "+1", "-1", "0" (-5..5) and shift "up",
 * "down", "left", "right" (-10..10 steps each way, up and left below 0) or
 * "reset" (the shift alone), a crop's failures let go as a crop's; its status
 * says mirror_zoom, mirror_dx, mirror_dy, mirror_rect (the crop's rect with
 * the fine-tune: each +1 is 0.9 of the rect around the car, (1348,582) for
 * map_route and (1034,590) for map_free, its centre otherwise; 32 and 24 px a
 * step; held inside the screen, even) and mirror_crop_now (route or free for
 * map, else ''). guide(on)
 * is CarPlay guiding or not: map's route at once, free `mirrorMs.free` after
 * the guidance stops, at least `mirrorMs.remake` between two changes.
 * `snapshot` null is a render without the snapshot of the centre screen (no
 * snapshot fields); { state, detail } one with it, said as snapshot and
 * snapshot_detail. A snapshot command, as the render takes it: refused
 * while one is taken (still taking); otherwise waiting, again from
 * the start while it waits, until CarPlay has been on the centre screen
 * (`centre`; centreScreen(on) changes it) for `snapshotMs.settle`,
 * `snapshotMs.blind` with no reading of the centre screen (`centre` null),
 * failed after `snapshotMs.max` without CarPlay there; then taking for
 * `snapshotMs.take`, and ok, or failed with `snapshotFails` as its words.
 * While the copy's grabber runs (mirror starting, showing or retrying) the
 * snapshot is taken all the same: the copy is paused for it (`copyHeld`
 * meanwhile; `copyHolds` counts them), and its words end with the crop
 * (route or free for map).
 * `hudTurn` null is a render without the HUD's turn arrow; 0 or 1 its
 * setting, said as hud_turn_card with hud_card (off; no_map while the HUD
 * map is not shown live; no_route without a manoeuvre; else on), and the
 * status's turn fields (turn, turn_exit_deg, turn_dist, turn_src,
 * turn_age_ms) from the last maneuver command; turn_card's hud "0" or "1"
 * sets it.
 * `hudWhy` null is a render that does not say why the HUD map is not shown;
 * a code one that does, said as hud_why while the HUD is on ('off' while it
 * is not), with `hudReason` as hud_reason ('' while off) and `hudOthers` as
 * hud_others while the HUD is on and it lists any.
 *
 * FakePatch speaks the patch daemon protocol: on connect the log backlog and
 * the current state; apply -> busy, then patched with the asked panel;
 * revert -> busy, then original; an Android Auto change -> busy, then,
 * after STEP_MS (or with `holdAa` set when the test calls
 * releaseAa(failure)), as patchd answers it: what the running aapd runs
 * stays, and the change waits for the next head-unit start (pending,
 * runDpi, runCard), or nothing waits when aapd runs it already; a Zoom or
 * card change while Android Auto's patch is not planned is only saved;
 * aaStart() is that head-unit start; status -> the current state; a command
 * while one runs -> refused, to its asker; reboot -> restarting, or with
 * `rebootFails` set, failed with that code. The map settings per driver
 * profile as patchd keeps them: `map` the settings in effect, `shared` and
 * `own` (by id) the rest, `current` the profile last told; profile and
 * profile-own answer as patchd does (profile-own refused for another id),
 * `profileDelayMs` late, refused with `profileRefuse` set, by closing the
 * connection with `profileDrop` set
 * (a patchd restarting), or not at all with `profileMute` set (a patchd
 * before profiles); its status says whether any profile has own settings,
 * sent again `statusDelayMs` after a tick changes that;
 * cluster,
 * hud, hud-size, hud-pos and hud-keep-shown change `map`, and one that names
 * a profile and set ("profile", "own") other than the ones in effect is
 * refused as patchd refuses it (one naming none while a profile has own
 * settings too), with the settings in effect; one saved is answered
 * `saveMs` later with the settings in effect.
 * CarPlay's views: `view` null is a patchd before them (no view fields);
 * 'map', 'wide' or 'classic' the view saved, said as view, with
 * view_applied (`viewApplied` while patched, else null). An apply's view
 * not one of the three is refused, a change of it within `viewSpacingMs`
 * of the last too; one taken is saved, and the plan written with it (safe
 * null, the default of its plan; mapurl 'off' for classic, else 'map').
 * An apply without a view plans the saved one. With `applyFails` set an
 * apply ends in error with that reason, the view saved all the same. As
 * patchd, it saves the view after the busy status that starts the apply,
 * which takes `applyMs` (STEP_MS when 0).
 *
 * FakeLogs speaks the logs socket: on connect its state; save -> saving,
 * then the new archive first in the list (or `failWith` as the error).
 *
 * Every command received is kept in `received`.
 */
const EventEmitter = require('events');
const fs = require('fs');
const net = require('net');

const STEP_MS = 40;
const BACKLOG = 60;
const RENDER_PAGE = 'map';
const RENDER_FPS = '30 updates/s';

/* The copy's crops of the 1920x720 centre screen as the render of this release has them (mirror_setting.cpp), and
 * where the car is in the route's view and, without a route, in Google's 3D view. */
const CROPS = { map_route: [822, 284, 968, 412], map_free: [396, 176, 1280, 544], map_cards: [158, 12, 1638, 696],
    full: [0, 0, 1920, 720], dock_left: [128, 0, 1632, 720], dock_right: [160, 0, 1632, 720] };
const CAR = [1348, 582];
const FREE_CAR = [1034, 590];

/* The copy's rect with its fine-tune, as the render resolves it: map to the route's view or the map around the car,
 * 0.9 of the rect a scale step around the car (the route's view, the map around it) or its centre, 32 and 24 px a
 * shift step, held inside the screen at the same aspect, even. */
function mirrorRect(m) {
    const name = m.crop === 'map' ? (m.now === 'route' ? 'map_route' : 'map_free') : m.crop;
    const base = CROPS[name] || String(name).split(',').map(Number);
    const anchor = name === 'map_route' ? CAR : name === 'map_free' ? FREE_CAR : [base[0] + base[2] / 2, base[1] + base[3] / 2];
    const k = Math.min(Math.pow(0.9, m.zoom || 0), 1920 / base[2], 720 / base[3]);
    const even = (v) => 2 * Math.round(v / 2);
    const w = even(base[2] * k), h = even(base[3] * k);
    const x = anchor[0] - (anchor[0] - base[0]) * k + (m.dx || 0) * 32, y = anchor[1] - (anchor[1] - base[1]) * k + (m.dy || 0) * 24;
    return [even(Math.max(0, Math.min(1920 - w, x))), even(Math.max(0, Math.min(720 - h, y))), w, h];
}

class LineServer extends EventEmitter {
    constructor(path) {
        super();
        this.path = path;
        this.received = [];
        this.backlog = [];
        this.connections = 0;
        this._clients = new Set();
        this._server = net.createServer((socket) => this._onClient(socket));
    }

    listen() {
        try {
            fs.unlinkSync(this.path);
        } catch (e) {
            /* no stale socket */
        }
        return new Promise((resolve) => this._server.listen(this.path, resolve));
    }

    close() {
        this.dropClients();
        return new Promise((resolve) => this._server.close(() => resolve()));
    }

    /* Drop every connection, as a service restart would. */
    dropClients() {
        this._clients.forEach((s) => s.destroy());
    }

    count(cmd) {
        return this.received.filter((m) => m.cmd === cmd).length;
    }

    log(line) {
        this.backlog.push(line);
        this.backlog = this.backlog.slice(-BACKLOG);
        this._broadcast({ ev: 'log', line });
    }

    _broadcast(obj) {
        this._clients.forEach((s) => this._send(s, obj));
    }

    _send(socket, obj) {
        if (!socket.destroyed) {
            socket.write(JSON.stringify(obj) + '\n');
        }
    }

    _onClient(socket) {
        this.connections += 1;
        this._clients.add(socket);
        let buf = '';
        socket.setEncoding('utf8');
        socket.on('data', (chunk) => {
            buf += chunk;
            let nl;
            while ((nl = buf.indexOf('\n')) >= 0) {
                const line = buf.slice(0, nl);
                buf = buf.slice(nl + 1);
                if (line.trim()) {
                    this._onCommand(JSON.parse(line), socket);
                }
            }
        });
        socket.on('error', () => {});
        socket.on('close', () => this._onClose(socket));
        this._onConnect(socket);
    }

    /* subclasses override */
    _onConnect() {}
    _onClose() {}
    _onCommand() {}
}

class FakeRender extends LineServer {
    constructor(path) {
        super(path);
        this.state = 'idle';
        this.target = null;
        this.page = null;
        this.reason = null;
        this.hide = 1;
        this.guideDisabled = 0;
        /* the HUD: off by default; its state while on (hudState null: as the map) */
        this.hud = 0;
        this.cluster = 1;
        this.hudState = null;
        /* the HUD map kept shown over BMW's pop-ups (null: a tool without the field) */
        this.hudKeep = 0;
        /* asked: {w, x, y}, the HUD map's size and place as asked, said as hud_width_asked,
         * hud_x_asked, hud_y_asked (and taken from each command); null: a render before them */
        this.asked = null;
        this.turnCard = 'top';   /* as shipped; null: a tool without the turn card */
        this.turnCardBlocked = null;   /* the cluster setting that keeps the card empty: 'off' or 'assisted_driving_view' */
        this.mirror = null;        /* the copy of the centre screen; null: a render without it */
        this.mirrorMute = false;
        this.snapshot = null;      /* the snapshot of the centre screen: { state, detail }; null: a render without it */
        this.centre = false;       /* CarPlay on the centre screen; null: no reading of it */
        this.snapshotMs = { settle: 2000, blind: 10000, max: 120000, take: 600 };
        this.snapshotFails = null; /* the next snapshot fails with these words */
        this.copyHeld = false;     /* the copy's grabber paused for a snapshot */
        this.copyHolds = 0;
        this.hudTurn = null;       /* the HUD's turn arrow: 0 | 1; null: a render without it */
        this.hudWhy = null;        /* why the HUD map is not shown, while the HUD is on ('' shown); null: a render that does not say */
        this.hudReason = '';       /* the render's words about it */
        this.hudOthers = null;     /* the other apps with layers shown on the HUD */
        this.maneuver = null;      /* the last maneuver command with a kind other than none, and when */
        this.guiding = false;      /* CarPlay guides (the copy's auto crop) */
        this.mirrorMs = { free: 5000, remake: 10000 };
        this._guideTimer = null;
        this._snapTimer = null;
        this._showTimer = null;
        this.statusFile = null;    /* useStatusFile's file */
        this._fileText = null;     /* the status last given to it */
        this._fileWriting = false;
    }

    announce(state, reason) {
        this._set(state, this.target, null, reason);
    }

    /* Its status also in file, whole (written beside it, then renamed), now and with each change after; written
     * in the background, one write at a time, the newest status last, so the socket's status goes first as before. */
    useStatusFile(file) {
        this.statusFile = file;
        this._writeStatus(this._status());
    }

    _writeStatus(s) {
        const text = JSON.stringify(s);
        if (!this.statusFile || text === this._fileText) {
            return;
        }
        this._fileText = text;
        if (this._fileWriting) {
            return;
        }
        this._fileWriting = true;
        const file = this.statusFile, wrote = this._fileText;
        fs.writeFile(`${file}.tmp`, wrote, () => fs.rename(`${file}.tmp`, file, () => {
            this._fileWriting = false;
            if (this._fileText !== wrote) {
                const latest = this._fileText;
                this._fileText = null;
                this._writeStatus(JSON.parse(latest));
            }
        }));
    }

    _broadcast(obj) {
        super._broadcast(obj);
        if (obj && obj.ev === 'status') {
            this._writeStatus(obj);
        }
    }

    /* The CarPlay stream starts (its first decoded frame) or stops. */
    stream(flowing) {
        clearTimeout(this._showTimer);
        if (flowing) {
            this._set('starting', 'sail', null, null);
            this._showTimer = setTimeout(() => this._set('showing', 'sail', RENDER_PAGE, RENDER_FPS), STEP_MS);
        } else {
            this._set('idle', 'sail', null, '');
        }
    }

    _status() {
        const s = { ev: 'status', state: this.state, target: this.target, page: this.page, reason: this.reason };
        /* hud null: a tool without the HUD's fields (one refused by its head unit) */
        if (this.hud !== null) {
            Object.assign(s, { cluster: this.cluster, hud: this.hud, hud_state: this.hud ? this.hudState || this.state : 'off',
                hud_width_pct: this.hudWidth || 0, hud_x: this.hudX || 0, hud_y: this.hudY || 0 });
            /* hudMax: the widest its HUD shows, said as hud_max_pct; 0: a render that says it once it
             * knows its HUD's size, not yet; null: a render before hud_max_pct */
            if (this.hudMax) s.hud_max_pct = this.hudMax;
            if (this.asked) Object.assign(s, { hud_width_asked: this.asked.w, hud_x_asked: this.asked.x, hud_y_asked: this.asked.y });
            if (this.hudKeep !== null) s.hud_keep_shown = this.hudKeep;
            if (this.hudWhy !== null) {
                Object.assign(s, { hud_why: this.hud ? this.hudWhy : 'off', hud_reason: this.hud ? this.hudReason || '' : '' });
                if (this.hud && Array.isArray(this.hudOthers) && this.hudOthers.length) s.hud_others = this.hudOthers.slice();
            }
        }
        /* turnCard null: a tool without the turn card */
        if (this.turnCard !== null && this.turnCard !== undefined) s.turn_card = this.turnCard;
        if (this.turnCardBlocked) s.turn_card_blocked = this.turnCardBlocked;
        if (this.mirror) {
            const m = this.mirror;
            Object.assign(s, { source: m.source || 'phone', mirror: m.mode, mirror_state: m.state || 'off', mirror_why: m.why || '',
                mirror_screen: m.screen || 'other', mirror_crop: m.crop, mirror_fps: m.fps, mirror_rate: m.rate || 0,
                mirror_test_min: m.test_min || 0, mirror_retry_s: m.retry_s || 0, mirror_detail: m.detail || '' });
            if (m.tune) {
                Object.assign(s, { mirror_crop_now: m.crop === 'map' ? m.now || 'free' : '', mirror_rect: mirrorRect(m).join(','),
                    mirror_zoom: m.zoom || 0, mirror_dx: m.dx || 0, mirror_dy: m.dy || 0 });
            }
        }
        if (this.hudTurn !== null) {
            const v = this.maneuver;
            Object.assign(s, { hud_turn_card: this.hudTurn, hud_card: this._hudCard(), turn: v ? v.kind : 'none',
                turn_exit_deg: v && v.exit_deg ? Number(v.exit_deg) : 0, turn_dist: v ? v.distance || '' : '', turn_src: v ? 'carplay' : '',
                turn_age_ms: v ? Date.now() - v.at : -1 });
        }
        if (this.snapshot) {
            Object.assign(s, { snapshot: this.snapshot.state || 'none', snapshot_detail: this.snapshot.detail || '' });
        }
        if (this.hide !== null) {
            s.hide_bmw_guidance = this.hide;
            s.guide_disabled = this.guideDisabled;
        }
        return s;
    }

    /* CarPlay comes on the centre screen or leaves it (null: no reading of it); a snapshot waiting goes on from there. */
    centreScreen(on) {
        this.centre = on;
        if (this.snapshot && this.snapshot.state === 'waiting') {
            this._snapWait();
        }
    }

    /* The HUD's turn arrow as the render says it: off, no live map on the HUD, no manoeuvre, or shown. */
    _hudCard() {
        if (!this.hudTurn) return 'off';
        if (this.hud !== 1 || (this.hudState || this.state) !== 'showing') return 'no_map';
        return this.maneuver ? 'on' : 'no_route';
    }

    /* CarPlay guides or not: the copy's crop map follows it (route at once, free a while after; a pause between changes). */
    guide(on) {
        if (!on && this.guiding) this._guideOffAt = Date.now();
        this.guiding = on;
        this._guideTick();
    }

    _guideTick() {
        clearTimeout(this._guideTimer);
        const m = this.mirror;
        if (!m || !m.tune) return;
        const want = this.guiding ? 'route' : 'free', now = Date.now();
        if (want === (m.now || 'free')) return;
        const at = Math.max(want === 'route' ? now : (this._guideOffAt || now) + this.mirrorMs.free,
            (this._remadeAt === undefined ? -Infinity : this._remadeAt) + this.mirrorMs.remake);
        if (at <= now) {
            m.now = want;
            this._remadeAt = now;
            this.log(`mirror: the crop map shows ${want}`);
            this._broadcast(this._status());
        } else {
            this._guideTimer = setTimeout(() => this._guideTick(), at - now);
        }
    }

    /* The render's snapshot command: refused while one is taken (it stays taking); during the copy taken all the same. */
    _snapshot() {
        const s = this.snapshot;
        if (s.state === 'taking') {
            this.log('snapshot: refused, one is being taken');
            this._broadcast(this._status());
            return;
        }
        this._waitStart = Date.now();
        this._snapWait();
    }

    /* The copy's grabber runs: a snapshot pauses it while it is taken. */
    _copyRuns() {
        return !!this.mirror && ['starting', 'showing', 'retrying'].indexOf(this.mirror.state) >= 0;
    }

    _snapWait() {
        const s = this.snapshot, ms = this.snapshotMs;
        clearTimeout(this._snapTimer);
        const left = Math.max(0, Math.ceil((ms.max - (Date.now() - this._waitStart)) / 1000));
        Object.assign(s, { state: 'waiting', detail: this.centre === null ? 'no reading of the centre screen; snapshot in 10 s'
            : `waiting for CarPlay on the centre screen (${left} s left)` });
        this._broadcast(this._status());
        if (this.centre === true || this.centre === null) {
            this._snapTimer = setTimeout(() => this._snapTake(), this.centre === null ? ms.blind : ms.settle);
        } else {
            this._snapTimer = setTimeout(() => {
                Object.assign(s, { state: 'failed', detail: 'no CarPlay on the centre screen in 120 s' });
                this._broadcast(this._status());
            }, Math.max(0, ms.max - (Date.now() - this._waitStart)));
        }
    }

    _snapTake() {
        const s = this.snapshot, m = this.mirror;
        const crop = this._copyRuns() ? `, ${m.crop === 'map' ? m.now || 'free' : m.crop}` : '';
        if (crop) {
            this.copyHeld = true;
            this.copyHolds++;
        }
        Object.assign(s, { state: 'taking', detail: crop ? 'the copy paused; winston-grabber running' : 'winston-grabber running' });
        this._broadcast(this._status());
        this._snapTimer = setTimeout(() => {
            const fails = this.snapshotFails;
            this.copyHeld = false;
            Object.assign(s, fails ? { state: 'failed', detail: fails } : { state: 'ok', detail: `1920x720 JPEG, 183 KB, 0.6 s, 18:42:05${crop}` });
            this._broadcast(this._status());
        }, this.snapshotMs.take);
    }

    close() {
        clearTimeout(this._snapTimer);
        clearTimeout(this._guideTimer);
        return super.close();
    }

    _set(state, target, page, reason) {
        this.state = state;
        this.target = target;
        this.page = page;
        this.reason = reason;
        this._broadcast(this._status());
    }

    _onConnect(socket) {
        this._send(socket, this._status());
        this.backlog.forEach((line) => this._send(socket, { ev: 'log', line }));
    }

    _onClose(socket) {
        this._clients.delete(socket);
    }

    _onCommand(msg) {
        this.received.push(msg);
        this.emit('command', msg);
        this.log(`control: ${JSON.stringify(msg)}`);
        if (msg.cmd === 'guide' && this.hide !== null && (msg.hide === 0 || msg.hide === 1)) {
            this.hide = msg.hide;
            this._broadcast(this._status());
        }
        if (msg.cmd === 'cluster' && msg.on !== undefined) {
            this.cluster = Number(msg.on);
            if (!this.statusDelayMs) this._broadcast(this._status());
        }
        if (msg.cmd === 'hud' || msg.cmd === 'cluster') {
            if (this.statusDelayMs) {
                clearTimeout(this._statusTimer);
                this._statusTimer = setTimeout(() => this._broadcast(this._status()), this.statusDelayMs);
            }
        }
        if (msg.cmd === 'turn_card' && ['off', 'bottom', 'top'].indexOf(msg.mode) >= 0 && this.turnCard) {
            this.turnCard = msg.mode;
            this._broadcast(this._status());
        }
        if (msg.cmd === 'turn_card' && (msg.hud === '0' || msg.hud === '1') && this.hudTurn !== null) {
            this.hudTurn = Number(msg.hud);
            this._broadcast(this._status());
        }
        if (msg.cmd === 'maneuver') {
            this.maneuvers = (this.maneuvers || []).concat([msg]);
            this.maneuver = msg.kind && msg.kind !== 'none' ? Object.assign({ at: Date.now() }, msg) : null;
            if (this.hudTurn !== null) this._broadcast(this._status());
        }
        if (msg.cmd === 'mirror' && this.mirror && !this.mirrorMute) {
            this._mirror(msg);
        }
        if (msg.cmd === 'snapshot' && this.snapshot) {
            this._snapshot();
        }
        if (msg.cmd === 'hud') {
            if (msg.on !== undefined) this.hud = Number(msg.on);
            /* held to the widest, as the render does: its HUD's; 100 while it does not know its HUD's
             * size; 85, every HUD's, before hud_max_pct */
            const widest = this.hudMax || (this.hudMax === 0 ? 100 : 85);
            if (msg.hud_width_pct !== undefined) this.hudWidth = Math.min(Number(msg.hud_width_pct), widest);
            if (this.asked) {
                if (msg.hud_width_pct !== undefined) this.asked.w = Number(msg.hud_width_pct);
                if (msg.hud_x !== undefined) this.asked.x = Number(msg.hud_x);
                if (msg.hud_y !== undefined) this.asked.y = Number(msg.hud_y);
            }
            /* held inside the HUD, as the render does, when hudMaxX is set */
            const lim = (v) => (typeof this.hudMaxX === 'number' ? Math.max(-this.hudMaxX, Math.min(this.hudMaxX, v)) : v);
            if (msg.hud_x !== undefined) this.hudX = lim(Number(msg.hud_x));
            if (msg.hud_y !== undefined) this.hudY = Number(msg.hud_y);
            if (msg.hud_keep_shown !== undefined && this.hudKeep !== null) this.hudKeep = Number(msg.hud_keep_shown);
            if (!this.statusDelayMs) this._broadcast(this._status());
        }
    }

    /* The render's mirror command, as Mirror::on_command and MirrorSetting take it. */
    _mirror(msg) {
        const m = this.mirror;
        let any = false, chosen = false, unheld = false;
        if (msg.mode === 'off' || msg.mode === 'carplay') {
            /* the choice, saved; it ends a test and lets go of a crash or a lack of resources */
            m.mode = msg.mode;
            m.saved = undefined;
            m.test_min = 0;
            any = chosen = unheld = true;
        }
        if (msg.test === '15') {
            /* a test of 15 minutes, again from 15 while one runs; it too lets go */
            if (m.mode !== 'test') m.saved = m.mode;
            m.mode = 'test';
            m.test_min = 15;
            any = chosen = unheld = true;
        } else if (msg.test === '0') {
            /* the test ends, back to the mode chosen */
            if (m.mode === 'test') {
                m.mode = m.saved || 'off';
                chosen = true;
            }
            m.saved = undefined;
            m.test_min = 0;
            any = true;
        }
        const crops = m.tune ? /^(map|map_route|map_free|map_cards|dock_left|dock_right|full|\d+,\d+,\d+,\d+)$/
            : /^(dock_left|dock_right|full|\d+,\d+,\d+,\d+)$/;
        if (crops.test(msg.crop || '')) {
            m.crop = msg.crop;
            any = true;
            this._guideTick();
        }
        /* the fine-tune, a render with it: held at its ends */
        if (m.tune && ['+1', '-1', '0'].indexOf(msg.zoom) >= 0) {
            m.zoom = msg.zoom === '0' ? 0 : Math.max(-5, Math.min(5, (m.zoom || 0) + Number(msg.zoom)));
            any = true;
        }
        const SHIFTS = { left: [-1, 0], right: [1, 0], up: [0, -1], down: [0, 1] };
        if (m.tune && (SHIFTS[msg.shift] || msg.shift === 'reset')) {
            const d = SHIFTS[msg.shift];
            const lim = (v) => Math.max(-10, Math.min(10, v));
            m.dx = d ? lim((m.dx || 0) + d[0]) : 0;
            m.dy = d ? lim((m.dy || 0) + d[1]) : 0;
            any = true;
        }
        if (['5', '10', '15'].indexOf(msg.fps) >= 0) {
            m.fps = Number(msg.fps);
            any = true;
        }
        /* every command taken resets the grabber's failures; held off (crash, resources) only a mode or a test lets go */
        const held = m.state === 'failed' && (m.why === 'crash' || m.why === 'resources');
        if (any && (chosen || m.state === 'failed') && (unheld || !held)) {
            this._mirrorSettle(m);
        }
        if (this.statusDelayMs) {
            clearTimeout(this._statusTimer);
            this._statusTimer = setTimeout(() => this._broadcast(this._status()), this.statusDelayMs);
        } else {
            this._broadcast(this._status());
        }
    }

    /* The copy's state after a command, as the render's gate gives it with the map in a theme's window. */
    _mirrorSettle(m) {
        if (m.mode !== 'test' && m.mode !== 'carplay') {
            Object.assign(m, { state: 'off', why: '', source: 'phone', retry_s: 0 });
        } else if (m.mode === 'test' || m.screen === 'carplay') {
            if (m.source !== 'mirror') Object.assign(m, { state: 'starting', why: '', retry_s: 0 });
        } else {
            Object.assign(m, { state: 'waiting', why: m.screen === 'unknown' ? 'unknown' : 'other', source: 'phone', retry_s: 0 });
        }
    }
}

class FakePatch extends LineServer {
    constructor(path) {
        super(path);
        this.state = 'original';   /* original | patched | unknown | error */
        this.panel = null;
        this.res = null;    /* the advertised geometry patchd reports: "WxH" */
        this.safe = null;   /* and its safe area: "WxH+X+Y", null for the default */
        this.mapurl = undefined;   /* the URL edits: 'map' | 'outdated' | 'off' | null; undefined: a daemon that does not send it */
        this.carplay = null;  /* 'deferred' once a patch is written but not active */
        this.pending = null;  /* 'apply' | 'revert': the change waiting for a head-unit start */
        this.conflict = null; /* why the install left carplay as it was */
        this.recovered = null; /* boot recovery removed the patch after that many failed starts */
        this.removable = null;   /* Remove patch would change carplay; null: whether one of ours is on disk, undefined: a daemon that does not send it */
        this.busy = false;
        this.reason = null;
        this.aa = { state: 'original', density: 180, densities: [150, 400, 10], removable: false };   /* Android Auto's patch */
        this.reboots = 0;     /* reboot commands honoured */
        this.restart = { state: 'idle' };
        this.wifi = null;          /* CarPlay's Wi-Fi band: { band: '5' | '2.4', iface, freq } or null */
        this.rebootFails = null;   /* 'refused' | 'stayed' | 'error': the restart fails so */
        this.mute = false;         /* commands received and not answered */
        this.holdAa = false;       /* an Android Auto change stays busy until releaseAa(failure) */
        this.releaseAa = null;
        this.map = { cluster: 1, hud: 0, hud_width_pct: 0, hud_offset_x: 0, hud_offset_y: 0, hud_keep_shown: 0 };
        this.shared = null;
        this.own = {};
        this.active = null;
        this.current = undefined;
        this.profileMute = false;
        this.view = null;          /* CarPlay's view saved: 'map' | 'wide' | 'classic'; null: a patchd before the views */
        this.viewApplied = null;   /* the view the patched carplay was planned with */
        this.viewSpacingMs = 10000;
        this.applyFails = null;    /* an apply fails with this reason */
        this.applyMs = 0;          /* an apply's operation takes this long (0: STEP_MS) */
        this._viewAt = -Infinity;
        this._rebooting = false;
        this._timer = null;
    }

    announce(state, panel, reason, carplay) {
        this.state = state;
        this.panel = panel;
        this.reason = reason;
        this.carplay = carplay || null;
        this._broadcast(this._status());
    }

    /* What the running aapd runs: {dpi, card}, or null for no patch. */
    _aaRun() {
        const a = this.aa;
        if (a.pending) return a.runDpi != null ? { dpi: a.runDpi, card: a.runCard || 'shown' } : null;
        return a.state === 'patched' ? { dpi: a.dpi, card: a.diskCard || 'shown' } : null;
    }

    /* Android Auto's patch is planned for the next start. */
    _aaArmed() {
        const a = this.aa;
        return a.pending ? a.pending === 'apply' : a.state === 'patched';
    }

    /* The state once plan (null: Remove patch) is armed while aapd runs run. */
    _aaAfter(plan, run, chosen) {
        const same = (plan && run && plan.dpi === run.dpi && plan.card === run.card) || (!plan && !run);
        const planned = plan ? { dpi: plan.dpi, diskCard: plan.card } : {};
        if (same) return Object.assign({ state: plan ? 'patched' : 'original' }, planned, chosen, { removable: !!plan });
        return Object.assign({ state: 'unknown', pending: plan ? 'apply' : 'revert', aapd: 'deferred' }, planned, chosen,
            { removable: !!plan, runDpi: run ? run.dpi : null, runCard: run ? run.card : null });
    }

    /* The next head-unit start: aapd runs what is planned, nothing waits. */
    aaStart() {
        const a = this.aa, chosen = { density: a.density, card: a.card, densities: a.densities };
        this.aa = this._aaArmed() ? this._aaAfter({ dpi: a.dpi, card: a.diskCard || 'shown' }, { dpi: a.dpi, card: a.diskCard || 'shown' }, chosen)
            : this._aaAfter(null, null, chosen);
        this._rebooting = false;
        this.restart = { state: 'idle' };
        this._broadcast(this._status());
    }

    _status() {
        const s = { ev: 'status', state: this.busy ? 'busy' : this.state, panel: this.panel,
            res: this.res, safe: this.safe, mapurl: this.mapurl, carplay: this.carplay, reason: this.reason,
            pending: this.pending, conflict: this.conflict, recovered: this.recovered, removed: this.removed, aa: this.aa,
            removable: this.removable !== null ? this.removable : this.pending === 'apply' || (!this.pending && ['patched', 'unknown', 'error'].includes(this.state)),
            busy: this.busy ? 'carplay' : this.aa.state === 'busy' ? 'aa' : this._rebooting ? 'restart' : null,
            restart: this.restart, wifi: this.wifi, own_settings: this._ownSettings() };
        if (this.view !== null) {
            Object.assign(s, { view: this.view, view_applied: this.state === 'patched' ? this.viewApplied : null });
        }
        return s;
    }

    _ownSettings() {
        return Object.keys(this.own).length > 0;
    }

    /* patchd's profileCmd: the settings in effect saved into the entry they
     * belong to, the profile's own or the shared ones put in effect. */
    _profile(msg, socket) {
        const id = msg.id == null ? null : msg.id;
        if (msg.cmd === 'profile-own' && id !== this.current) {
            this._send(socket, { ev: 'profile-own-reply', ok: false, reason: 'not the driver profile in effect' });
            return;
        }
        if (msg.cmd === 'profile') this.current = id;
        if (this.active) this.own[this.active] = this.map; else this.shared = this.map;
        if (msg.cmd === 'profile-own') {
            if (msg.on) this.own[id] = this.own[id] || this.map;
            else delete this.own[id];
        }
        const target = id && this.own[id] ? id : null;
        const want = target ? this.own[target] : this.shared;
        const ownBefore = msg.cmd === 'profile-own' ? !msg.on || this._ownSettings() : null;
        const changed = JSON.stringify(want) !== JSON.stringify(this.map);
        this.active = target;
        this.map = want;
        const r = { ev: `${msg.cmd}-reply`, ok: true, id, own: !!target, changed, settings: want, own_settings: this._ownSettings() };
        if (this.profileDelayMs) setTimeout(() => this._send(socket, r), this.profileDelayMs);
        else this._send(socket, r);
        if (ownBefore !== null && ownBefore !== this._ownSettings()) setTimeout(() => this._broadcast(this._status()), this.statusDelayMs || 0);
    }

    /* CarPlay's Wi-Fi band changes, as patchd sends it: a status. */
    setWifi(wifi) {
        this.wifi = wifi;
        this._broadcast(this._status());
    }

    _onConnect(socket) {
        this.backlog.forEach((line) => this._send(socket, { ev: 'log', line }));
        this._send(socket, this._status());
    }

    _onClose(socket) {
        this._clients.delete(socket);
    }

    _onCommand(msg, socket) {
        this.received.push(msg);
        this.emit('command', msg);
        if (this.mute) {
            return;
        }
        if (msg.cmd === 'status') {
            this._broadcast(this._status());
            return;
        }
        if (msg.cmd === 'profile' || msg.cmd === 'profile-own') {
            if (this.profileDrop) socket.destroy();
            else if (this.profileRefuse) this._send(socket, { ev: 'refused', cmd: msg.cmd, reason: 'not now' });
            else if (!this.profileMute) this._profile(msg, socket);
            return;
        }
        const MAP = { cluster: ['cluster'], hud: ['hud'], 'hud-size': ['hud_width_pct'], 'hud-pos': ['hud_offset_x', 'hud_offset_y'],
            'hud-keep-shown': ['hud_keep_shown'] };
        if (MAP[msg.cmd]) {
            if (!('profile' in msg) ? this._ownSettings() : this.current === undefined || msg.profile !== this.current ||
                    (msg.own === 1) !== !!(msg.profile && this.own[msg.profile])) {
                this._send(socket, { ev: `${msg.cmd}-reply`, ok: false, refused: 'profile', reason: 'not the driver profile in effect',
                    settings: this.map, own_settings: this._ownSettings() });
                return;
            }
            const v = msg.cmd === 'hud-pos' ? [msg.hud_x, msg.hud_y] : [msg.cmd === 'hud-size' ? msg.hud_width_pct : msg.on];
            this.map = Object.assign({}, this.map);
            MAP[msg.cmd].forEach((k, i) => { this.map[k] = v[i]; });
            /* answered once saved, with the settings in effect */
            setTimeout(() => this._send(socket, { ev: `${msg.cmd}-reply`, ok: true, settings: this.map }), this.saveMs || 0);
            return;
        }
        if (msg.cmd === 'reboot') {
            const deny = this._rebooting ? 'a restart is already in progress'
                : this.carplay !== 'deferred' && !this.aa.pending ? 'no restart is pending' : null;
            if (deny) { this._send(socket, { ev: 'reboot-reply', ok: false, reason: deny }); return; }
            this._rebooting = true;
            this.reboots++;
            this.restart = { state: 'restarting' };
            this._send(socket, { ev: 'reboot-reply', ok: true });
            this._broadcast(this._status());
            if (this.rebootFails) {
                this._rebooting = false;
                this.restart = { state: 'failed', code: this.rebootFails };
                if (this.rebootFails === 'stayed') this.restart.possibleAt = Date.now() + 10 * 60000;
                this._send(socket, { ev: 'reboot-reply', ok: false, reason: this.rebootFails });
                this._broadcast(this._status());
            }
            return;
        }
        if (this.busy || this.aa.state === 'busy' || this._rebooting) {
            this._send(socket, { ev: 'refused', cmd: msg.cmd, reason: 'another operation is running' });
            return;
        }
        clearTimeout(this._timer);
        if (/^aa-/.test(msg.cmd)) {
            const density = msg.cmd === 'aa-density' ? msg.value : this.aa.density;
            const card = msg.cmd === 'aa-card' ? msg.value : this.aa.card || 'shown';
            const before = this.aa, run = this._aaRun(), densities = before.densities;
            const plan = msg.cmd === 'aa-revert' ? null : msg.cmd === 'aa-apply' || this._aaArmed() ? { dpi: density, card } : undefined;
            this.aa = Object.assign({}, this.aa, { state: 'busy', reason: msg.cmd === 'aa-revert' ? 'reverting' : 'applying' });
            this._broadcast(this._status());
            /* failure: the change failed so, the values on disk as they were */
            const finish = (failure) => {
                this.aa = failure ? Object.assign({}, before, { state: 'error', reason: failure, error: failure })
                    : plan === undefined ? Object.assign({}, before, { density, card })
                    : this._aaAfter(plan, run, { density, card, densities });
                this.log(msg.cmd + ' done');
                this._broadcast(this._status());
            };
            if (this.holdAa) this.releaseAa = finish;
            else this._timer = setTimeout(finish, STEP_MS);
        } else if (msg.cmd === 'apply') {
            /* the view: one of the three, at most one change per viewSpacingMs; saved once taken, as patchd
             * saves it: once the operation runs, after the busy status that starts it */
            const asked = this.view !== null && msg.view !== undefined;
            if (asked) {
                if (['map', 'wide', 'classic'].indexOf(msg.view) < 0) {
                    this._send(socket, { ev: 'refused', cmd: msg.cmd, reason: 'view must be map, wide or classic' });
                    return;
                }
                if (msg.view !== this.view && Date.now() - this._viewAt < this.viewSpacingMs) {
                    this._send(socket, { ev: 'refused', cmd: msg.cmd, reason: 'view changed moments ago; try again in a few seconds' });
                    return;
                }
            }
            this.busy = true;
            this.reason = 'applying IC_' + String(msg.panel).toUpperCase();
            this.log(this.reason);
            this._broadcast(this._status());
            if (asked && msg.view !== this.view) {
                this._viewAt = Date.now();
                this.view = msg.view;
                this.log(`CarPlay view: ${msg.view} chosen`);
            }
            this._timer = setTimeout(() => {
                this.busy = false;
                if (this.applyFails) {
                    this.state = 'error';
                    this.reason = this.applyFails;
                    this.log('apply failed');
                    this._broadcast(this._status());
                    return;
                }
                this.state = 'patched';
                this.panel = msg.panel;
                /* The geometry the patcher writes: the high panel's size and
                 * safe area; the mid panel keeps the stock geometry. */
                this.res = msg.panel === 'high' ? '1088x480' : null;
                this.safe = null;   /* the default (of the view's plan), or none on the mid panel */
                if (this.mapurl !== undefined) this.mapurl = this.view === 'classic' ? 'off' : 'map';
                this.viewApplied = this.view;
                this.reason = 'restarted';
                this.log('apply done');
                this._broadcast(this._status());
            }, this.applyMs || STEP_MS);
        } else if (msg.cmd === 'revert') {
            this.busy = true;
            this.reason = 'reverting';
            this.log(this.reason);
            this._broadcast(this._status());
            this._timer = setTimeout(() => {
                this.busy = false;
                this.state = 'original';
                this.panel = null;
                this.res = null;
                this.safe = null;
                this.viewApplied = null;
                this.reason = 'restarted';
                this.log('revert done');
                this._broadcast(this._status());
            }, STEP_MS);
        }
    }
}

class FakeLogs extends LineServer {
    constructor(path) {
        super(path);
        this.url = 'http://172.16.222.97:8475/0123456789abcdef0123456789abcdef/';
        this.archives = [];
        this.saving = false;
        this.error = null;
        this.saved = null;
        this.failWith = null;
    }

    state() {
        return { ev: 'state', url: this.url, saving: this.saving, error: this.error, saved: this.saved,
            archives: this.archives };
    }

    announce() {
        this._broadcast(this.state());
    }

    _onConnect(socket) {
        this._send(socket, this.state());
    }

    _onClose(socket) {
        this._clients.delete(socket);
    }

    _onCommand(msg) {
        this.received.push(msg);
        this.emit('command', msg);
        if (msg.cmd !== 'save' || this.saving) {
            return;
        }
        this.saving = true;
        this.error = null;
        this.announce();
        setTimeout(() => {
            this.saving = false;
            this.error = this.failWith;
            if (!this.failWith) {
                this.saved = `woc-logs-20261103T07${String(this.archives.length).padStart(2, '0')}00Z.tar.gz`;
                this.archives = [{ name: this.saved, size: 412 * 1024, mtime: Date.now() }].concat(this.archives).slice(0, 5);
            }
            this.announce();
        }, STEP_MS);
    }
}

module.exports = { FakeRender, FakePatch, FakeLogs, RENDER_PAGE, RENDER_FPS, mirrorRect };

if (require.main === module) {
    const render = new FakeRender(process.argv[2] || '/tmp/woc-render.sock');
    const patch = new FakePatch(process.argv[3] || '/tmp/woc-patch.sock');
    render.on('command', (m) => console.log(`render <- ${JSON.stringify(m)}`));
    patch.on('command', (m) => console.log(`patch  <- ${JSON.stringify(m)}`));
    render.log('fake render tool started');
    patch.log('fake patch daemon started');
    process.stdin.on('data', () => render.stream(render.state === 'idle'));
    Promise.all([render.listen(), patch.listen()])
        .then(() => console.log(`fake render on ${render.path}\nfake patch on ${patch.path}\n` +
            'Enter starts or stops the CarPlay stream'));
}
