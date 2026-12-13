// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2026 DrStranger
/**
 * One HUD probe from a shell on the head unit (../PROTOCOL.md "Probing the
 * HUD's slots"), for a first test on a parked car before an app has a page
 * for it. Beside cluster_render_client.js:
 *
 *   node hud_probe.js --parked 0x352 [scene] [ms]   probe slot 0x352
 *   node hud_probe.js --parked --reference          the same pattern in the HUD's own slot, no probe
 *   --socket PATH                                   another socket than the service's
 *
 * --parked says the car is in P and stands still: the service cannot see
 * either, and refuses a probe without it. The service takes probes only
 * while hud_probe is 1 (on by default in this fork; hud_probe = 0 in its
 * local conf turns them off), and one at least
 * 10 s after the last. The cluster and the HUD may restart for some
 * seconds when the KOMBI does not know the slot or the scene id; the
 * service then never tries that again.
 *
 * It draws a test pattern over the whole hud target, above every other
 * app's layer there (class alert, z 1000, exclusive), in three phases from
 * the moment the HUD shows it in the probed slot: 4 s opaque green with a
 * white frame (where the scene lands, how big), 4 s opaque black but the
 * frame (black emits nothing on a HUD: if BMW's speed readout vanishes, ours
 * is above it, or the KOMBI dropped it), then transparent but the frame
 * (the readout back here but gone in black: ours is above it; gone in both:
 * the KOMBI dropped or moved it for this content). It prints each step of
 * the probe and the slot table's rows, ends it on Ctrl-C, and exits 10 s
 * after the probe ended (exit status 3 at once when the display service
 * went away: a KOMBI restart). ms (default 13000) is the whole probe,
 * 1000-15000.
 */
'use strict';

const { ClusterRender } = require('./cluster_render_client.js');

const PATTERN_FS = [
    'precision mediump float;',
    'uniform float u_phase;',
    'uniform vec2 u_size;',
    'varying vec2 v_uv;',
    'void main() {',
    '    vec2 p = v_uv * u_size;',
    '    if (p.x < 4.0 || p.y < 4.0 || p.x > u_size.x - 4.0 || p.y > u_size.y - 4.0) {',
    '        gl_FragColor = vec4(1.0);',
    '        return;',
    '    }',
    '    if (u_phase < 0.5) gl_FragColor = vec4(0.0, 1.0, 0.0, 1.0);',
    '    else if (u_phase < 1.5) gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);',
    '    else gl_FragColor = vec4(0.0);',
    '}',
].join('\n');

const PHASES = [{ ms: 4000, name: 'green' }, { ms: 4000, name: 'black' }, { ms: 0, name: 'transparent' }];

function usage(why) {
    if (why) console.error('hud_probe: ' + why);
    console.error('usage: node hud_probe.js --parked SLOT [SCENE] [MS]   (e.g. 0x352, 0x01000400, 13000)');
    console.error('       node hud_probe.js --parked --reference');
    process.exit(2);
}

const args = process.argv.slice(2);
const sockAt = args.indexOf('--socket');
const sockPath = sockAt >= 0 ? args.splice(sockAt, 2)[1] : undefined;
const parked = args.indexOf('--parked') >= 0;
const reference = args.indexOf('--reference') >= 0;
const rest = args.filter((a) => a !== '--parked' && a !== '--reference');
if (!parked) usage('only on a parked car: --parked says it is in P and stands still');
const slot = reference ? 0 : Number(rest[0]);
const scene = rest[1] ? Number(rest[1]) : 0;
const ms = rest[2] ? Number(rest[2]) : 13000;
if (!reference && !(slot > 0)) usage('a slot is needed');
if (!(Number.isInteger(scene) && scene >= 0)) usage('scene is a number');
if (!(Number.isInteger(ms) && ms >= 1000 && ms <= 15000)) usage('ms is a whole number from 1000 to 15000');

const hex = (v) => '0x' + Number(v).toString(16);
const stamp = () => new Date().toISOString().substr(11, 12);
const say = (s) => console.log(stamp() + ' ' + s);

const cr = new ClusterRender('hud_probe_cli', sockPath);
let layer = 0;
let started = false;
let timers = [];
let ended = false;

function hudSize() {
    const m = /(?:^|,)hud:(\d+)x(\d+)/.exec(cr.targets || '');
    return m ? [Number(m[1]), Number(m[2])] : [480, 240];
}

