#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* patchd's carplay-restart (PATCH.md "Activation"): CarPlay restarted alone
 * at an app's confirmed request, on a synthetic carplay build
 * (synthetic_carplay.js), as patchd_view_test.js runs patchd: a fake
 * systemctl, mount, recmgr list and /proc (carplay_proc.js), dummy processes
 * standing in for carplay, and a fake DLT capture service. No firmware.
 *
 * Every status carries carplay_restart: possible (read 2 s after the start),
 * the state of the last restart, when the next is taken and how many are
 * left this boot; the logs reply too, and the fields a 0.16.10 status had
 * stay as they were. A request is refused, with its code and why and to its
 * asker alone, without the owner's confirm, where the asker says the car is
 * not in P, moving or in a call, while another operation runs, while a
 * change waits for the next head-unit start (an earlier boot's marker is
 * removed and does not count), where patchd may not restart carplay
 * (recmgr's list, systemd's drop-in: status says so too), where carplay does
 * not run the enabled patch or its next start is not armed with it, while
 * the remount lock is held (and for a change marked pending meanwhile),
 * within the spacing and past the boot's limit; none of these kills or
 * starts carplay. One taken answers restarting, says busy carplay-restart
 * with the patch's own state, follows carplay's DLT, SIGKILLs it (its run
 * recorded for boot recovery) and starts it with the calls an apply makes,
 * never a systemctl restart or stop, and tells every client how it ended:
 * done, or failed (start failed; up without the plan). Each counts before
 * the kill, across patchd's restart, and not in another boot. A SIGTERM
 * waits for the end. The logs socket takes no carplay-restart.
 *
 * A refusal reaches no other client, and one that saw busy while the lock
 * was waited for gets the status after it. A head unit the tool refuses, a
 * restart that cannot be recorded, a request while patchd stops or the head
 * unit restarts: refused, nothing killed; a SIGTERM while the lock is waited
 * for ends patchd at once. A killed carplay still there after the wait:
 * failed, nothing started, carplay-killed taken back for boot recovery; with
 * nothing running a request says so. With none left this boot the answer is
 * boot-limit, with no possibleAt. A restart before the head unit slept is as
 * old as the boot's clock with the sleep in it says. systemd's drop-in, read
 * 2 s after the start: a client there before gets the status after it; a
 * systemctl that fails reads as unknown, not as "not loaded", and is asked
 * again; a status asks again where nothing was read yet.
 *
 * Every restart patchd makes SIGKILLs the main PID the fake unit names:
 * each is a dummy this test started for it just before (unitFresh), and a
 * start makes another live dummy the main PID (or none), never a PID that
 * may have ended, and been reused, since.
 *
 *   node patchd_carplay_restart_test.js
 *   WOC_PATCHD_BEFORE=<patchd.js of an earlier release, in a copy of patch/> node patchd_carplay_restart_test.js
 *       also checks the first status against that patchd's, carplay_restart aside
 */
'use strict';

var headUnitEnv = require('./head_unit_env.js');   /* a HIGH head unit, coded KI_KOMBI_VARIANT 7, for every patcher and patchd this runs */
var carplayProc = require('./carplay_proc.js');
var synthetic = require('./synthetic_carplay.js');

var fs = require('fs');
var net = require('net');
var path = require('path');
var tmp = require('./tmp.js');
var cp = require('child_process');

var PATCHD = path.join(__dirname, '..', 'patchd.js');

