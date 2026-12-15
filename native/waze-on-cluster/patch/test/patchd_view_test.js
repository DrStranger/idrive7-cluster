#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* CarPlay's views (PATCH.md "Views") through patchd, on a synthetic carplay
 * build (synthetic_carplay.js), as patchd_patch_test.js runs patchd: a fake
 * systemctl, mount, recmgr list and /proc (carplay_proc.js), a dummy
 * process standing in for carplay, and a fake DLT capture service.
 *
 * Every status says the view saved ("map" before any is chosen) and
 * view_applied (the view of the plan the running carplay runs, null
 * without one). An apply without a view plans the saved one (map: the
 * arguments releases before the views planned with); one with a view saves
 * it, logs it and plans it: wide the full page's safe area, classic the URL
 * edits left stock and that safe area, each read back as up to date (safe
 * null, mapurl not outdated). A view that is none of the three is refused
 * with a reason, and so is a change within the spacing, each changing
 * nothing; the same view again is no change. The view survives patchd's
 * restart (its file, or without it the plan record's arguments) and an
 * install (activate) plans it. A plan of another view than the saved one
 * carries its safe area (the app offers Update); an earlier release's patch
 * that no view plans reads the same whatever the view. The DLT follow of
 * carplay's app is asked for before patchd kills carplay and again under a
 * new key once it is up; a capture service that does not answer holds the
 * restart up only for its timeout; a change that waits for the next
 * head-unit start asks for none.
 *
 *   node patchd_view_test.js
 */
'use strict';

require('./head_unit_env.js');   /* a HIGH head unit, coded KI_KOMBI_VARIANT 7, for every patcher and patchd this runs */
var carplayProc = require('./carplay_proc.js');
var synthetic = require('./synthetic_carplay.js');
var earlier = require('./earlier_patcher.js');
var safeArea = require('../safe_area.js');

var fs = require('fs');
var net = require('net');
var path = require('path');
var tmp = require('./tmp.js');
var cp = require('child_process');

var PATCHD = path.join(__dirname, '..', 'patchd.js');
var PATCHER = path.join(__dirname, '..', 'carplay_patch.js');
var SPACING_MS = 1500;
var KEEP_MS = 3000;         /* how long the follow asked for ahead of a restart is kept with no session */
var WIDE_SAFE = safeArea.defaultSafeKey('1088x480', false), MAP_SAFE = safeArea.defaultSafeKey('1088x480', true);

var fails = 0;
function ok(name, cond, detail) {
    process.stdout.write((cond ? 'ok   ' : 'FAIL ') + name + (detail !== undefined && !cond ? '  — ' + detail : '') + '\n');
    if (!cond) fails++;
}
function sleep(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

var dir = tmp.dir();
var SRCBUF = synthetic.build({}).buf;
var TGT = path.join(dir, 'carplay');
fs.writeFileSync(TGT, SRCBUF);
var DROPIN = path.join(dir, 'carplay.service.d', '50-waze-on-cluster.conf');
var SYSTEMD = path.join(dir, 'systemd.json');
var CALLS = path.join(dir, 'calls');            /* systemctl's calls and the capture service's follows, in order */
var MOUNTS = path.join(dir, 'mounts');
var RECMGR = path.join(dir, 'recmgr-restartlist.conf');
var PROC_STAT = path.join(dir, 'stat');
var STATE = path.join(dir, 'var');
var RUN = path.join(dir, 'run');
var LIB = path.join(dir, 'libwocpatch.so');
var PASSWD = path.join(dir, 'passwd');
var VIEW_FILE = path.join(STATE, 'carplay-view');
var RECORD = path.join(STATE, 'inmem-carplay.json');
var PROC = path.join(dir, 'proc');
var BIN = path.join(dir, 'bin');
var SOCK = path.join(dir, 'sock', 'patch.sock');
var CAPTURE_SOCK = path.join(dir, 'capture.sock');
var BOOT_S = Math.floor(Date.now() / 1000) - 60;
fs.writeFileSync(PROC_STAT, 'cpu  1 2 3\nbtime ' + BOOT_S + '\n');
fs.writeFileSync(LIB, 'a stand-in for libwocpatch.so\n');
fs.writeFileSync(PASSWD, 'root:x:0:0::/:/bin/sh\ncia_13002:x:13002:13002::/:/bin/false\n');
fs.writeFileSync(MOUNTS, '/dev/root / ext4 ro 0 0\n');
fs.writeFileSync(CALLS, '');
fs.mkdirSync(PROC);
fs.mkdirSync(BIN);
['projection-proc', 'projection-sys'].forEach(function (n) { fs.mkdirSync(path.join(dir, n)); });
fs.writeFileSync(RECMGR, '[Whitelist]\nHBAdasMgu\ncarplay\n[WhitelistExitSuccess]\nHBAdasMgu\ncarplay\n');
fs.utimesSync(RECMGR, BOOT_S - 3600, BOOT_S - 3600);

/* systemctl as patchd_patch_test.js's: a start runs carplay from the file
 * on disk, armed when this boot's env file is there. */
var HELPER = path.join(__dirname, 'carplay_proc.js');
fs.writeFileSync(path.join(BIN, 'systemctl'), '#!' + process.execPath + '\n' + [
    "var fs = require('fs');",
    "var P = " + JSON.stringify(PROC) + ", T = " + JSON.stringify(TGT) + ", RUN = " + JSON.stringify(RUN) + ";",
    "var proc = require(" + JSON.stringify(HELPER) + ");",
    "var ST = " + JSON.stringify(SYSTEMD) + ";",
    "var st = JSON.parse(fs.readFileSync(ST, 'utf8'));",
    "var a = process.argv.slice(2);",
    "fs.appendFileSync(" + JSON.stringify(CALLS) + ", a.join(' ') + '\\n');",
    "if (a[0] === 'show' && a.indexOf('DropInPaths') >= 0) process.stdout.write('DropInPaths=' + (st.dropin === false ? '' : " + JSON.stringify(DROPIN) + ") + '\\n');",
    "else if (a[0] === 'show' && (a.indexOf('Environment') >= 0 || a.indexOf('User') >= 0)) {",
    "    if (a.indexOf('Environment') >= 0) process.stdout.write('Environment=LD_PRELOAD=/usr/lib/libschedconfig.so.1\\n');",
    "    if (a.indexOf('User') >= 0) process.stdout.write('User=cia_13002\\n');",
    "}",
    "else if (a[0] === 'show') process.stdout.write('MainPID=' + st.pid + '\\nInvocationID=inv-' + st.pid + '\\nExecMainStartTimestampMonotonic=5\\n');",
    "else if (a[0] === 'start') { st.state = 'active'; fs.writeFileSync(ST, JSON.stringify(st)); proc.start(P, st.pid, T, RUN); }",
    "else if (a[0] === 'is-active') { process.stdout.write(st.state + '\\n'); process.exit(st.state === 'active' ? 0 : 3); }",
].join('\n') + '\n');
fs.chmodSync(path.join(BIN, 'systemctl'), 0o755);
fs.writeFileSync(path.join(BIN, 'journalctl'), '#!/bin/sh\nexit 0\n');
fs.chmodSync(path.join(BIN, 'journalctl'), 0o755);
var MOUNT = path.join(BIN, 'mount');
fs.writeFileSync(MOUNT, '#!/bin/sh\nexit 0\n');
fs.chmodSync(MOUNT, 0o755);

function dummyCarplay() {
    var c = cp.spawn(process.execPath, ['-e', 'setInterval(function () {}, 1e6)'], { stdio: 'ignore' });
    c.died = new Promise(function (r) { c.on('exit', function (code, signal) { r(signal || code); }); });
    return c;
}
function setUnit(pid, dropin) { fs.writeFileSync(SYSTEMD, JSON.stringify({ pid: pid, state: 'active', dropin: dropin !== false })); }
function calls() { return fs.readFileSync(CALLS, 'utf8').split('\n').filter(Boolean); }
function record() { try { return JSON.parse(fs.readFileSync(RECORD, 'utf8')); } catch (e) { return null; } }
function planLines() { try { return fs.readFileSync(path.join(STATE, 'inmem-carplay.plan'), 'utf8').split('\n'); } catch (e) { return []; } }
function overlayOf() {
    return cp.spawnSync(process.execPath, [PATCHER, 'overlay', '--target', TGT, '--plan', path.join(STATE, 'inmem-carplay.plan')], { encoding: 'utf8' }).stdout || '';
}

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
    WOC_BOOT_ID: path.join(dir, 'no-boot-id'),
    WOC_CAPTURE_SOCK: CAPTURE_SOCK,
    WOC_DLT_RECEIVE: path.join(dir, 'no-dlt-receive'),
    WOC_DLT_RETRY_MS: '600000',
    WOC_STATE_DIR: STATE,
    WOC_PRELOAD_DIR: RUN,
    WOC_PRELOAD_LIB: LIB,
    WOC_PASSWD: PASSWD,
    WOC_REMOUNT_LOCK: path.join(dir, 'sock', 'remount.lock'),
    WOC_PROC: PROC,
    WOC_PROJECTION_PROC: path.join(dir, 'projection-proc'),
    WOC_PROJECTION_SYS: path.join(dir, 'projection-sys'),
    WOC_VIEW_SPACING_MS: String(SPACING_MS),
    WOC_FOLLOW_AFTER_START_MS: '100',
    WOC_FOLLOW_MS: '300',
    WOC_FOLLOW_AHEAD_KEEP_MS: String(KEEP_MS),
    WOC_AAPD: path.join(dir, 'no-aapd'),
});