function phases(after) {
    timers.forEach(clearTimeout);
    timers = [];
    let at = 0;
    PHASES.forEach((p, k) => {
        timers.push(setTimeout(() => {
            cr.uniform(layer, 'u_phase', [k]);
            say('pattern: ' + p.name);
            if (k === PHASES.length - 1 && after) after();
        }, at));
        at += p.ms;
    });
}

let exitTimer = null;

function finish(code) {
    timers.forEach(clearTimeout);
    if (exitTimer) clearTimeout(exitTimer);
    exitTimer = setTimeout(() => {
        cr.close();
        process.exit(code);
    }, 500);
}

/* Exits after ms unless something else ends it first (a display loss told). */
function finishLater(code, ms) {
    if (exitTimer) clearTimeout(exitTimer);
    exitTimer = setTimeout(() => finish(code), ms);
}

cr.on('ready', () => {
    if (!reference && !cr.hudProbes) {
        say('the service takes no HUD probe here (its hello has hud_probe 0: not iDrive 7, hud_probe = 0 in ' +
            '/var/opt/cluster-render/cluster-render.local.conf (remove it and restart cluster-render), ' +
            'no hud target, or probes off until cluster-render restarts; see its status)');
        finish(2);
        return;
    }
    if (layer) return;
    say('hud ' + hudSize().join('x') + (cr.hudProbeRange ? ', probe range ' + cr.hudProbeRange : ''));
    layer = cr.effect({ target: 'hud', klass: 'alert', z: 1000, exclusive: true, fs: PATTERN_FS });
    cr.uniform(layer, 'u_size', hudSize());
    cr.uniform(layer, 'u_phase', [2]);
});

cr.on('layer', (ref, state, reason) => {
    if (ref !== layer) return;
    say('layer ' + state + (reason ? ' (' + reason + ')' : ''));
    if (state !== 'shown' || started) return;
    started = true;
    if (reference) {
        say('reference: the pattern in the HUD\'s own slot, no probe');
        phases(() => setTimeout(() => finish(0), 3000));
        return;
    }
    /* the service takes a probe once hud has been shown 3 s in its own slot */
    setTimeout(() => {
        say('probe: slot ' + hex(slot) + (scene ? ' scene ' + hex(scene) : '') + ' for ' + ms + ' ms');
        if (!cr.hudProbe({ slot: slot, scene: scene, ms: ms, id: 1, parked: 1 })) {
            say('not sent: not connected, or the service takes no probe');
            finish(1);
        }
    }, 3500);
});

cr.on('hud_probe', (ev) => {
    let line = 'probe ' + ev.state + (ev.local ? ' (here)' : '') + ': slot ' + hex(ev.slot) + ' scene ' + hex(ev.scene) +
        ', ' + ev.left_ms + ' ms left';
    if (ev.rendering) line += ', rendering ' + ev.rendering;
    if (ev.state === 'ended') line += '; ' + ev.result + ': ' + ev.reason + '; shown ' + ev.shown_ms + ' ms';
    say(line);
    if (ev.rows) say('  rows: ' + ev.rows);
    if (ev.state === 'shown') phases();
    if (ev.state === 'ended') {
        ended = true;
        timers.forEach(clearTimeout);
        cr.uniform(layer, 'u_phase', [2]);
        if (ev.local || ev.result === 'display_gone') {
            if (ev.result === 'display_gone') say('the display service went away: take it as a KOMBI restart');
            finish(ev.result === 'display_gone' ? 3 : 1);
        } else if (!exitTimer) {
            /* back comes, or not when nothing wants hud; the display service
             * going away within 10 s is told as a second ended, display_gone */
            say('waiting 10 s: a display loss meanwhile counts as this probe\'s');
            finishLater(0, 10500);
        }
    }
});

cr.on('refused', (op, ref, reason) => {
    say('refused: ' + op + ': ' + reason);
    if (op === 'hud_probe') finish(1);
});

cr.on('target', (name, state, holder, reason) => {
    if (name === 'hud') say('target hud ' + state + (reason ? ' (' + reason + ')' : ''));
});

process.on('SIGINT', () => {
    say(ended ? 'stopping' : 'ending the probe');
    cr.hudProbeEnd(1);
    finish(130);
});

cr.connect();