var fails = 0;
function ok(name, cond, detail) {
    process.stdout.write((cond ? 'ok   ' : 'FAIL ') + name + (detail !== undefined && !cond ? '  — ' + detail : '') + '\n');
    if (!cond) fails++;
}
function sleep(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

var dir = tmp.dir();
var TGT = path.join(dir, 'carplay');
fs.writeFileSync(TGT, synthetic.build({}).buf);
var DROPIN = path.join(dir, 'carplay.service.d', '50-waze-on-cluster.conf');
var SYSTEMD = path.join(dir, 'systemd.json');
var CALLS = path.join(dir, 'calls');            /* systemctl's calls and the capture service's follows, in order */
var MOUNTS = path.join(dir, 'mounts');
var RECMGR = path.join(dir, 'recmgr-restartlist.conf');
var PROC_STAT = path.join(dir, 'stat');
var BOOT_ID = path.join(dir, 'boot_id');
var STATE = path.join(dir, 'var');
var RUN = path.join(dir, 'run');
var ENV_FILE = path.join(RUN, 'carplay.env');
var LIB = path.join(dir, 'libwocpatch.so');
var PASSWD = path.join(dir, 'passwd');
var PROC = path.join(dir, 'proc');
var BIN = path.join(dir, 'bin');
var UNITS = path.join(dir, 'units');
var SHM = path.join(dir, 'sock');
var SOCK = path.join(SHM, 'patch.sock');
var LOGS_SOCK = path.join(SHM, 'patch-logs.sock');
var PENDING = path.join(SHM, 'activation-pending');
var KILLED = path.join(SHM, 'carplay-killed');
var RESTARTS = path.join(SHM, 'carplay-restarts.json');
var LOCK = path.join(SHM, 'remount.lock');
var CAPTURE_SOCK = path.join(dir, 'capture.sock');
var BOOT_S = Math.floor(Date.now() / 1000) - 60;
fs.writeFileSync(PROC_STAT, 'cpu  1 2 3\nbtime ' + BOOT_S + '\n');
fs.writeFileSync(BOOT_ID, 'boot-1\n');
fs.writeFileSync(LIB, 'a stand-in for libwocpatch.so\n');
fs.writeFileSync(PASSWD, 'root:x:0:0::/:/bin/sh\ncia_13002:x:13002:13002::/:/bin/false\n');
fs.writeFileSync(MOUNTS, '/dev/root / ext4 ro 0 0\n');
fs.writeFileSync(CALLS, '');
[PROC, BIN, UNITS, path.join(dir, 'projection-proc'), path.join(dir, 'projection-sys')].forEach(function (d) { fs.mkdirSync(d); });
fs.writeFileSync(RECMGR, '[Whitelist]\nHBAdasMgu\ncarplay\n[WhitelistExitSuccess]\nHBAdasMgu\ncarplay\n');
fs.utimesSync(RECMGR, BOOT_S - 3600, BOOT_S - 3600);

/* systemctl as patchd_view_test.js's, and a start makes the unit's `next`
 * dummy its main PID (none without one) and runs carplay from the file on
 * disk: armed when this boot's env file is there, stock with `stock`; with
 * `startfail` it fails; with `dropinfail` the drop-in's read fails. */
var HELPER = path.join(__dirname, 'carplay_proc.js');
fs.writeFileSync(path.join(BIN, 'systemctl'), '#!' + process.execPath + '\n' + [
    "var fs = require('fs');",
    "var P = " + JSON.stringify(PROC) + ", T = " + JSON.stringify(TGT) + ", RUN = " + JSON.stringify(RUN) + ";",
    "var proc = require(" + JSON.stringify(HELPER) + ");",
    "var ST = " + JSON.stringify(SYSTEMD) + ";",
    "var st = JSON.parse(fs.readFileSync(ST, 'utf8'));",
    "var a = process.argv.slice(2);",
    "fs.appendFileSync(" + JSON.stringify(CALLS) + ", a.join(' ') + '\\n');",
    "if (a[0] === 'show' && a.indexOf('DropInPaths') >= 0) {",
    "    if (st.dropinfail) { process.stderr.write('Failed to get properties: Connection timed out\\n'); process.exit(1); }",
    "    process.stdout.write('DropInPaths=' + (st.dropin === false ? '' : " + JSON.stringify(DROPIN) + ") + '\\n');",
    "}",
    "else if (a[0] === 'show' && (a.indexOf('Environment') >= 0 || a.indexOf('User') >= 0)) {",
    "    if (a.indexOf('Environment') >= 0) process.stdout.write('Environment=LD_PRELOAD=/usr/lib/libschedconfig.so.1\\n');",
    "    if (a.indexOf('User') >= 0) process.stdout.write('User=cia_13002\\n');",
    "}",
    "else if (a[0] === 'show') process.stdout.write('MainPID=' + st.pid + '\\nInvocationID=inv-' + st.pid + '\\nExecMainStartTimestampMonotonic=5\\n');",
    "else if (a[0] === 'start') {",
    "    if (st.startfail) { process.stderr.write('Job for carplay.service failed.\\n'); process.exit(1); }",
    "    st.pid = st.next || 0; st.next = 0; st.state = 'active'; fs.writeFileSync(ST, JSON.stringify(st));",
    "    if (st.pid) proc.start(P, st.pid, T, st.stock ? null : RUN); else proc.stop(P);",
    "}",
    "else if (a[0] === 'is-active') { process.stdout.write(st.state + '\\n'); process.exit(st.state === 'active' ? 0 : 3); }",
].join('\n') + '\n');
fs.chmodSync(path.join(BIN, 'systemctl'), 0o755);
fs.writeFileSync(path.join(BIN, 'journalctl'), '#!/bin/sh\nexit 0\n');
fs.chmodSync(path.join(BIN, 'journalctl'), 0o755);
var MOUNT = path.join(BIN, 'mount');
fs.writeFileSync(MOUNT, '#!/bin/sh\nexit 0\n');
fs.chmodSync(MOUNT, 0o755);

var dummies = {};
function dummyCarplay() {
    var c = cp.spawn(process.execPath, ['-e', 'setInterval(function () {}, 1e6)'], { stdio: 'ignore' });
    c.died = new Promise(function (r) { c.on('exit', function (code, signal) { r(signal || code); }); });
    dummies[c.pid] = c;
    return c;
}
function alive(c) { return !!c && c.exitCode === null && c.signalCode === null; }
function unit() { return JSON.parse(fs.readFileSync(SYSTEMD, 'utf8')); }
function setUnit(fields) { fs.writeFileSync(SYSTEMD, JSON.stringify(Object.assign(unit(), fields))); }
/* carplay runs as a fresh dummy (its fake /proc as a start armed now runs
 * it), and the next start makes another fresh one the main PID: patchd's
 * SIGKILL goes to the first. */
function unitFresh(fields) {
    var cur = dummyCarplay(), next = dummyCarplay();
    fs.writeFileSync(SYSTEMD, JSON.stringify(Object.assign({ pid: cur.pid, next: next.pid, state: 'active', dropin: true, startfail: false, stock: false }, fields || {})));
    carplayProc.start(PROC, cur.pid, TGT, RUN);
    return { cur: cur, next: next };
}
/* The unit's main PID is one of the dummies, alive. */
function mainAlive() { return alive(dummies[unit().pid]); }

function calls() { return fs.readFileSync(CALLS, 'utf8').split('\n').filter(Boolean); }
/* systemctl's calls from line `from` on, without the capture service's. */
function systemctlCalls(from) { return calls().slice(from).filter(function (l) { return !/^capture /.test(l); }); }
/* As patchd_patch_test.js's: not the reads of carplay's main PID (for its
 * memory) or of its unit's environment and user (for the arming). */
function restartCalls(list) { return list.filter(function (l) { return !/^show carplay\.service( -p (MainPID|Environment|User))+$/.test(l); }); }
/* Nothing read about restarting carplay (the drop-in, the run to kill),
 * nothing started, killed or stopped since line `from`. */
function quiet(from) { return restartCalls(systemctlCalls(from)).length === 0; }
/* Nothing but reads of systemctl since line `from`. */
function readsOnly(from) { return systemctlCalls(from).every(function (l) { return /^show /.test(l); }); }
function readJson(f) { try { return JSON.parse(fs.readFileSync(f, 'utf8')); } catch (e) { return null; } }
function readText(f, enc) { try { return fs.readFileSync(f, enc || 'utf8'); } catch (e) { return null; } }
function unlinkQuiet(f) { try { fs.unlinkSync(f); } catch (e) {} }
/* A status's carplay_restart, {} without one. */
function crOf(s) { return (s && s.carplay_restart) || {}; }

/* The capture service: each follow and unfollow recorded in CALLS
 * ("capture follow <app> <session>", "capture unfollow"), the follow open
 * from a follow until an unfollow; mute: nothing answered. */
var capture = { mute: false, follow: 'off' };
net.createServer(function (c) {
    var buf = '';
    c.on('error', function () {});
    c.on('data', function (d) {
        buf += d;
        var i = buf.indexOf('\n');
        if (i < 0) return;
        var m = JSON.parse(buf.slice(0, i));
        if (m.cmd === 'follow') fs.appendFileSync(CALLS, 'capture follow ' + m.app + ' ' + m.session + '\n');
        if (m.cmd === 'unfollow') fs.appendFileSync(CALLS, 'capture unfollow\n');
        if (m.cmd === 'follow' || m.cmd === 'unfollow') capture.follow = m.cmd === 'follow' ? 'open' : 'off';
        if (capture.mute) return;
        c.end(JSON.stringify({ state: 'closed', follow: capture.follow, contexts: 'at INFO: ACP/CCLG' }) + '\n');
    });
}).listen(CAPTURE_SOCK);

var ENV = Object.assign({}, process.env, {
    PATH: BIN + path.delimiter + process.env.PATH,
    WOC_PATCH_SOCK: SOCK,
    WOC_CARPLAY: TGT,
    WOC_MOUNT: MOUNT,
    WOC_PROC_MOUNTS: MOUNTS,
    WOC_RESTART_POLL_MS: '20',
    WOC_RECMGR_CONF: RECMGR,
    WOC_CARPLAY_DROPIN: DROPIN,
    WOC_RECMGR_AT_BOOT: path.join(dir, 'no-recmgr-at-boot.json'),
    WOC_PROC_STAT: PROC_STAT,
    WOC_BOOT_ID: BOOT_ID,
    WOC_CAPTURE_SOCK: CAPTURE_SOCK,
    WOC_DLT_RECEIVE: path.join(dir, 'no-dlt-receive'),
    WOC_DLT_RETRY_MS: '600000',
    WOC_STATE_DIR: STATE,
    WOC_PRELOAD_DIR: RUN,
    WOC_PRELOAD_LIB: LIB,
    WOC_PASSWD: PASSWD,
    WOC_REMOUNT_LOCK: LOCK,
    WOC_PROC: PROC,
    WOC_UNIT_DIRS: UNITS,
    WOC_PROJECTION_PROC: path.join(dir, 'projection-proc'),
    WOC_PROJECTION_SYS: path.join(dir, 'projection-sys'),
    WOC_FOLLOW_AFTER_START_MS: '100',
    WOC_FOLLOW_MS: '300',
    WOC_FOLLOW_AHEAD_KEEP_MS: '3000',
    WOC_AAPD: path.join(dir, 'no-aapd'),
});

var patchd = null, patchdLog = '';
async function startPatchd(extra, file) {
    var p = cp.spawn(process.execPath, [file || PATCHD], { env: Object.assign({}, ENV, extra || {}), stdio: ['ignore', 'pipe', 'inherit'] });
    patchd = p;
    patchdLog = '';
    p.exited = new Promise(function (r) { p.on('exit', function (code, signal) { r({ code: code, signal: signal }); }); });
    p.stdout.on('data', function (d) { if (patchd === p) patchdLog += d; });
    for (var i = 0; i < 400 && patchdLog.indexOf('patchd listening on') < 0; i++) await sleep(25);
}
async function stopPatchd() {
    var p = patchd;
    if (p.exitCode !== null || p.signalCode !== null) return;
    p.kill('SIGTERM');
    await Promise.race([p.exited, sleep(5000)]);
    if (p.exitCode === null && p.signalCode === null) p.kill('SIGKILL');
}
function logLines(re) { return patchdLog.split('\n').filter(function (l) { return re.test(l); }); }

/* A connection to sockPath: every message kept (msgs), next(pred) the next
 * one pred accepts, send(obj or line). */
function client(sockPath) {
    return new Promise(function (resolve, reject) {
        var c = net.connect(sockPath), buf = '', waiters = [];
        var api = { msgs: [] };
        api.closed = new Promise(function (r) { c.on('close', r); });
        api.send = function (o) { c.write(typeof o === 'string' ? o : JSON.stringify(o) + '\n'); };
        api.next = function (pred, ms) {
            return new Promise(function (res, rej) {
                var tm = setTimeout(function () { rej(new Error('timed out; log: ' + patchdLog.slice(-1500))); }, ms || 30000);
                waiters.push({ pred: pred, res: function (m) { clearTimeout(tm); res(m); } });
            });
        };
        api.close = function () { c.destroy(); };
        c.setEncoding('utf8');
        c.on('error', function (e) { reject(e); });
        c.on('data', function (d) {
            buf += d;
            var i;
            while ((i = buf.indexOf('\n')) >= 0) {
                var m = JSON.parse(buf.slice(0, i));
                buf = buf.slice(i + 1);
                api.msgs.push(m);
                waiters = waiters.filter(function (w) { if (w.pred(m)) { w.res(m); return false; } return true; });
            }
        });
        c.on('connect', function () { resolve(api); });
    });
}
function isStatus(m) { return m.ev === 'status'; }
function isReply(m) { return m.ev === 'carplay-restart-reply'; }
function isEnd(m) { return isReply(m) && (m.state === 'done' || m.state === 'failed'); }
/* A client once the status patchd sends on connecting is in (first). */
async function connected() {
    var c = await client(SOCK);
    c.first = await c.next(isStatus);
    return c;
}
async function firstStatus() { var c = await connected(); c.close(); return c.first; }

/* The request as Cat Clusters sends it, with fields replaced (undefined: left out). */
var BASE = { cmd: 'carplay-restart', confirm: 1, lever: 'P', speed_kmh: 0, call: null, by: 'cat-clusters' };
function req(o) {
    var m = Object.assign({}, BASE, o || {});
    Object.keys(o || {}).forEach(function (k) { if (o[k] === undefined) delete m[k]; });
    return m;
}
/* msg (or lines) sent on a new connection: its carplay-restart-reply, and
 * for one taken its end and the status after it. {reply, end, msgs} */
async function ask(msg) {
    var c = await connected();
    var first = c.next(isReply);
    c.send(msg);
    var r = await first, end = null;
    if (r.ok) {
        end = await c.next(isEnd, 20000).catch(function () { return null; });
        if (end) await c.next(function (m) { return isStatus(m) && m.busy === null; }).catch(function () {});
    }
    c.close();
    return { reply: r, end: end, msgs: c.msgs };
}
async function refusal(msg) { return (await ask(msg)).reply; }

/* apply and revert as patchd_view_test.js sends them: the first status
 * that says how it ended, or the refusal. */
function op(cmd) {
    return new Promise(function (resolve, reject) {
        client(SOCK).then(function (c) {
            c.next(isStatus).then(function () {
                c.send(cmd);
                return c.next(function (m) { return m.ev === 'refused' || m.state === 'error' || m.carplay === 'restarted' || m.carplay === 'deferred'; });
            }).then(function (m) { c.close(); resolve(m); }, reject);
        }, reject);
    });
}

/* The fields a status had in 0.16.10: always, and where they apply. */
var KEYS_0_16 = ['ev', 'state', 'panel', 'mode', 'res', 'safe', 'mapurl', 'view', 'view_applied', 'removable', 'busy', 'restart', 'aa', 'wifi', 'own_settings'];
var KEYS_0_16_SOME = ['reason', 'carplay', 'pending', 'conflict', 'recovered', 'removed'];
var RESTART_KEYS = ['state', 'code', 'reason', 'possibleAt'];
var AA_KEYS = ['state', 'density', 'card', 'densities', 'removable', 'reason', 'conflict', 'aapd', 'recovered', 'recoveredWhy', 'removed', 'pending', 'dpi',
    'diskCard', 'runDpi', 'runCard', 'changeAt', 'error'];
function without(o, k) { var c = Object.assign({}, o); delete c[k]; return c; }
function within(a, b, ms) { return typeof a === 'number' && typeof b === 'number' && Math.abs(a - b) <= ms; }

async function main() {
    fs.writeFileSync(SYSTEMD, JSON.stringify({ pid: 0, next: 0, state: 'active', dropin: true }));
    var r, a, st, u, n, t0, took, c;

    /* T1: the status after the start. */
    var before = null;
    if (process.env.WOC_PATCHD_BEFORE) {
        await startPatchd(null, process.env.WOC_PATCHD_BEFORE);
        await sleep(2500);
        before = await firstStatus();
        await stopPatchd();
    }
    await startPatchd();
    t0 = Date.now();
    var early = await connected();   /* there before systemd's drop-in is read */
    for (;;) {
        st = await firstStatus();
        if ((st.carplay_restart && st.carplay_restart.possible !== null) || Date.now() - t0 > 5000) break;
        await sleep(100);
    }
    took = Date.now() - t0;
    ok('T1: carplay_restart after the start: possible, idle, 5 left, nothing more', JSON.stringify(st.carplay_restart) === '{"possible":true,"state":"idle","left":5}',
        JSON.stringify(st));
    ok('T1: possible read within ~3 s of the start (' + took + ' ms)', took <= 3500);
    ok('T1: every field of a 0.16.10 status there, carplay_restart the one added', JSON.stringify(Object.keys(st)) === JSON.stringify(KEYS_0_16.concat('carplay_restart')),
        JSON.stringify(Object.keys(st)));
    ok('T1: and as it was: original, not busy, restart idle, view map', st.state === 'original' && st.busy === null && JSON.stringify(st.restart) === '{"state":"idle"}' &&
        st.view === 'map' && st.view_applied === null && st.removable === false && st.wifi === null && st.own_settings === false, JSON.stringify(st));
    if (before) ok('T1: the same as the status of ' + process.env.WOC_PATCHD_BEFORE + ', carplay_restart aside', JSON.stringify(without(st, 'carplay_restart')) === JSON.stringify(before),
        JSON.stringify(before) + '\n' + JSON.stringify(st));
    c = await connected();
    var logsP = c.next(function (m) { return m.ev === 'logs'; });
    c.send({ cmd: 'logs' });
    var logs = await logsP;
    c.close();
    function known(m) { return isStatus(m) && crOf(m).possible !== null; }
    var earlyAfter = early.msgs.filter(known)[0] || await early.next(known, 4000).catch(function () { return null; });
    early.close();
    ok('T1: a client there before the drop-in was read: possible null, then, unasked, the status after the read', crOf(early.first).possible === null &&
        !!earlyAfter && crOf(earlyAfter).possible === true, JSON.stringify([early.first.carplay_restart, earlyAfter && earlyAfter.carplay_restart]));
    ok('T1: the logs reply carries carplay_restart too', !!logs.carplay_restart && logs.carplay_restart.possible === true && logs.carplay_restart.state === 'idle' &&
        logs.carplay_restart.left === 5, JSON.stringify(logs.carplay_restart));

    /* The patch applied: carplay patched in memory, restarted, its next start armed. */
    u = unitFresh();
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb' });
    ok('(the patch applied: patched, carplay restarted, its next start armed)', r.state === 'patched' && r.carplay === 'restarted' && fs.existsSync(ENV_FILE) &&
        unit().pid === u.next.pid && mainAlive(), JSON.stringify(r));

    /* T25: a client that asks nothing sees none of the refusals below
     * (T2-T15, T27, T28): each goes to its asker alone. */
    var bystander = await connected();

    /* T2-T5: what the asker says, refused before anything is read. */
    n = calls().length;
    var bad = [];
    var cases = [{ confirm: undefined }, { confirm: 0 }, { confirm: '1' }];
    for (var i = 0; i < cases.length; i++) bad.push(await refusal(req(cases[i])));
    ok('T2: confirm missing, 0 or "1": refused, code confirm, why', bad.every(function (x) {
        return JSON.stringify(x) === JSON.stringify({ ev: 'carplay-restart-reply', ok: false, code: 'confirm',
            reason: 'confirm 1 is required: the owner confirms the car is in P and a call may drop' });
    }), JSON.stringify(bad));
    ok('T2: carplay neither killed nor started, nothing read for it', quiet(n) && mainAlive(), JSON.stringify(systemctlCalls(n)));

    n = calls().length;
    bad = [await refusal(req({ lever: 'D' })), await refusal(req({ lever: undefined })), await refusal(req({ lever: 'p' }))];
    ok('T3: lever "D", none, "p": refused, code lever, with what the asker said', bad.every(function (x) { return x.ok === false && x.code === 'lever'; }) &&
        bad[0].reason === 'not in P (as the asker says: "D")' && bad[1].reason === 'not in P (as the asker says: none given)', JSON.stringify(bad));
    ok('T3: carplay neither killed nor started', quiet(n) && mainAlive());

    n = calls().length;
    bad = [await refusal(req({ speed_kmh: 3 })), await refusal(req({ speed_kmh: undefined })), await refusal(req({ speed_kmh: '0' })), await refusal(req({ speed_kmh: 0.5 }))];
    ok('T4: speed_kmh 3, none, "0", 0.5: refused, code moving, with what the asker said', bad.every(function (x) { return x.ok === false && x.code === 'moving'; }) &&
        bad[0].reason === 'the car is not standing still (as the asker says: 3)' && bad[2].reason === 'the car is not standing still (as the asker says: "0")',
        JSON.stringify(bad));
    ok('T4: carplay neither killed nor started', quiet(n) && mainAlive());

    n = calls().length;
    bad = [await refusal(req({ call: 1 })), await refusal(req({ call: 'x' })), await refusal(req({ call: undefined }))];
    ok('T5: call 1, "x", none: refused, code call', bad.every(function (x) { return x.ok === false && x.code === 'call'; }) &&
        bad[0].reason === 'a call is active (as the asker says)' && /\(as the asker says: "x"\)$/.test(bad[1].reason), JSON.stringify(bad));
    ok('T5: carplay neither killed nor started', quiet(n) && mainAlive());

    /* T27: a head unit the tool refuses (its variant unknown). */
    headUnitEnv.set(headUnitEnv.NONE);
    n = calls().length;
    r = await refusal(req({}));
    headUnitEnv.set(headUnitEnv.HIGH);
    ok('T27: a head unit the tool refuses: refused, code unsupported, its why; nothing read for a restart, carplay neither killed nor started',
        r.ok === false && r.code === 'unsupported' && r.reason === headUnitEnv.REFUSED && quiet(n) && mainAlive(), JSON.stringify(r) + ' ' + JSON.stringify(systemctlCalls(n)));

    /* T23: the logs socket takes no carplay-restart. */
    n = calls().length;
    c = await client(LOGS_SOCK);
    c.send(req({}));
    var closed = await Promise.race([c.closed.then(function () { return true; }), sleep(3000).then(function () { return false; })]);
    ok('T23: carplay-restart on the logs socket: closed, nothing answered, nothing restarted', closed && c.msgs.length === 0 && quiet(n) && mainAlive(),
        JSON.stringify(c.msgs));
    c.close();

    /* T9: a change pending this boot. */
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply', reason: 'patch armed in memory; takes effect at the next head-unit start', boot: 'boot-1' }) + '\n');
    n = calls().length;
    r = await refusal(req({}));
    ok('T9: a change pending this boot: refused, code pending, why, before anything is read for a restart', r.ok === false && r.code === 'pending' &&
        r.reason === 'a CarPlay change waits for the next head-unit start: restart the head unit (reboot) instead' && quiet(n) && mainAlive(),
        JSON.stringify(r) + ' ' + JSON.stringify(systemctlCalls(n)));
    unlinkQuiet(PENDING);

    /* T10: recmgr's list written after the boot. */
    fs.utimesSync(RECMGR, Date.now() / 1000, Date.now() / 1000);
    n = calls().length;
    r = await refusal(req({}));
    st = await firstStatus();
    ok('T10: recmgr\'s list written after the boot: refused, code blocked, why', r.ok === false && r.code === 'blocked' &&
        r.reason === 'recmgr did not load a carplay restart entry this boot', JSON.stringify(r));
    ok('T10: status possible false, blocked why', crOf(st).possible === false && crOf(st).blocked === r.reason, JSON.stringify(st.carplay_restart));
    ok('T10: carplay neither killed nor started, systemctl only read', readsOnly(n) && mainAlive(), JSON.stringify(systemctlCalls(n)));
    fs.utimesSync(RECMGR, BOOT_S - 3600, BOOT_S - 3600);

    /* T11: systemd without the drop-in. */
    setUnit({ dropin: false });
    n = calls().length;
    r = await refusal(req({}));
    st = await firstStatus();
    ok('T11: systemd has not loaded the drop-in: refused, code blocked, why', r.ok === false && r.code === 'blocked' && r.reason === 'systemd has not loaded ' + DROPIN,
        JSON.stringify(r));
    ok('T11: status possible false, blocked why', crOf(st).possible === false && crOf(st).blocked === r.reason, JSON.stringify(st.carplay_restart));
    ok('T11: carplay neither killed nor started, systemctl only read', readsOnly(n) && mainAlive(), JSON.stringify(systemctlCalls(n)));
    setUnit({ dropin: true });

    /* T12: the patch removed. */
    u = unitFresh();
    r = await op({ cmd: 'revert' });
    ok('(the patch removed: original, carplay restarted)', r.state === 'original' && r.carplay === 'restarted' && mainAlive(), JSON.stringify(r));
    n = calls().length;
    r = await refusal(req({}));
    ok('T12: the patch removed: refused, code not-patched, why', r.ok === false && r.code === 'not-patched' &&
        r.reason === 'carplay does not run the map patch: apply it first (no enabled patch)', JSON.stringify(r));
    ok('T12: carplay neither killed nor started', readsOnly(n) && mainAlive(), JSON.stringify(systemctlCalls(n)));
    u = unitFresh();
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb' });
    ok('(the patch applied again)', r.state === 'patched' && r.carplay === 'restarted' && mainAlive(), JSON.stringify(r));

    /* T13: carplay started with another plan's WOC_PATCH_ID. */
    var environ = path.join(PROC, String(unit().pid), 'environ'), environWas = readText(environ, 'latin1') || '';
    fs.writeFileSync(environ, environWas.replace(/WOC_PATCH_ID=[0-9a-f]{64}/, 'WOC_PATCH_ID=' + new Array(65).join('0')), 'latin1');
    n = calls().length;
    r = await refusal(req({}));
    ok('T13: carplay runs another plan (its WOC_PATCH_ID): refused, code not-patched, why', /WOC_PATCH_ID=[0-9a-f]{64}/.test(environWas) && r.ok === false &&
        r.code === 'not-patched' && r.reason === 'carplay does not run the map patch: apply it first (it runs another plan than the enabled one)', JSON.stringify(r));
    ok('T13: carplay neither killed nor started', readsOnly(n) && mainAlive(), JSON.stringify(systemctlCalls(n)));
    fs.writeFileSync(environ, environWas, 'latin1');

    /* T14: carplay's next start not armed. */
    var envWas = readText(ENV_FILE);
    unlinkQuiet(ENV_FILE);
    n = calls().length;
    r = await refusal(req({}));
    ok('T14: carplay\'s next start not armed: refused, code not-armed, why', r.ok === false && r.code === 'not-armed' &&
        r.reason === 'carplay\'s next start is not armed with the patch: it would start without the map', JSON.stringify(r));
    ok('T14: carplay neither killed nor started', readsOnly(n) && mainAlive(), JSON.stringify(systemctlCalls(n)));
    if (envWas !== null) fs.writeFileSync(ENV_FILE, envWas);

    /* T8: while an apply runs. */
    u = unitFresh();
    c = await connected();
    var replyP = c.next(isReply);
    c.send(JSON.stringify({ cmd: 'apply', panel: 'high', mode: 'avb' }) + '\n' + JSON.stringify(req({})) + '\n');
    r = await replyP;
    ok('T8: while an apply runs: refused, code busy, why', r.ok === false && r.code === 'busy' && r.reason === 'another operation is running', JSON.stringify(r));
    st = await c.next(function (m) { return isStatus(m) && m.busy === null && m.state !== 'busy'; });
    c.close();
    ok('(the apply ended: patched, nothing restarted)', st.state === 'patched' && unit().pid === u.cur.pid && mainAlive(), JSON.stringify(st));

    /* T15: the remount lock held by a live process (this test), and an
     * earlier boot's pending marker (T9: not counted, removed). */
    fs.writeFileSync(LOCK, process.pid + ' ' + new Date().toISOString() + '\n');
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply', reason: 'patch armed in memory; takes effect at the next head-unit start', boot: 'boot-0' }) + '\n');
    n = calls().length;
    t0 = Date.now();
    var refusalP = refusal(req({}));
    /* T26: a client come while the lock is waited for (it sees busy) */
    await sleep(800);
    var seer = await connected();
    var seerAfter = seer.next(function (m) { return isStatus(m) && m.busy === null; }, 6000).catch(function () { return null; });
    r = await refusalP;
    took = Date.now() - t0;
    seerAfter = await seerAfter;
    seer.close();
    ok('T26: a client come while the lock was waited for: busy carplay-restart, then, after the refusal, a status not busy; no reply of the asker\'s',
        seer.first.busy === 'carplay-restart' && !!seerAfter && !seer.msgs.some(isReply), JSON.stringify([seer.first.busy, seerAfter && seerAfter.busy, seer.msgs.filter(isReply)]));
    ok('T15: the remount lock held: refused after ~3 s, code lock, why (' + took + ' ms)', r.ok === false && r.code === 'lock' &&
        r.reason === 'an install or boot recovery holds the remount lock; try again' && took >= 2800 && took < 9000, JSON.stringify(r));
    ok('T15: carplay neither killed nor started, the lock left to its holder', readsOnly(n) && mainAlive() && fs.existsSync(LOCK), JSON.stringify(systemctlCalls(n)));
    ok('T9: an earlier boot\'s marker is removed, not counted', !fs.existsSync(PENDING));
    /* A change marked pending while the lock is waited for (an install's). */
    c = await connected();
    replyP = c.next(isReply);
    c.send(req({}));
    await sleep(1000);
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply', reason: 'patch armed in memory; takes effect at the next head-unit start', boot: 'boot-1' }) + '\n');
    unlinkQuiet(LOCK);
    r = await replyP;
    c.close();
    ok('T15: a change marked pending while the lock was waited for: refused under the lock, code pending, the lock let go',
        r.ok === false && r.code === 'pending' && !fs.existsSync(LOCK) && mainAlive(), JSON.stringify(r));
    unlinkQuiet(PENDING);

    /* T28: the restart cannot be recorded (its file a directory). */
    fs.mkdirSync(RESTARTS);
    n = calls().length;
    r = await refusal(req({}));
    var tmpLeft = fs.readdirSync(SHM).filter(function (f) { return /^carplay-restarts\.json\.tmp\./.test(f); });
    fs.rmdirSync(RESTARTS);
    ok('T28: the restart cannot be recorded: refused, code record, why; the lock let go, nothing left behind, carplay neither killed nor started',
        r.ok === false && r.code === 'record' && /^cannot record the restart: /.test(r.reason) && !fs.existsSync(LOCK) && tmpLeft.length === 0 && readsOnly(n) && mainAlive(),
        JSON.stringify(r) + ' ' + JSON.stringify(tmpLeft) + ' ' + JSON.stringify(systemctlCalls(n)));

    await sleep(300);
    bystander.close();
    ok('T25: a client that asked nothing got none of the refusals', !bystander.msgs.some(isReply) && bystander.msgs.some(isStatus),
        JSON.stringify(bystander.msgs.filter(isReply)));

    /* T16: taken: the lock free, an earlier boot's marker there (T9). */
    unlinkQuiet(KILLED);
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'revert', reason: 'patch removed', boot: 'boot-0' }) + '\n');
    u = unitFresh();
    var watcher = await connected();
    var watchEnd = watcher.next(isEnd);
    n = calls().length;
    t0 = Date.now();
    a = await ask(req({}));
    var t1 = Date.now();
    var wEnd = await watchEnd.catch(function () { return null; });
    watcher.close();
    ok('T16: answered restarting, to the asker', JSON.stringify(a.reply) === '{"ev":"carplay-restart-reply","ok":true,"state":"restarting"}', JSON.stringify(a.reply));
    ok('T16: then done with its time, to every client', !!a.end && JSON.stringify(Object.keys(a.end)) === '["ev","ok","state","ms"]' && a.end.ok === true &&
        a.end.state === 'done' && typeof a.end.ms === 'number' && a.end.ms >= 0 && a.end.ms <= t1 - t0 && !!wEnd && JSON.stringify(wEnd) === JSON.stringify(a.end) &&
        !watcher.msgs.some(function (m) { return isReply(m) && m.state === 'restarting'; }), JSON.stringify([a.end, wEnd]));
    var i1 = a.msgs.indexOf(a.reply), i2 = a.msgs.indexOf(a.end);
    var during = a.msgs.slice(i1, i2).filter(function (m) { return isStatus(m) && m.busy === 'carplay-restart'; })[0];
    ok('T16: while it runs: busy carplay-restart, the patch\'s own state (not busy), carplay_restart restarting', !!during && during.state === 'patched' &&
        crOf(during).state === 'restarting' && crOf(during).left === 4, JSON.stringify(a.msgs.slice(i1, i2 + 1)));
    ok('T16: the old carplay got SIGKILL, the new one runs', await Promise.race([u.cur.died, sleep(3000)]) === 'SIGKILL' && unit().pid === u.next.pid && mainAlive());
    ok('T16: the killed run recorded for boot recovery', readText(KILLED) === 'inv-' + u.cur.pid + '\n');
    var raw = calls().slice(n), seq = [];
    restartCalls(raw.filter(function (l) { return !/^capture /.test(l); })).forEach(function (l) {
        if (seq.length && seq[seq.length - 1] === l && /^is-active /.test(l)) return;
        if (/ -p DropInPaths$/.test(l) && seq.indexOf(l) >= 0) return;
        seq.push(l);
    });
    ok('T16: systemctl as an apply\'s restart: the drop-in, the run, start, is-active; never restart or stop', JSON.stringify(seq) === JSON.stringify([
        'show carplay.service -p DropInPaths', 'show carplay.service -p MainPID -p InvocationID -p ExecMainStartTimestampMonotonic', 'start carplay.service',
        'is-active carplay.service']) && !raw.some(function (l) { return /^(restart|stop|try-restart|reload-or-restart|kill) /.test(l); }), JSON.stringify(raw));
    var iFollow = -1;
    raw.some(function (l, k) { if (/^capture follow carplay /.test(l)) { iFollow = k; return true; } return false; });
    ok('T16: carplay\'s DLT follow asked for before the kill', iFollow >= 0 &&
        raw.indexOf('show carplay.service -p MainPID -p InvocationID -p ExecMainStartTimestampMonotonic') > iFollow, JSON.stringify(raw));
    ok('T16: logged: who asked and what it said, then the end', logLines(/carplay restart: asked by cat-clusters \(lever P, 0 km\/h, call unknown\)$/).length === 1 &&
        logLines(/carplay restart done in \d+ ms \(MainPID \d+\); next possible in 1[12]\d s, 4 left this boot$/).length === 1, patchdLog);
    st = await firstStatus();
    var cr = crOf(st);
    ok('T16: after: not busy, done, 4 left, possibleAt in 120 s, at when it was taken', st.busy === null && st.state === 'patched' && cr.possible === true &&
        cr.state === 'done' && cr.left === 4 && within(cr.possibleAt, Date.now() + 120000, 3000) && cr.at >= t0 && cr.at <= t1 && !('code' in cr) && !('reason' in cr),
        JSON.stringify(cr));
    var rec = readJson(RESTARTS);
    ok('T16: recorded: this boot, one restart, done, 0644', !!rec && rec.boot === 'boot-1' && rec.mono.length === 1 && rec.wall.length === 1 && rec.last.state === 'done' &&
        (fs.statSync(RESTARTS).mode & 0o777) === 0o644, JSON.stringify(rec));
    ok('T16: the remount lock let go', !fs.existsSync(LOCK));
    ok('T9: and the request taken, the earlier boot\'s marker removed', !fs.existsSync(PENDING));
    /* T24: the old app reads that status as before. */
    ok('T24: the status while it runs: state, busy, restart and aa as in 0.16.10, no field but carplay_restart added', !!during &&
        ['original', 'patched', 'unknown', 'error'].indexOf(during.state) >= 0 && typeof during.busy === 'string' &&
        Object.keys(during.restart).every(function (k) { return RESTART_KEYS.indexOf(k) >= 0; }) && during.restart.state === 'idle' &&
        Object.keys(during.aa).every(function (k) { return AA_KEYS.indexOf(k) >= 0; }) &&
        Object.keys(during).every(function (k) { return KEYS_0_16.indexOf(k) >= 0 || KEYS_0_16_SOME.indexOf(k) >= 0 || k === 'carplay_restart'; }) &&
        KEYS_0_16.every(function (k) { return k in during; }), JSON.stringify(during));

    /* T17: again at once. */
    u = unitFresh();
    n = calls().length;
    r = await refusal(req({}));
    var m17 = /^restarted (\d+) s ago; possible again in (\d+) s$/.exec(r.reason || '');
    ok('T17: again at once: refused, code limit, how long ago and how long to wait, possibleAt', r.ok === false && r.code === 'limit' && !!m17 &&
        Number(m17[1]) <= 15 && Number(m17[2]) >= 105 && Number(m17[2]) <= 120 && within(r.possibleAt, cr.possibleAt, 3000) &&
        JSON.stringify(Object.keys(r)) === '["ev","ok","code","reason","possibleAt"]', JSON.stringify(r));
    ok('T17: carplay neither killed nor started', quiet(n) && mainAlive());

    /* T19: across patchd's restart, and in another boot. */
    await stopPatchd();
    await startPatchd();
    st = await firstStatus();
    ok('T19: patchd restarted: 4 left, the same possibleAt, done', crOf(st).left === 4 && within(crOf(st).possibleAt, cr.possibleAt, 3000) &&
        crOf(st).state === 'done' && crOf(st).at === cr.at && logLines(/carplay restart: 1 this boot so far, 4 left$/).length === 1,
        JSON.stringify(st.carplay_restart));
    r = await refusal(req({}));
    ok('T19: and the spacing holds', r.code === 'limit', JSON.stringify(r));
    fs.writeFileSync(BOOT_ID, 'boot-2\n');
    st = await firstStatus();
    ok('T19: another boot: 5 left, idle, no possibleAt', JSON.stringify(without(crOf(st), 'possible')) === '{"state":"idle","left":5}',
        JSON.stringify(st.carplay_restart));

    /* T6: lever and call null (the asker cannot tell), by not an id. */
    u = unitFresh();
    a = await ask(req({ lever: null, call: null, by: 'Not An Id!' }));
    ok('T6: lever null, call null: taken, done', a.reply.ok === true && !!a.end && a.end.ok === true && a.end.state === 'done', JSON.stringify([a.reply, a.end]));
    ok('T6: logged as lever unknown, call unknown, asked by other', logLines(/carplay restart: asked by other \(lever unknown, 0 km\/h, call unknown\)$/).length === 1,
        patchdLog);

    /* T7, T21, T18: 300 ms apart, in boot 3. */
    await stopPatchd();
    fs.writeFileSync(BOOT_ID, 'boot-3\n');
    await startPatchd({ WOC_CARPLAY_RESTART_SPACING_MS: '300' });
    u = unitFresh();
    n = calls().length;
    c = await connected();
    var endP = c.next(isEnd);
    c.send(JSON.stringify(req({})) + '\n' + JSON.stringify(req({})) + '\n');
    var end7 = await endP;
    await c.next(function (m) { return isStatus(m) && m.busy === null; }).catch(function () {});
    c.close();
    var replies = c.msgs.filter(isReply);
    ok('T7: two requests in one write: one taken and done, the other refused, code busy', replies.length === 3 &&
        replies.filter(function (x) { return x.ok === true && x.state === 'restarting'; }).length === 1 &&
        replies.filter(function (x) { return x.ok === false && x.code === 'busy' && x.reason === 'another operation is running'; }).length === 1 &&
        end7.state === 'done', JSON.stringify(replies));
    ok('T7: carplay started once', calls().slice(n).filter(function (l) { return l === 'start carplay.service'; }).length === 1, JSON.stringify(calls().slice(n)));

    await sleep(400);
    u = unitFresh({ stock: true });
    a = await ask(req({ call: 0 }));
    ok('T21: carplay up without the plan: taken, then failed, code stock, why', a.reply.ok === true && !!a.end && a.end.ok === false && a.end.state === 'failed' &&
        a.end.code === 'stock' && /^carplay restarted but runs stock bytes at the edit sites; see .*carplay\.result$/.test(a.end.reason) &&
        JSON.stringify(Object.keys(a.end)) === '["ev","ok","state","code","reason"]', JSON.stringify(a.end));
    st = await firstStatus();
    ok('T21: status: failed, code stock, why', st.busy === null && crOf(st).state === 'failed' && crOf(st).code === 'stock' &&
        !!a.end && crOf(st).reason === a.end.reason, JSON.stringify(st.carplay_restart));
    ok('T21: logged: call no', logLines(/carplay restart: asked by cat-clusters \(lever P, 0 km\/h, call no\)$/).length === 1);

    var more = [];
    for (var k = 0; k < 3; k++) {
        await sleep(400);
        u = unitFresh();
        more.push(await ask(req({})));
    }
    await sleep(400);
    u = unitFresh();
    n = calls().length;
    r = await refusal(req({}));
    ok('T18: five restarts in a boot, 300 ms apart', more.every(function (x) { return x.reply.ok === true && !!x.end && x.end.state === 'done'; }),
        JSON.stringify(more.map(function (x) { return [x.reply, x.end]; })));
    ok('T18: the sixth refused, code boot-limit, why', r.ok === false && r.code === 'boot-limit' &&
        r.reason === 'already 5 CarPlay restarts this boot; more only after a head-unit restart (switched off, the car only puts it to sleep)' && quiet(n) && mainAlive(),
        JSON.stringify(r));
    st = await firstStatus();
    ok('T18: status: none left', crOf(st).left === 0 && !('possibleAt' in crOf(st)), JSON.stringify(st.carplay_restart));

    /* T20: systemctl start fails, in boot 4. */
    await stopPatchd();
    fs.writeFileSync(BOOT_ID, 'boot-4\n');
    await startPatchd();
    u = unitFresh({ startfail: true });
    a = await ask(req({}));
    ok('T20: the start fails: taken, then failed, code error, why', a.reply.ok === true && !!a.end && a.end.ok === false && a.end.state === 'failed' &&
        a.end.code === 'error' && /^carplay restart: systemctl start failed: /.test(a.end.reason), JSON.stringify(a.end));
    ok('T20: the old carplay got SIGKILL', await Promise.race([u.cur.died, sleep(3000)]) === 'SIGKILL');
    ok('T20: the remount lock let go', !fs.existsSync(LOCK));
    st = await firstStatus();
    ok('T20: status: not busy, failed, code error, counted', st.busy === null && crOf(st).state === 'failed' && crOf(st).code === 'error' &&
        crOf(st).left === 4 && crOf(st).possibleAt > Date.now(), JSON.stringify(st));
    u = unitFresh();
    n = calls().length;
    r = await refusal(req({}));
    ok('T20: it counts: the next refused, code limit', r.ok === false && r.code === 'limit' && quiet(n) && mainAlive(), JSON.stringify(r));

    /* T22: SIGTERM while it runs (the capture service mute: the restart
     * waits for it), in boot 5. */
    fs.writeFileSync(BOOT_ID, 'boot-5\n');
    u = unitFresh();
    capture.mute = true;
    c = await connected();
    replyP = c.next(isReply);
    endP = c.next(isEnd);
    c.send(req({}));
    r = await replyP;
    var term = Date.now();
    patchd.kill('SIGTERM');
    /* T30: another request while patchd stops (and the restart runs) */
    await sleep(200);
    var r30P = c.next(function (m) { return isReply(m) && m.ok === false; }, 5000).catch(function () { return null; });
    c.send(req({}));
    var r30 = await r30P;
    var end22 = await endP.catch(function () { return null; });
    var endAt = Date.now();
    var ex = await Promise.race([patchd.exited, sleep(10000).then(function () { return null; })]);
    capture.mute = false;
    c.close();
    ok('T22: SIGTERM while CarPlay restarts: the restart goes on to its end, sent, then patchd exits', r.ok === true && !!end22 && end22.state === 'done' &&
        endAt - term >= 1000 && !!ex && ex.code === 0, JSON.stringify([r, end22, ex, endAt - term]));
    ok('T30: a request while patchd stops: refused, code busy, patchd is stopping', !!r30 && r30.code === 'busy' && r30.reason === 'patchd is stopping', JSON.stringify(r30));

    await more30();
}