var patchd = null, patchdLog = '';
async function startPatchd() {
    patchdLog = '';
    patchd = cp.spawn(process.execPath, [PATCHD], { env: ENV, stdio: ['ignore', 'pipe', 'inherit'] });
    patchd.stdout.on('data', function (d) { patchdLog += d; });
    for (var i = 0; i < 400 && patchdLog.indexOf('patchd listening on') < 0; i++) await sleep(25);
}
async function stopPatchd() {
    var p = patchd;
    var gone = new Promise(function (r) { p.on('exit', r); });
    p.kill('SIGTERM');
    await Promise.race([gone, sleep(5000)]);
    if (p.exitCode === null && p.signalCode === null) p.kill('SIGKILL');
}

/* Connect, wait for the status patchd sends on connect, optionally send cmd,
 * and resolve to the first message done(msg) accepts (status or refused). */
function session(cmd, done) {
    return new Promise(function (resolve, reject) {
        var c = net.connect(SOCK), buf = '', sent = !cmd;
        var timer = setTimeout(function () { c.destroy(); reject(new Error('timed out waiting on ' + JSON.stringify(cmd))); }, 30000);
        c.setEncoding('utf8');
        c.on('error', reject);
        c.on('data', function (d) {
            buf += d;
            var i;
            while ((i = buf.indexOf('\n')) >= 0) {
                var m = JSON.parse(buf.slice(0, i));
                buf = buf.slice(i + 1);
                if (m.ev !== 'status' && m.ev !== 'refused') continue;
                if (!sent) { sent = true; c.write(JSON.stringify(cmd) + '\n'); continue; }
                if (done(m)) { clearTimeout(timer); c.destroy(); resolve(m); return; }
            }
        });
    });
}
function status() { return session({ cmd: 'status' }, function (m) { return m.ev === 'status' && m.state !== 'busy'; }); }
/* The status patchd sends a client that connects (its cached state, when
 * nothing it watches changed). */