/* A PID that answers signal 0 though it ended (a zombie: its parent, a
 * shell turned into sleep, never reaps it), as a process SIGKILL does not
 * end at once (in the kernel, reaped late) does. {pid, parent}. */
var zombieParents = [];
function zombie() {
    return new Promise(function (resolve, reject) {
        var p = cp.spawn('/bin/sh', ['-c', 'sleep 0 & echo $!; exec sleep 120'], { stdio: ['ignore', 'pipe', 'ignore'] });
        zombieParents.push(p);
        p.on('error', reject);
        p.stdout.once('data', function (d) { setTimeout(function () { resolve({ parent: p, pid: parseInt(String(d), 10) }); }, 300); });
    });
}
function present(pid) { try { process.kill(pid, 0); return true; } catch (e) { return e.code !== 'ESRCH'; } }
function dropinReads(list) { return list.filter(function (l) { return / -p DropInPaths$/.test(l); }).length; }

/* The cases that end or restart patchd, each in a boot of its own. */
async function more30() {
    var r, a, st, u, n, c, ex, at, replyP;
    async function exitedWithin(ms) {
        var e = await Promise.race([patchd.exited, sleep(ms).then(function () { return null; })]);
        if (!e) { patchd.kill('SIGKILL'); await patchd.exited; }
        return e;
    }

    /* T29: SIGTERM while the remount lock is waited for, in boot 6: the
     * lock kept (refused lock), or let go meanwhile (refused under it). */
    fs.writeFileSync(BOOT_ID, 'boot-6\n');
    await startPatchd();
    u = unitFresh();
    fs.writeFileSync(LOCK, process.pid + ' ' + new Date().toISOString() + '\n');
    n = calls().length;
    c = await connected();
    replyP = c.next(isReply);
    c.send(req({}));
    await sleep(600);
    patchd.kill('SIGTERM');
    r = await replyP;
    at = Date.now();
    ex = await exitedWithin(2000);
    c.close();
    ok('T29: SIGTERM while the lock is waited for, the lock kept: refused, code lock, then patchd exits at once, 0', r.ok === false && r.code === 'lock' &&
        !!ex && ex.code === 0 && Date.now() - at < 2000 && readsOnly(n) && mainAlive() && fs.existsSync(LOCK), JSON.stringify([r, ex, Date.now() - at]));
    await startPatchd();
    u = unitFresh();
    n = calls().length;
    c = await connected();
    replyP = c.next(isReply);
    c.send(req({}));
    await sleep(600);
    patchd.kill('SIGTERM');
    await sleep(200);
    unlinkQuiet(LOCK);
    r = await replyP;
    ex = await exitedWithin(2000);
    c.close();
    ok('T29: SIGTERM while the lock is waited for, then the lock free: refused under it, code busy, patchd is stopping; carplay neither killed nor started; exits 0',
        r.ok === false && r.code === 'busy' && r.reason === 'patchd is stopping' && readsOnly(n) && mainAlive() && !fs.existsSync(LOCK) && !!ex && ex.code === 0,
        JSON.stringify([r, ex, systemctlCalls(n)]));

    /* T32: the killed carplay still there after the wait (a zombie), in boot 7. */
    fs.writeFileSync(BOOT_ID, 'boot-7\n');
    await startPatchd({ WOC_CARPLAY_RESTART_SPACING_MS: '300' });
    var z = await zombie(), nxt = dummyCarplay();
    setUnit({ pid: z.pid, next: nxt.pid, state: 'active', dropin: true, startfail: false, stock: false });
    carplayProc.start(PROC, z.pid, TGT, RUN);
    unlinkQuiet(KILLED);
    n = calls().length;
    a = await ask(req({}));
    ok('T32: a killed carplay still there after the wait: taken, then failed, code error, why; nothing started', present(z.pid) && a.reply.ok === true && !!a.end &&
        a.end.state === 'failed' && a.end.code === 'error' &&
        a.end.reason === 'carplay restart: PID ' + z.pid + ' still present after SIGKILL; not started (boot recovery starts carplay once it is gone)' &&
        calls().slice(n).indexOf('start carplay.service') < 0 && alive(nxt), JSON.stringify([a.end, systemctlCalls(n)]));
    ok('T32: its run no longer recorded as patchd\'s kill: its end, when it comes, is boot recovery\'s to start carplay after', !fs.existsSync(KILLED), readText(KILLED));
    st = await firstStatus();
    ok('T32: the lock let go, not busy, failed, code error', !fs.existsSync(LOCK) && st.busy === null && crOf(st).state === 'failed' && crOf(st).code === 'error',
        JSON.stringify(st.carplay_restart));
    z.parent.kill('SIGKILL');
    for (var w = 0; w < 100 && present(z.pid); w++) await sleep(30);
    setUnit({ pid: 0, next: 0, state: 'inactive' });
    carplayProc.stop(PROC);
    await sleep(400);
    n = calls().length;
    r = await refusal(req({}));
    ok('T32: then nothing runs: refused, code not-patched, carplay does not run at all; nothing killed or started', r.ok === false && r.code === 'not-patched' &&
        r.reason === 'carplay does not run at all (no main PID): nothing to restart' && readsOnly(n), JSON.stringify(r));
    nxt.kill('SIGKILL');
    await stopPatchd();

    /* T33: the last one this boot (MAX 1), in boot 8. */
    fs.writeFileSync(BOOT_ID, 'boot-8\n');
    await startPatchd({ WOC_CARPLAY_RESTART_MAX: '1' });
    u = unitFresh();
    a = await ask(req({}));
    u = unitFresh();
    n = calls().length;
    r = await refusal(req({}));
    st = await firstStatus();
    ok('T33: the last one taken: done, logged none left', !!a.end && a.end.state === 'done' &&
        logLines(/carplay restart done in \d+ ms \(MainPID \d+\); none left this boot$/).length === 1, patchdLog);
    ok('T33: at once after: refused, code boot-limit (not limit), no possibleAt; carplay neither killed nor started', r.ok === false && r.code === 'boot-limit' &&
        !('possibleAt' in r) && quiet(n) && mainAlive(), JSON.stringify(r));
    ok('T33: status: done, none left, no possibleAt', crOf(st).state === 'done' && crOf(st).left === 0 && !('possibleAt' in crOf(st)), JSON.stringify(st.carplay_restart));
    await stopPatchd();

    /* T34: a restart a minute before the head unit slept 10 h (the monotonic
     * clock stood still), in boot 9; the boot's clock from a file. */
    fs.writeFileSync(BOOT_ID, 'boot-9\n');
    var UPTIME = path.join(dir, 'uptime'), UP = 40000000, SLEPT = 10 * 3600 * 1000;
    fs.writeFileSync(UPTIME, (UP / 1000).toFixed(2) + ' 12345.67\n');
    var hr = process.hrtime(), mono = hr[0] * 1000 + Math.floor(hr[1] / 1e6);
    fs.writeFileSync(RESTARTS, JSON.stringify({ boot: 'boot-9', mono: [mono - 60000], up: [UP - 60000 - SLEPT], wall: [Date.now() - 60000 - SLEPT],
        last: { state: 'done', wall: Date.now() - 60000 - SLEPT } }) + '\n');
    await startPatchd({ WOC_PROC_UPTIME: UPTIME });
    st = await firstStatus();
    ok('T34: a restart before a 10 h sleep, 1 min ago by the monotonic clock: as old as the boot\'s clock says, no possibleAt, 4 left',
        crOf(st).state === 'done' && crOf(st).left === 4 && !('possibleAt' in crOf(st)), JSON.stringify(st.carplay_restart));
    u = unitFresh();
    a = await ask(req({}));
    var rec34 = readJson(RESTARTS);
    ok('T34: taken, recorded with the boot\'s clock', a.reply.ok === true && !!a.end && a.end.state === 'done' && !!rec34 && Array.isArray(rec34.up) &&
        rec34.up.length === 2 && rec34.up[1] === UP, JSON.stringify([a.reply, a.end, rec34]));
    u = unitFresh();
    n = calls().length;
    r = await refusal(req({}));
    ok('T34: the spacing holds after it, by the monotonic clock where the other stands still', r.ok === false && r.code === 'limit' && quiet(n), JSON.stringify(r));
    await stopPatchd();

    /* T35: systemctl fails at the read after the start, in boot 10 (asked
     * again 2.5 s on, not sooner). */
    fs.writeFileSync(BOOT_ID, 'boot-10\n');
    u = unitFresh({ dropinfail: true });
    n = calls().length;
    await startPatchd({ WOC_CARPLAY_DROPIN_RETRY_MS: '2500' });
    var held = await connected();
    await sleep(2600);
    st = await firstStatus();
    await sleep(300);
    ok('T35: systemctl failed at the read after the start: possible null (not known), not false; a status within 2.5 s of it does not ask again',
        dropinReads(calls().slice(n)) === 1 && crOf(st).possible === null && !('blocked' in crOf(st)), JSON.stringify(st.carplay_restart) + ' ' + JSON.stringify(systemctlCalls(n)));
    setUnit({ dropinfail: false });
    function heldTrue(m) { return isStatus(m) && crOf(m).possible === true; }
    var heldAfter = held.msgs.filter(heldTrue)[0] || await held.next(heldTrue, 4000).catch(function () { return null; });
    held.close();
    ok('T35: asked again, and a client that asked nothing gets possible true', !!heldAfter && held.msgs.filter(isStatus).length >= 2, JSON.stringify(held.msgs.filter(isStatus).map(crOf)));
    await stopPatchd();

    /* T36: recmgr's list read as written after the boot at the read after
     * the start (the car's clock not set yet), in boot 11. */
    fs.writeFileSync(BOOT_ID, 'boot-11\n');
    u = unitFresh();
    fs.utimesSync(RECMGR, Date.now() / 1000, Date.now() / 1000);
    n = calls().length;
    await startPatchd({ WOC_CARPLAY_DROPIN_RETRY_MS: '2500' });
    var held2 = await connected();
    await sleep(2600);
    st = await firstStatus();
    ok('T36: the list read as written after the boot: possible false, systemd not asked', crOf(st).possible === false && dropinReads(calls().slice(n)) === 0,
        JSON.stringify(st.carplay_restart));
    fs.utimesSync(RECMGR, BOOT_S - 3600, BOOT_S - 3600);
    await sleep(2200);
    n = calls().length;
    st = await firstStatus();
    function held2True(m) { return isStatus(m) && crOf(m).possible === true; }
    var held2After = held2.msgs.filter(held2True)[0] || await held2.next(held2True, 4000).catch(function () { return null; });
    held2.close();
    ok('T36: once the list reads as loaded, a status asks systemd (without waiting: null), and every client gets possible true; systemd asked once',
        crOf(st).possible === null && !!held2After && dropinReads(calls().slice(n)) === 1, JSON.stringify([st.carplay_restart, systemctlCalls(n)]));
    await stopPatchd();

    /* T31: while the head unit restarts (NSM took it), in boot 12. */
    fs.writeFileSync(BOOT_ID, 'boot-12\n');
    var NSM = path.join(BIN, 'nsm-stays');
    fs.writeFileSync(NSM, '#!/bin/sh\nexit 0\n');
    fs.chmodSync(NSM, 0o755);
    await startPatchd({ WOC_REBOOT_CMD: NSM + ' --requestRestart 7 --normal' });
    u = unitFresh();
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply', reason: 'patch armed in memory; takes effect at the next head-unit start', boot: 'boot-12' }) + '\n');
    c = await connected();
    var rbP = c.next(function (m) { return m.ev === 'reboot-reply'; });
    c.send({ cmd: 'reboot' });
    var rb = await rbP;
    c.close();
    n = calls().length;
    r = await refusal(req({}));
    ok('T31: while the head unit restarts: refused, code busy, a head-unit restart is in progress; carplay neither killed nor started', rb.ok === true &&
        r.ok === false && r.code === 'busy' && r.reason === 'a head-unit restart is in progress' && quiet(n) && mainAlive(), JSON.stringify([rb, r]));
    unlinkQuiet(PENDING);
    await stopPatchd();

    /* T37: a restart that came back without the plan leaves it armed for
     * carplay's next start, pending with no marker: the head-unit restart
     * the status asks for is taken (boot 13). */
    fs.writeFileSync(BOOT_ID, 'boot-13\n');
    unlinkQuiet(path.join(STATE, 'reboots.json'));   /* T31's restart, 10 min spacing */
    await startPatchd({ WOC_REBOOT_CMD: NSM + ' --requestRestart 7 --normal' });
    u = unitFresh({ stock: true });
    a = await ask(req({}));
    st = await firstStatus();
    c = await connected();
    rbP = c.next(function (m) { return m.ev === 'reboot-reply'; });
    c.send({ cmd: 'reboot' });
    rb = await rbP;
    c.close();
    ok('T37: back without the plan: pending with no marker, the head-unit restart taken', !!a.end && a.end.code === 'stock' &&
        !fs.existsSync(PENDING) && st.pending === 'apply' && st.carplay === 'deferred' && rb.ok === true, JSON.stringify([a.end, st.pending, st.carplay, rb]));
    await stopPatchd();

    /* T38: SIGTERM while such a reboot's state is read (boot 14): it is
     * answered (patchd is stopping), nothing restarted, then patchd exits. */
    fs.writeFileSync(BOOT_ID, 'boot-14\n');
    unlinkQuiet(path.join(STATE, 'reboots.json'));
    await startPatchd({ WOC_REBOOT_CMD: NSM + ' --requestRestart 7 --normal' });
    u = unitFresh({ stock: true });
    a = await ask(req({}));
    c = await connected();
    rbP = c.next(function (m) { return m.ev === 'reboot-reply'; }, 5000).catch(function () { return null; });
    n = logLines(/restart requested: head-unit restart/).length;
    c.send({ cmd: 'reboot' });
    patchd.kill('SIGTERM');
    rb = await rbP;
    var ex38 = await Promise.race([patchd.exited, sleep(5000).then(function () { return null; })]);
    c.close();
    ok('T38: SIGTERM while the reboot\'s state is read: answered, patchd is stopping; no head-unit restart; patchd exits', !!a.end && a.end.code === 'stock' &&
        !!rb && rb.ok === false && rb.reason === 'patchd is stopping' && logLines(/restart requested: head-unit restart/).length === n &&
        !!ex38 && ex38.code === 0, JSON.stringify([rb, ex38, n]));
    await stopPatchd();
}

main().catch(function (e) { ok('no exception', false, e.stack); }).then(async function () {
    if (patchd && patchd.exitCode === null && patchd.signalCode === null) await stopPatchd();
    zombieParents.forEach(function (p) { try { p.kill('SIGKILL'); } catch (e) {} });
    process.stdout.write(fails ? fails + ' FAILED\n' : 'all passed\n');
    process.exit(fails ? 1 : 0);
});