function firstStatus() { return session(null, function (m) { return m.ev === 'status'; }); }
function op(cmd) { return session(cmd, function (m) { return m.ev === 'refused' || m.state === 'error' || m.carplay === 'restarted' || m.carplay === 'deferred'; }); }
/* A command whose apply needs no restart: its first status once done, or its refusal. */
function settled(cmd) { return session(cmd, function (m) { return m.ev === 'refused' || (m.state !== 'busy' && !/^applying/.test(m.reason || '')); }); }
function logLines(re) { return patchdLog.split('\n').filter(function (l) { return re.test(l); }); }

/* The sessions of the follows asked for in CALLS from line `from`. */
function followsFrom(from) {
    return calls().slice(from).map(function (l, i) { return { i: from + i, l: l }; }).filter(function (x) { return /^capture follow carplay /.test(x.l); });
}

async function main() {
    setUnit(0);
    await startPatchd();
    var r, rc, n, dummy, t0;

    r = await status();
    ok('status: a pristine carplay, view map (none chosen), view_applied null, both there', r.state === 'original' && r.view === 'map' &&
        'view_applied' in r && r.view_applied === null, JSON.stringify(r));

    /* An earlier release's patch in the file, which no view plans (the
     * ShowUI URL with ETA): read as before the views whatever the view, its
     * safe area and URLs outdated. */
    var ea = earlier.run(['apply', '--target', TGT, '--panel', 'high', '--unproven', '--yes']);
    var asMap = await status();
    fs.mkdirSync(STATE, { recursive: true });
    fs.writeFileSync(VIEW_FILE, 'wide\n');
    var asWide = await status();
    fs.writeFileSync(VIEW_FILE, 'classic\n');
    var asClassic = await status();
    ok('an earlier release\'s patch no view plans: patched, outdated, the same for every view', ea.code === 0 && asMap.state === 'patched' &&
        asMap.mapurl === 'outdated' && asMap.safe === WIDE_SAFE && [asWide, asClassic].every(function (s) {
            return s.state === asMap.state && s.safe === asMap.safe && s.mapurl === asMap.mapurl && s.res === asMap.res;
        }) && asWide.view === 'wide' && asClassic.view === 'classic' && asClassic.view_applied === null, JSON.stringify([ea.out, asMap, asWide, asClassic]));
    fs.unlinkSync(VIEW_FILE);
    fs.writeFileSync(TGT, SRCBUF);
    [TGT + '.woc-orig', TGT + '.woc-orig.json', TGT + '.woc-patch.json'].forEach(function (f) { try { fs.unlinkSync(f); } catch (e) {} });

    /* Patch without a view: the saved one, map, with the arguments releases
     * before the views planned with; the follow asked for before the
     * restart and again for the new carplay. */
    dummy = dummyCarplay();
    setUnit(dummy.pid);
    carplayProc.start(PROC, dummy.pid, TGT, RUN);
    n = calls().length;
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb' });
    rc = record();
    ok('apply without a view: patched, view map, view_applied map, the plan\'s safe area none', r.state === 'patched' && r.carplay === 'restarted' &&
        r.view === 'map' && r.view_applied === 'map' && r.safe === null && r.mapurl === 'map' && r.res === '1088x480', JSON.stringify(r));
    ok('apply without a view: planned with --panel high alone, no view saved, the apply\'s view logged',
        !!rc && JSON.stringify(rc.args) === '["--panel","high"]' && !fs.existsSync(VIEW_FILE) &&
        logLines(/CarPlay apply: panel high, mode avb, view map$/).length === 1 && logLines(/CarPlay view: \w+ chosen/).length === 0,
        JSON.stringify(rc) + '\n' + patchdLog);
    await sleep(400);
    var cs = calls(), start = cs.indexOf('start carplay.service', n), fol = followsFrom(n);
    ok('apply: carplay\'s DLT follow asked for before carplay was killed and started', start > n && fol.length >= 2 && fol[0].i < start &&
        logLines(/DLT follow: asked for ahead of the carplay restart/).length === 1, JSON.stringify(cs.slice(n)));
    ok('apply: and once carplay is up, under a new key', fol.some(function (f) { return f.i > start && f.l !== fol[0].l; }) &&
        logLines(/DLT follow: asked for the restarted carplay/).length === 1, JSON.stringify(cs.slice(n)));
    ok('apply: the old carplay got SIGKILL', await Promise.race([dummy.died, sleep(3000)]) === 'SIGKILL');
    await sleep(1000);
    ok('apply: with no session the follow is kept, asked for again', calls().slice(n).indexOf('capture unfollow') < 0 &&
        followsFrom(n).filter(function (f) { return f.i > start; }).length >= 3, JSON.stringify(calls().slice(n)));
    await sleep(KEEP_MS);
    ok('apply: then it ends as a session\'s does', calls().slice(n).lastIndexOf('capture unfollow') > start - n, JSON.stringify(calls().slice(n)));

    /* wide: saved, logged, planned with the full page's safe area; read as
     * up to date. */
    dummy = dummyCarplay();
    setUnit(dummy.pid);
    carplayProc.start(PROC, dummy.pid, TGT, RUN);
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'wide' });
    rc = record();
    var ov = overlayOf();
    ok('view wide: patched, restarted, view wide, view_applied wide, up to date (safe none, URLs map)', r.state === 'patched' && r.carplay === 'restarted' &&
        r.view === 'wide' && r.view_applied === 'wide' && r.safe === null && r.mapurl === 'map' && r.res === '1088x480', JSON.stringify(r));
    ok('view wide: saved, logged, planned with --safe ' + WIDE_SAFE, fs.readFileSync(VIEW_FILE, 'utf8') === 'wide\n' && !!rc &&
        JSON.stringify(rc.args) === JSON.stringify(['--panel', 'high', '--safe', WIDE_SAFE]) && logLines(/CarPlay view: wide chosen$/).length === 1 &&
        logLines(/CarPlay apply: panel high, mode avb, view wide \(was map\)$/).length === 1, JSON.stringify(rc) + '\n' + patchdLog);
    ok('view wide: carplay runs the URL edits and the full page\'s safe area', /^mapurl:\s+PATCHED /m.test(ov) && /^showui:\s+PATCHED /m.test(ov) &&
        /safe 504x368 at 286,72\)$/m.test(ov), ov);

    /* Another view within the spacing, a view that is none: refused with
     * why, nothing changed. The same view again is no change. */
    n = calls().length;
    var before = fs.readFileSync(RECORD, 'utf8');
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'classic' });
    ok('a view change within the spacing: refused with why', r.ev === 'refused' && r.cmd === 'apply' && /view changed moments ago/.test(r.reason), JSON.stringify(r));
    var bad = [];
    for (var b = 0; b < 3; b++) bad.push(await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: ['page', 7, 'MAP'][b] }));
    ok('a view that is none of the three: refused with why', bad.every(function (x) { return x.ev === 'refused' && x.reason === 'view must be map, wide or classic'; }),
        JSON.stringify(bad));
    r = await status();
    ok('the refusals changed nothing: view wide, the same plan, carplay neither killed nor started', r.view === 'wide' && r.view_applied === 'wide' &&
        fs.readFileSync(VIEW_FILE, 'utf8') === 'wide\n' && fs.readFileSync(RECORD, 'utf8') === before &&
        calls().slice(n).filter(function (l) { return /^(start|stop|restart) /.test(l); }).length === 0, JSON.stringify(r));
    r = await settled({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'wide' });
    ok('the same view again within the spacing: taken, nothing to restart', r.ev === 'status' && r.state === 'patched' && r.view === 'wide' &&
        calls().slice(n).filter(function (l) { return /^start /.test(l); }).length === 0, JSON.stringify(r));

    /* classic, after the spacing: the URL edits left stock, the full page's
     * safe area; up to date, its stock URLs off. */
    await sleep(SPACING_MS);
    dummy = dummyCarplay();
    setUnit(dummy.pid);
    carplayProc.start(PROC, dummy.pid, TGT, RUN);
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'classic' });
    rc = record();
    ov = overlayOf();
    ok('view classic: patched, restarted, view classic, view_applied classic, up to date (safe none, URLs off)', r.state === 'patched' &&
        r.carplay === 'restarted' && r.view === 'classic' && r.view_applied === 'classic' && r.safe === null && r.mapurl === 'off', JSON.stringify(r));
    ok('view classic: planned with the URL edits stock', !!rc && JSON.stringify(rc.args) === JSON.stringify(['--panel', 'high', '--showui', 'stock', '--mapurl', 'stock']) &&
        rc.edits.indexOf('mapurl-1') < 0 && rc.edits.indexOf('showui-1') < 0, JSON.stringify(rc));
    ok('view classic: carplay runs the stock URLs and the full page\'s safe area', /^mapurl:\s+ORIGINAL /m.test(ov) && /^showui:\s+ORIGINAL /m.test(ov) &&
        /safe 504x368 at 286,72\)$/m.test(ov), ov);
    r = await settled({ cmd: 'apply', panel: 'high', mode: 'avb' });
    ok('apply without a view: the saved one, classic', r.ev === 'status' && r.view === 'classic' && r.view_applied === 'classic' &&
        JSON.stringify(record().args) === JSON.stringify(rc.args) && logLines(/CarPlay apply: panel high, mode avb, view classic$/).length === 1, JSON.stringify(r));

    /* A plan of another view than the saved one: its safe area reported. */
    await status();
    fs.writeFileSync(VIEW_FILE, 'map\n');
    r = await firstStatus();
    ok('classic runs, map saved: the plan\'s safe area reported (Update offered), also in the status a client gets on connecting',
        r.view === 'map' && r.view_applied === 'classic' && r.safe === WIDE_SAFE, JSON.stringify(r));
    fs.writeFileSync(VIEW_FILE, 'wide\n');
    r = await status();
    ok('classic runs, wide saved: the plan\'s safe area reported', r.view === 'wide' && r.view_applied === 'classic' && r.safe === WIDE_SAFE, JSON.stringify(r));
    fs.writeFileSync(VIEW_FILE, 'classic\n');

    /* The view across patchd's restart: its file, or without it the plan
     * record's arguments. */
    await stopPatchd();
    await startPatchd();
    r = await status();
    ok('patchd restarted: view classic, carplay runs it', r.view === 'classic' && r.view_applied === 'classic' && r.state === 'patched', JSON.stringify(r));
    fs.unlinkSync(VIEW_FILE);
    r = await status();
    ok('no view file: the plan record\'s view', r.view === 'classic' && r.safe === null, JSON.stringify(r));
    fs.writeFileSync(VIEW_FILE, 'classic\n');

    /* A capture service that does not answer holds the restart up only for
     * its timeout. */
    capture.mute = true;
    await sleep(SPACING_MS);
    dummy = dummyCarplay();
    setUnit(dummy.pid);
    carplayProc.start(PROC, dummy.pid, TGT, RUN);
    t0 = Date.now();
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'map' });
    var took = Date.now() - t0;
    ok('a capture service that does not answer: the apply goes on, view map (' + took + ' ms)', r.state === 'patched' && r.carplay === 'restarted' &&
        r.view === 'map' && r.view_applied === 'map' && r.safe === null && took < 9000, JSON.stringify(r));
    capture.mute = false;

    /* A change that waits for the next head-unit start (no drop-in loaded):
     * no follow asked for ahead of it. */
    await sleep(SPACING_MS);
    setUnit(dummy.pid, false);
    n = calls().length;
    var keys = followsFrom(0).map(function (f) { return f.l; });
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'wide' });
    await sleep(300);
    ok('a deferred change: no follow asked for under a new key, none logged', r.carplay === 'deferred' && r.view === 'wide' && r.view_applied === null &&
        followsFrom(n).every(function (f) { return keys.indexOf(f.l) >= 0; }) && logLines(/DLT follow: asked for ahead/).length === 1,
        JSON.stringify(r) + '\n' + calls().slice(n).join('\n'));
    setUnit(dummy.pid);

    /* An install plans the view saved over the record's arguments. */
    await stopPatchd();
    fs.writeFileSync(VIEW_FILE, 'classic\n');
    var act = cp.spawnSync(process.execPath, [PATCHD, 'activate'], { env: ENV, encoding: 'utf8' });
    rc = record();
    ok('install: the saved view planned (classic over the record\'s wide)', act.status === 0 && !!rc &&
        JSON.stringify(rc.args) === JSON.stringify(['--panel', 'high', '--showui', 'stock', '--mapurl', 'stock']) &&
        /activate: CarPlay apply: view classic/.test(act.stdout), act.stdout + act.stderr + JSON.stringify(rc));
    fs.unlinkSync(VIEW_FILE);
    fs.unlinkSync(RECORD);
    act = cp.spawnSync(process.execPath, [PATCHD, 'activate'], { env: ENV, encoding: 'utf8' });
    rc = record();
    ok('install with no view and no record: map, --panel high alone', act.status === 0 && !!rc && JSON.stringify(rc.args) === '["--panel","high"]' &&
        /activate: CarPlay apply: view map/.test(act.stdout), act.stdout + act.stderr + JSON.stringify(rc));

    /* Boot recovery turns a view's plan off: map is saved again, the way
     * back, and Patch (no view) plans map, not the view that failed. */
    await startPatchd();
    dummy = dummyCarplay();
    setUnit(dummy.pid);
    carplayProc.start(PROC, dummy.pid, TGT, RUN);
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'classic' });
    ok('(classic in effect)', r.state === 'patched' && r.view === 'classic' && r.view_applied === 'classic', JSON.stringify(r));
    rc = record();
    fs.writeFileSync(RECORD, JSON.stringify(Object.assign(rc, { enabled: false, at: new Date().toISOString(), by: 'recovery', fails: 3, why: 'boot' })));
    r = await status();
    ok('boot recovery turned the classic plan off: view map, saved and logged', r.view === 'map' && fs.readFileSync(VIEW_FILE, 'utf8') === 'map\n' &&
        logLines(/CarPlay view: map chosen \(boot recovery turned the classic plan off after 3 failed head-unit starts\)$/).length === 1,
        JSON.stringify(r) + '\n' + patchdLog);
    dummy = dummyCarplay();
    setUnit(dummy.pid);
    carplayProc.start(PROC, dummy.pid, TGT, RUN);
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb' });
    rc = record();
    ok('then Patch without a view: map planned (--panel high alone), in effect', r.state === 'patched' && r.view === 'map' && r.view_applied === 'map' &&
        !!rc && rc.enabled === true && JSON.stringify(rc.args) === '["--panel","high"]' &&
        logLines(/CarPlay apply: panel high, mode avb, view map$/).length >= 1, JSON.stringify(r) + JSON.stringify(rc));

    /* A view change that fails before its plan is made (a carplay the
     * patcher does not know): the view before is saved again. */
    await sleep(SPACING_MS);
    var tgtStat = fs.statSync(TGT);
    fs.writeFileSync(TGT, Buffer.alloc(SRCBUF.length, 0x5a));
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'wide' });
    ok('a view change that fails before its plan: error, the view before (map) saved again and logged', r.state === 'error' && r.view === 'map' &&
        fs.readFileSync(VIEW_FILE, 'utf8') === 'map\n' && logLines(/CarPlay view: back to map \(the apply of wide failed: /).length === 1 &&
        JSON.stringify(record().args) === '["--panel","high"]', JSON.stringify(r) + '\n' + patchdLog);
    fs.writeFileSync(TGT, SRCBUF);
    fs.utimesSync(TGT, tgtStat.atime, tgtStat.mtime);

    /* One that fails after its plan is made and armed (carplay not
     * restarted): the next start runs it, on trial as any plan, so it
     * stays saved. */
    await sleep(SPACING_MS);
    setUnit(0);
    r = await op({ cmd: 'apply', panel: 'high', mode: 'avb', view: 'wide' });
    rc = record();
    ok('a view change whose plan is armed but carplay not restarted: error, the view asked stays saved', r.state === 'error' && /no main PID/.test(r.reason) &&
        r.view === 'wide' && fs.readFileSync(VIEW_FILE, 'utf8') === 'wide\n' && logLines(/CarPlay view: back to/).length === 1 &&
        !!rc && rc.enabled === true && safeArea.viewOf(rc.args) === 'wide', JSON.stringify(r) + JSON.stringify(rc));
}

main().catch(function (e) { ok('no exception', false, e.stack); }).then(async function () {
    if (patchd && patchd.exitCode === null) await stopPatchd();
    process.stdout.write(fails ? fails + ' FAILED\n' : 'all passed\n');
    process.exit(fails ? 1 : 0);
});
