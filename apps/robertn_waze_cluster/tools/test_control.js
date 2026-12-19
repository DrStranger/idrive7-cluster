// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: the main page's line
// (summary) by its table, canFix, hostedMap and aaOffered. 2026-12-14, DrStranger: the HUD
// map's size to 100 % on the F Series HUD, 85 % at the widest on the others. 2026-12-14,
// DrStranger: the copy of the centre screen (mirror): its choice, rows and summary lines.
// 2026-12-15, DrStranger: CarPlay's views (a pick, as asked, refused, greyed, the hint, a
// view's plan not outdated) and the snapshot of the centre screen, in English and Russian.
// 2026-12-15, DrStranger: the views no longer offered (a test view saved or running reads Update needed,
// Patch sends view map); the copy's crops and fine-tune with a render that has it, and before it; a snapshot during the
// copy; the HUD's turn arrow.
// 2026-12-16, DrStranger: the copy's map_free in Google's 3D view (the fake's rect, its scale around the car); why the
// HUD map is not shown (hud_why): the HUD map line for each code, the main page's line with Show on both; the phone's map
// lost on the main page's line (the owner's morning: the copy chosen, this page on the screen), the HUD alone's line, the HUD
// feed without its link while it or iDrive starts.
// 2026-12-19, DrStranger: watch(): the map's line from the render's status file and patchd with no render connection, open()
// and watch() handing the control socket over, a missing, bad or stale file; a map setting still waiting for its driver
// profile's check sent before the control socket is given back; patchd's answers: a refusal put right through the socket
// still held, an answer after it is given back kept for no later open().
'use strict';
/**
 * Drives src/waze_cluster_control.js against tools/fakes.js.
 *
 *   node tools/test_control.js
 *
 * Covers: both sockets unreachable (the patch daemon not yet running);
 * CarPlay's Patch button / CarPlay's Remove patch button applying the one patch configuration; the map
 * following the stream with no command from the app, and an idle status
 * showing the stream's reason; a page opened while the
 * map is up reading its state, also when opened again;
 * the combined status line across patch and render state, ignoring extra
 * status fields and reading an unrecognised patch state as unknown; the
 * Patch button's prompt for a unit on an older safe area, and none from a daemon that
 * omits it; the status line a page renders on the link-up change, before the
 * first patch status arrives; the pending patch or removal (from the daemon,
 * or from its marker before the daemon runs) with Patch and Remove patch greyed; which
 * states offer Patch and Remove patch; a conflict the install left alone.
 * Android Auto: its line per state, the zoom and the phone's turn card with
 * the values on disk, marked only when the running one differs, none
 * without the patch, greyed through the spacing between changes, and its
 * pending patch from its marker before the daemon runs; markers from an
 * earlier boot are done. While any operation runs every operation is greyed
 * and sends nothing; a refused command changes neither section. A failed
 * restart: its own line and reason, the limit greying the button, CarPlay's
 * state as it was. The cluster map follows either side's patch in effect,
 * kept through a running or failed change; the turn card checkbox shows
 * the asked card while its change runs and the one on disk once it fails
 * or is refused. The capture's texts. The turn box switch: hidden by default, each toggle one guide command to the
 * render and the state as the render reports it, nothing known or sent
 * while closed or with a render that has no switch, nothing sent while the
 * cluster renderer holds the box shown. Where the map shows (the cluster,
 * the HUD, both or Off, from the cluster and from both, the HUD's size and
 * place refused while Off) and the HUD's size slider, place, Keep HUD map
 * over BMW's pop-ups and guard; an asked HUD size the render does not show goes after a moment,
 * on a failed save and on a render reconnect. CarPlay Wi-Fi: the band patchd reports, 5 GHz or 2.4 GHz, the
 * line under it on 2.4 GHz only, nothing while the band is unknown, from a
 * patchd before it, or with patchd gone.
 * The main page's line, summary(), row by row of its table (a change
 * waiting for the restart; CarPlay not supported, built in, not connected
 * with Patch on the main page (canFix) for each state Patch puts right and
 * for none else, connecting, disconnecting; Show on Off; the render not
 * reachable just after the head unit started and later; a Cat Clusters
 * theme hosting the map, which also takes the turn card; working on the
 * cluster, the HUD or both; starting, frozen, an error, waiting; on the
 * HUD alone a bare error, just after the start and later), the same
 * while only frame rates change, the render's own words in detailText();
 * Android Auto's section offered unless not supported or built in with no
 * patch of ours left to remove.
 * The copy of the centre screen: none from a render without the mirror
 * field (every text a dash, nothing sent); its choice one command to the
 * render and none to patchd, shown as asked until the render says, the
 * render's own after a reconnect, sent again while the copy failed, none
 * while Show on leaves the cluster out or a test runs; the crop and the frame
 * rate in turn, the test and its minutes; the More page's line for every
 * state and reason, the render's words about it in rows of at most 70;
 * summary() with the copy on the cluster (before CarPlay's patch, after a
 * restart waiting) and the phone's map while it is chosen; in a Cat
 * Clusters theme the phone's map frozen, lost, starting or wrong, and a
 * hidden window, as without the copy; the render's answers as it gives them
 * (a second test, a test ended, a mode during a test, failed left by a
 * choice, a test, a crop or a frame rate).
 * CarPlay's views no longer offered: the control has no pick; with map
 * saved Patch sends no view (nor to a patchd before the views); a test
 * view (wide, classic) saved or running, from a test build, reads Update
 * needed, Patch offered on the main page too, and Patch sends view map:
 * one press back, then Remove patch and Patch send no view; another plan's
 * safe area or old URLs are outdated. The snapshot of the centre screen: none from a
 * render without it; one command to the render, none to patchd; its line
 * for every state, the render's words after them over up to three rows,
 * busy with its words and with none (the copy no longer has a line of its
 * own); greyed while one is taken; during the copy taken, the render
 * pausing the copy, the app sending the copy nothing; Russian as
 * locales/ru.json has it. The copy with a render that has its fine-tune:
 * the crops Map only (auto: with a route or without, as the render picks),
 * Map with Google's cards and Whole screen in turn, another crop Custom;
 * the fine-tune offered only while the copy is chosen or tested, Larger,
 * Smaller, Higher, Lower one command a press and greyed at the render's
 * ends, Reset sending only what is not there yet, the scale and shift
 * line, in Russian too; with a render before it: no fine-tune, the crops
 * of before, nothing of it sent. The HUD's turn arrow: none from a render
 * without it; the checkbox one command a press to the render alone, its
 * line for each state the render says, in Russian too. Why the HUD map is
 * not shown (the render's hud_why): the HUD map line for each code, the
 * words of before from a render that does not say and for a code the app
 * does not know, Off with the HUD out of Show on; the main page's line with
 * Show on both, the reason in short at its end while the cluster's part
 * works (the copy, the phone's map with the copy chosen, a theme's window,
 * the phone's map), Working in the cluster's words' place where the line
 * would not fit its row, nothing about the HUD while it shows, is off,
 * from a render before hud_why, for an unknown code, during the copy's
 * test, while the cluster's part does not work, with the cluster alone
 * (whatever a status says); with the HUD alone, the HUD's reason where its
 * words say more than its state's; the phone's map lost (the stream's
 * reason): reconnect the phone, in short where it would not fit, with the
 * copy chosen and this page on the screen too; the HUD feed without its
 * link while it or iDrive starts: Starting or Waiting for iDrive to start,
 * nothing at the end of the main page's line; Russian.
 * Watching (watch(), the main and Logs pages): the map's line and CarPlay's
 * from the render's status file and patchd, no connection to the render's
 * control socket and nothing sent to the render; a change in the file shows;
 * open() takes the control socket and stops reading the file, watch() gives
 * it back and reads the file again; no file, a file without a status, and a
 * showing status not written again for 10 s read as a render not reachable,
 * an older status of another state as it says. watch() after open() with a
 * map setting still waiting for its driver profile's check: it goes to the
 * render and patchd, then the control socket is given back and the file
 * read; meanwhile nothing new is offered or sent to the render, open() keeps
 * the socket, a second watch() waits as well, close() drops it; patchd's
 * refusal of one of them meanwhile puts the render right through the socket
 * still held; its answers after the socket is given back are kept for no
 * later open(), which sends nothing over a change made meanwhile.
 * The Logs page's client (src/logs_control.js): the socket absent before the
 * logs service runs, Save logs sending one save and the list, the address
 * and the status following the service, its errors, and closing.
 */
const assert = require('assert');
const fs = require('fs');
const net = require('net');
const { WazeClusterControl, SIZE, ZOOM_STEP, HUD_SIZE_STEPS } = require('../src/waze_cluster_control.js');
const i18n = require('../src/i18n.js');
const { LogsControl } = require('../src/logs_control.js');
const { FakeRender, FakePatch, FakeLogs, RENDER_PAGE, RENDER_FPS } = require('./fakes.js');

/* short: macOS limits a socket path to 104 bytes */
const RSOCK = `/tmp/woc-r-${process.pid}.sock`;
const PSOCK = `/tmp/woc-p-${process.pid}.sock`;
const PENDING = `/tmp/woc-pending-${process.pid}.json`;
const LSOCK = `/tmp/woc-l-${process.pid}.sock`;
const SFILE = `/tmp/woc-status-${process.pid}.json`;

function sleep(ms) {
    return new Promise((resolve) => setTimeout(resolve, ms));
}

/* Resolves once check() holds, polling every 10 ms. */
function until(what, check) {
    const deadline = Date.now() + 1000;
    return new Promise((resolve, reject) => {
        const poll = () => {
            if (check()) {
                resolve();
            } else if (Date.now() > deadline) {
                reject(new Error(`timed out waiting for ${what}`));
            } else {
                setTimeout(poll, 10);
            }
        };
        poll();
    });
}

function control(more) {
    return new WazeClusterControl(Object.assign({ renderPath: RSOCK, patchPath: PSOCK, pendingPath: PENDING, statusPath: SFILE,
        statusReadMs: 30, retryMs: 100 }, more));
}

const tests = [];
function test(name, fn) {
    tests.push({ name, fn });
}

test('patch daemon unreachable: reported, not an error', async () => {
    /* Neither socket exists — the patch service has not come up yet. */
    const c = control();
    c.open();
    await until('patch absent', () => c.patch.link === 'absent');
    assert.strictEqual(c.statusText(), 'Status: Unavailable');
    assert.strictEqual(c.connectedPatch(), false);
    assert.strictEqual(c.connectedRender(), false);
    c.close();
});

test('explicit capture and early stop follow capture status without applying a patch', async (render, patch) => {
    const c=control();c.open();await until('connected',()=>c.connectedPatch());
    c.capture();await until('start sent',()=>patch.count('capture-start')===1);
    patch._broadcast({ev:'capture',capture:{state:'open'}});
    await until('capture ready',()=>c.captureButtonText()==='Stop capture');
    assert.strictEqual(c.captureText(), 'Capture: On');
    c.capture();await until('stop sent',()=>patch.count('capture-stop')===1);
    assert.strictEqual(patch.count('apply'),0);
    patch._broadcast({ev:'capture',capture:{state:'restore_failed',error:'daemon unavailable'}});
    await until('restore failure visible',()=>c.captureText()==='Capture: Failed');
    c.close();
});

test('the turn card\'s line: what to set in the car while the render names a cluster setting as the cause; none otherwise or from a render without it',
    async (render) => {
        const c = control();
        c.open();
        await until('render status', () => c.renderStatus);
        assert.strictEqual(c.turnCardHint(), '', 'no cause: no line');
        for (const cause of ['off', 'assisted_driving_view']) {
            render.turnCardBlocked = cause;
            render.announce(render.state, render.reason);
            await until(cause, () => c.turnCardHint() === 'Instrument cluster \u203a Central display area: Map view or Route preview');
        }
        render.turnCardBlocked = 'something_newer';
        render.announce(render.state, render.reason);
        await until('a cause the app does not know', () => c.renderStatus.turn_card_blocked === 'something_newer');
        assert.strictEqual(c.turnCardHint(), '');
        render.turnCardBlocked = null;
        render.announce(render.state, render.reason);
        await until('cleared', () => c.renderStatus.turn_card_blocked === undefined);
        assert.strictEqual(c.turnCardHint(), '');
        c.close();
    });

test('connected, original: not patched', async (render, patch) => {
    const c = control();
    c.open();
    await until('original', () => c.statusText() === 'Status: Not patched');
    assert.strictEqual(c.connectedPatch(), true);
    assert.strictEqual(c.connectedRender(), true);
    c.close();
});

test('CarPlay\'s Patch button applies the patch; patched line once done', async (render, patch) => {
    const c = control();
    c.open();
    await until('original', () => c.statusText() === 'Status: Not patched');
    c.enableMap();
    await until('applying', () => c.statusText() === 'Status: Patching…');
    assert.deepStrictEqual(patch.received.filter((m) => m.cmd === 'apply'), [{ cmd: 'apply', panel: 'high', mode: 'avb' }]);
    await until('patched', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    c.close();
});

test('A unit on the older mid-panel patch is prompted to CarPlay\'s Patch button', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.announce('patched', 'mid', null);
    await until('update patch', () => c.statusText() === 'Status: Update needed');
    c.enableMap();
    await until('apply high', () => patch.count('apply') === 1);
    assert.deepStrictEqual(patch.received.filter((m) => m.cmd === 'apply'), [{ cmd: 'apply', panel: 'high', mode: 'avb' }]);
    await until('patched', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    c.close();
});

test('the map follows the stream; the app sends the render nothing for it', async (render, patch) => {
    const c = control();
    const seen = [];
    c.on('change', () => seen.push(c.mapText()));
    c.open();
    await until('connected', () => c.connectedRender());
    patch.announce('patched', 'high', null);
    await until('patched idle', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    render.stream(true);
    await until('showing', () => c.mapText() === `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`);
    assert(seen.includes('Cluster map: Starting…'), `map lines rendered on change: ${JSON.stringify(seen)}`);
    render.stream(false);
    await until('stream stopped', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    render.announce('idle', 'Stream lost');
    await until('idle with the stream\'s reason', () => c.mapText() === 'Cluster map: Stream lost' && c.statusText() === 'Status: Patched');
    assert.deepStrictEqual(render.received, [], 'no command to the render');
    assert.strictEqual(c.show, undefined);
    assert.strictEqual(c.stop, undefined);
    /* The DLT capture window is the Capture button's alone. */
    assert(!patch.received.some((m) => m.cmd === 'capture-start'), 'the stream does not arm capture');
    assert.strictEqual(SIZE, '1088x480');
    c.close();
});

test('the turn box switch: hidden by default, toggled through the render, shown as the render says', async (render, patch) => {
    const c = control();
    c.open();
    await until('render status', () => c.hideGuidance() === true);
    c.toggleGuidance();
    await until('shown', () => c.hideGuidance() === false);
    assert.deepStrictEqual(render.received, [{ cmd: 'guide', hide: 0 }]);
    c.toggleGuidance();
    await until('hidden again', () => c.hideGuidance() === true);
    assert.deepStrictEqual(render.received[1], { cmd: 'guide', hide: 1 });
    c.close();
    assert.strictEqual(c.hideGuidance(), null, 'closed: not known');
    c.toggleGuidance();
    await sleep(50);
    assert.strictEqual(render.received.length, 2, 'nothing sent while closed');
});

test('the turn box held off by the cluster renderer: unavailable, nothing sent', async (render, patch) => {
    render.guideDisabled = 1;
    const c = control();
    c.open();
    await until('render status', () => c.renderStatus);
    assert.strictEqual(c.guidanceUnavailable(), true);
    c.toggleGuidance();
    await sleep(50);
    assert.deepStrictEqual(render.received, []);
    render.guideDisabled = 0;
    render.announce('idle', null);
    await until('available again', () => c.guidanceUnavailable() === false);
    c.close();
});

test('a render without the switch: not known, nothing sent', async (render, patch) => {
    render.hide = null;
    const c = control();
    c.open();
    await until('render status', () => c.renderStatus);
    assert.strictEqual(c.hideGuidance(), null);
    c.toggleGuidance();
    await sleep(50);
    assert.deepStrictEqual(render.received, []);
    c.close();
});

test('the cluster map: on while CarPlay or Android Auto runs its patch, a change waiting for the restart or not, either one', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa() && c.connectedRender());
    const D = [150, 400, 10];
    patch.aa = { state: 'original', density: 180, densities: D };
    patch.announce('original', null, null);
    await until('both off', () => c.statusText() === 'Status: Not patched' && c.aaStatusText() === 'Status: Not patched');
    assert.strictEqual(c.mapText(), 'Cluster map: Off');
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, densities: D };
    patch.announce('original', null, null);
    await until('Android Auto alone', () => c.aaStatusText() === 'Status: Patched');
    assert.strictEqual(c.mapText(), 'Cluster map: Waiting for the phone');
    render.stream(true);
    await until('showing', () => c.mapText() === `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`);
    const SHOWING = `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`;
    /* A Zoom waiting over the running patch: aapd still draws the map. */
    patch.aa = { state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 170, diskCard: 'shown', density: 170, densities: D, runDpi: 180, runCard: 'shown' };
    patch.announce('original', null, null);
    await until('zoom pending', () => c.aaStatusText() === 'Status: Patched after restart' && c.zoomText() === 'Zoom: 170 dpi (after restart)');
    assert.strictEqual(c.mapText(), SHOWING, 'the running patch draws the map while a Zoom waits');
    /* Remove patch waiting over the running patch: the map stays until the restart. */
    patch.aa = { state: 'unknown', pending: 'revert', aapd: 'deferred', density: 170, densities: D, runDpi: 180, runCard: 'shown' };
    patch.announce('original', null, null);
    await until('removal pending', () => c.aaStatusText() === 'Status: Removed after restart');
    assert.strictEqual(c.mapText(), SHOWING, 'the running patch draws the map while Remove patch waits');
    /* A patchd that does not say what runs: as it was. */
    patch.aa = { state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 170, diskCard: 'shown', density: 170, densities: D };
    patch.announce('original', null, null);
    await until('pending, run unknown', () => c.aaStatusText() === 'Status: Patched after restart' && !('runDpi' in c.aa()));
    assert.strictEqual(c.mapText(), SHOWING, 'unknown run: as it was');
    /* Patch waiting over a stock aapd: nothing draws the map until the restart. */
    patch.aa = { state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 180, diskCard: 'shown', density: 180, densities: D, runDpi: null, runCard: null };
    patch.announce('original', null, null);
    await until('patch pending over stock', () => c.mapText() === 'Cluster map: Off');
    c.close();
});

test('the cluster map stays while a change runs or fails on the side in effect, the other unpatched', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa() && c.connectedRender());
    const D = [150, 400, 10];
    const aaOn = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: D };
    const send = (extra) => patch._broadcast(Object.assign(patch._status(), extra));
    /* Android Auto alone */
    send({ state: 'original', aa: aaOn });
    await until('Android Auto alone', () => c.mapText() === 'Cluster map: Waiting for the phone');
    send({ state: 'original', busy: 'aa', aa: Object.assign({}, aaOn, { state: 'busy', reason: 'applying' }) });
    await until('busy', () => c.aaStatusText() === 'Status: Patching…');
    assert.strictEqual(c.mapText(), 'Cluster map: Waiting for the phone', 'Android Auto busy');
    send({ state: 'original', aa: Object.assign({}, aaOn, { state: 'error', reason: 'Command failed' }) });
    await until('failed', () => c.aaStatusText() === 'Status: Failed — press Patch to try again');
    assert.strictEqual(c.mapText(), 'Cluster map: Waiting for the phone', 'Android Auto failed, no status after it');
    /* CarPlay alone */
    send({ state: 'patched', panel: 'high', aa: { state: 'original', density: 180, densities: D } });
    await until('CarPlay alone', () => c.aaStatusText() === 'Status: Not patched' && c.statusText() === 'Status: Patched');
    assert.strictEqual(c.mapText(), 'Cluster map: Waiting for the phone');
    send({ state: 'busy', busy: 'carplay', aa: { state: 'original', density: 180, densities: D } });
    await until('CarPlay busy', () => c.statusText() === 'Status: Patching…');
    assert.strictEqual(c.mapText(), 'Cluster map: Waiting for the phone', 'CarPlay busy');
    send({ state: 'error', reason: 'remount rw: EBUSY', aa: { state: 'original', density: 180, densities: D } });
    await until('CarPlay failed', () => c.statusText() === 'Status: Failed — press Patch to try again');
    assert.strictEqual(c.mapText(), 'Cluster map: Waiting for the phone', 'CarPlay failed');
    /* a Patch the conflict refused: the conflict, in the words both sections use */
    send({ state: 'error', reason: 'carplay was modified by something else', conflict: 'carplay was modified by something else',
        aa: { state: 'original', density: 180, densities: D } });
    await until('CarPlay refused', () => c.statusText() === 'Status: Changed by another tool');
    send({ state: 'original', aa: { state: 'error', reason: 'aapd was modified by something else', conflict: 'aapd was modified by something else', density: 180, densities: D } });
    await until('Android Auto refused', () => c.aaStatusText() === 'Status: Changed by another tool');
    /* a Patch whose plan failed its own check: refused for this build */
    send({ state: 'error', reason: 'not patchable: the edited image does not verify (sink)', aa: { state: 'original', density: 180, densities: D } });
    await until('CarPlay not patchable', () => c.statusText() === 'Status: Not supported — this CarPlay version');
    send({ state: 'original', aa: { state: 'original', density: 180, densities: D } });
    await until('both off', () => c.mapText() === 'Cluster map: Off');
    c.close();
});

test('the turn card checkbox: the asked card until its change ends; the one on disk after a failure or a refusal', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const D = [150, 400, 10];
    /* an earlier change failed: patchd keeps its error on every status, busy ones too */
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: D, error: 'saving the choice failed' };
    patch.holdAa = true;
    patch.announce('patched', 'high', null);
    await until('shown', () => c.canToggleCard() && c.cardHidden() === false);
    c.toggleCard();
    await until('busy', () => c.aa().state === 'busy');
    await sleep(50);
    assert.deepStrictEqual([c.aa().diskCard, c.cardHidden()], ['shown', true], 'the asked card while the change runs, the earlier error notwithstanding');
    patch.releaseAa();
    await until('done', () => c.aa().pending === 'apply' && c.aa().diskCard === 'hidden');
    assert.strictEqual(c.cardHidden(), true, 'the card on disk once it ends');
    /* a change that fails: the card on disk again */
    c.toggleCard();
    await until('busy again', () => c.aa().state === 'busy');
    assert.strictEqual(c.cardHidden(), false, 'asked: shown');
    patch.releaseAa('writing aa-crop.env: EACCES');
    await until('failed', () => c.aa().state === 'error');
    assert.strictEqual(c.cardHidden(), true, 'failed: hidden, as on disk');
    patch.holdAa = false;
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'hidden', density: 180, card: 'hidden', densities: D };
    patch.announce('patched', 'high', null);
    await until('idle', () => c.canToggleCard() && !c.aa().error);
    /* a refusal: the card on disk */
    patch.busy = true;
    c.toggleCard();
    assert.strictEqual(c.cardHidden(), false);
    await until('refused', () => c.cardHidden() === true);
    patch.busy = false;
    /* patchd 0.8.0 turns it away with a busy Android Auto status */
    patch.mute = true;
    c.toggleCard();
    assert.strictEqual(c.cardHidden(), false);
    await sleep(50);
    patch._broadcast(Object.assign(patch._status(), { restart: undefined, busy: undefined,
        aa: { state: 'busy', reason: 'another operation is running', density: 180, densities: D } }));
    await until('0.8.0 refusal', () => c.cardHidden() === true);
    patch.mute = false;
    c.close();
});

test('where the map shows: the cluster by default; the HUD and both through the render, patchd saves each change; Off for neither', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('the cluster', () => c.shownOn() === 'cluster' && /^Cluster map: Showing/.test(c.mapText()) && c.hudText() === 'HUD map: Off');
    assert(c.canChooseShownOn() && !c.canChangeHudSize() && !c.canCentreHud(), 'only the choice while the HUD is off');
    c.setHudSizeStep(6);
    c.moveHud('left');
    c.showOn('cluster');
    c.showOn('neither');
    assert.deepStrictEqual(render.received, [], 'nothing sent: the HUD off, the choice as it is, no such choice');
    c.showOn('hud');
    assert.deepStrictEqual([c.shownOn(), c.clusterOn(), c.hudOn()], ['hud', false, true], 'chosen at once, before the render answers');
    await until('the HUD alone', () => render.hud === 1 && render.cluster === 0 && c.renderStatus.hud === 1 &&
        c.hudText() === 'HUD map: Showing' && c.mapText() === 'Cluster map: Off');
    assert.deepStrictEqual(render.received, [{ cmd: 'hud', on: '1' }, { cmd: 'cluster', on: '0' }], 'the HUD on before the cluster off');
    assert(c.canChangeHudSize(), 'the size and place while on');
    c.showOn('both');
    await until('both', () => render.cluster === 1 && c.shownOn() === 'both' && /^Cluster map: Showing/.test(c.mapText()));
    c.showOn('cluster');
    await until('the cluster again', () => render.hud === 0 && c.shownOn() === 'cluster' && c.hudText() === 'HUD map: Off');
    assert.deepStrictEqual(render.received.slice(2), [{ cmd: 'cluster', on: '1' }, { cmd: 'hud', on: '0' }], 'only what changes');
    await until('each saved', () => patch.received.filter((m) => /^(cluster|hud)$/.test(m.cmd)).length === 4);
    assert.deepStrictEqual(patch.received.filter((m) => /^(cluster|hud)$/.test(m.cmd)),
        [{ cmd: 'hud', on: 1 }, { cmd: 'cluster', on: 0 }, { cmd: 'cluster', on: 1 }, { cmd: 'hud', on: 0 }]);
    /* Off: the cluster off, the HUD stays off, nothing else sent; the stock map back */
    render.received.length = 0;
    patch.received.length = 0;
    c.showOn('off');
    assert.deepStrictEqual([c.shownOn(), c.clusterOn(), c.hudOn()], ['off', false, false], 'Off at once, before the render answers');
    await until('off', () => render.cluster === 0 && render.hud === 0 && c.renderStatus.cluster === 0 && c.mapText() === 'Cluster map: Off');
    assert.deepStrictEqual(render.received, [{ cmd: 'cluster', on: '0' }], 'only the cluster off');
    await until('off saved', () => patch.received.some((m) => m.cmd === 'cluster'));
    assert.deepStrictEqual(patch.received.filter((m) => /^(cluster|hud)$/.test(m.cmd)), [{ cmd: 'cluster', on: 0 }]);
    assert(c.hudText() === 'HUD map: Off' && c.canChooseShownOn() && !c.canChangeHudSize() && !c.canCentreHud(), 'Off: the choice, not the HUD\'s size and place');
    c.showOn('off');
    c.setHudSizeStep(6);
    c.moveHud('left');
    await sleep(50);
    assert.deepStrictEqual(render.received, [{ cmd: 'cluster', on: '0' }], 'Off again, the HUD\'s size and place: nothing sent');
    /* both, then Off from both: each display off, both saved */
    c.showOn('both');
    await until('both from off', () => render.cluster === 1 && render.hud === 1 && c.shownOn() === 'both' && c.renderStatus.hud === 1);
    render.received.length = 0;
    patch.received.length = 0;
    c.showOn('off');
    await until('off from both', () => render.cluster === 0 && render.hud === 0 && c.renderStatus.cluster === 0 && c.renderStatus.hud === 0 &&
        c.shownOn() === 'off' && c.mapText() === 'Cluster map: Off' && c.hudText() === 'HUD map: Off');
    assert.deepStrictEqual(render.received, [{ cmd: 'cluster', on: '0' }, { cmd: 'hud', on: '0' }], 'both off');
    await until('both saved', () => patch.received.filter((m) => /^(cluster|hud)$/.test(m.cmd)).length === 2);
    assert.deepStrictEqual(patch.received.filter((m) => /^(cluster|hud)$/.test(m.cmd)), [{ cmd: 'cluster', on: 0 }, { cmd: 'hud', on: 0 }]);
    c.showOn('cluster');
    await until('the cluster from off', () => render.cluster === 1 && render.hud === 0 && c.shownOn() === 'cluster' &&
        /^Cluster map: Showing/.test(c.mapText()));
    /* a render on neither from its own configuration reads as Off, a choice still to make */
    render.cluster = 0; patch.map.cluster = 0;
    render.announce(render.state, render.reason);
    await until('neither', () => c.shownOn() === 'off' && c.canChooseShownOn());
    c.close();
    assert(!c.canChooseShownOn(), 'no choice while the render is not connected');
    assert.deepStrictEqual([c.shownOn(), c.hudText()], [null, 'HUD map: Unavailable']);
});

test('the HUD disabled by the cluster renderer: Disabled after errors, the size and place greyed, the choice kept', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudState = 'disabled';
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.renderStatus);
    render.stream(true);
    await until('disabled', () => c.hudText() === 'HUD map: Disabled after errors');
    assert(c.shownOn() === 'both' && c.canChooseShownOn() && !c.canChangeHudSize() && !c.canCentreHud());
    c.setHudSizeStep(6);
    assert(!render.received.some((m) => m.cmd === 'hud'), 'no size sent while disabled');
    c.showOn('cluster');
    await until('the cluster', () => render.hud === 0 && c.shownOn() === 'cluster');
    c.showOn('both');
    await until('both again', () => render.received.filter((m) => m.cmd === 'hud').length === 2 && render.hud === 1);
    await until('still disabled', () => c.hudText() === 'HUD map: Disabled after errors');
    c.close();
});

test('the HUD map size as a slider: 5 % steps from 30 to 100 % on the F Series HUD, Standard at the step below its ~57 %', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudMax = 100;   /* the F Series HUD's 480x240 */
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize());
    assert.strictEqual(HUD_SIZE_STEPS, 14, '14 steps: 30 % to 100 %');
    assert.deepStrictEqual([c.hudSizeText(), c.hudSizeStep()], ['Size: Standard', 5], 'Standard at 55 %');
    c.setHudSizeStep(6);
    assert.deepStrictEqual([c.hudSizeText(), c.hudSizeStep()], ['Size: 60 %', 6], 'shown at once');
    await until('60 %', () => render.hudWidth === 60 && c.renderStatus.hud_width_pct === 60);
    c.setHudSizeStep(11);
    await until('85 %, not the widest here', () => c.renderStatus.hud_width_pct === 85 && c.hudSizeText() === 'Size: 85 %');
    c.setHudSizeStep(HUD_SIZE_STEPS);
    await until('100 %', () => c.renderStatus.hud_width_pct === 100 && c.hudSizeStep() === HUD_SIZE_STEPS);
    assert.strictEqual(c.hudSizeText(), 'Size: 100 % (widest)', 'the widest, said');
    c.setHudSizeStep(0);
    await until('30 %', () => c.renderStatus.hud_width_pct === 30 && c.hudSizeText() === 'Size: 30 %');
    const sent = render.received.length;
    [-1, HUD_SIZE_STEPS + 1, 2.5, '3', 0].forEach((step) => c.setHudSizeStep(step));
    assert.strictEqual(render.received.length, sent, 'nothing sent past either end, between steps or for the same step');
    await until('each one saved', () => patch.received.filter((m) => m.cmd === 'hud-size').map((m) => m.hud_width_pct).join() === '60,85,100,30');
    c.close();
    assert.deepStrictEqual([c.hudSizeText(), c.hudSizeStep()], ['Size: —', null], 'nothing known while closed');
});

test('the HUD map size on a HUD that shows 85 % at the widest (800x480), or from a render that does not say', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudMax = 85;
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize());
    c.setHudSizeStep(HUD_SIZE_STEPS);
    assert.deepStrictEqual([c.hudSizeText(), c.hudSizeStep()], ['Size: 85 % (widest)', 11], 'the last step asks for 85 %, the widest');
    await until('85 % on the render', () => render.hudWidth === 85 && c.renderStatus.hud_width_pct === 85);
    const sent = render.received.length;
    let changes = 0;
    c.on('change', () => changes++);
    c.setHudSizeStep(HUD_SIZE_STEPS - 1);
    assert.strictEqual(render.received.length, sent, 'a step past 85 % at 85 %: nothing sent');
    assert(changes > 0 && c.hudSizeStep() === 11, 'and the slider goes back to 85 %\'s step');
    render.hudMax = null;   /* a render before hud_max_pct */
    c.setHudSizeStep(6);
    await until('60 %', () => render.hudWidth === 60 && c.hudSizeText() === 'Size: 60 %');
    c.setHudSizeStep(HUD_SIZE_STEPS);
    await until('85 % again', () => render.hudWidth === 85 && c.hudSizeStep() === 11 && c.hudSizeText() === 'Size: 85 % (widest)');
    await until('saved as sent', () => patch.received.filter((m) => m.cmd === 'hud-size').map((m) => m.hud_width_pct).join() === '85,60,85');
    c.close();
});

test('the HUD map size before the render knows its HUD\'s: shown as saved, at most 85 % asked', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudMax = 0;   /* a render that says once its HUD map's feed has the HUD's size */
    render.hudWidth = 100;   /* saved on the F Series HUD */
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize());
    assert.deepStrictEqual([c.hudSizeText(), c.hudSizeStep()], ['Size: 100 %', HUD_SIZE_STEPS], 'as saved, at the slider\'s end');
    c.setHudSizeStep(HUD_SIZE_STEPS - 1);
    await until('85 %', () => render.hudWidth === 85 && c.hudSizeStep() === 11);
    assert.deepStrictEqual(patch.received.filter((m) => m.cmd === 'hud-size').map((m) => m.hud_width_pct), [85], 'saved as sent');
    c.close();
});

test('stored settings wider than the render\'s HUD shows: the render showing its widest shows them, nothing sent again', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.cluster = 1;
    const stored = { cluster: 1, hud: 1, hud_width_pct: 100, hud_offset_x: 0, hud_offset_y: 0 };
    for (const [max, width] of [[85, 85], [null, 85], [0, 100], [100, 100]]) {
        Object.assign(render, { hudMax: max, hudWidth: width, hudX: 0, hudY: 0 });
        const c = control();
        c.open();
        await until('connected', () => c.connectedRender() && c.connectedPatch());
        await until('the render\'s status', () => c.renderStatus && c.renderStatus.hud_width_pct === width);
        const sent = render.received.length, at = Date.now();
        await c.showStored(stored, false);
        assert(Date.now() - at < 500 && render.received.length === sent,
            `hud_max_pct ${max}, ${width} % shown: shown at once, nothing sent (${render.received.length - sent} sent)`);
        c.close();
    }
    Object.assign(render, { hudMax: 100, hudWidth: 85 });
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    await until('the render\'s status', () => c.renderStatus && c.renderStatus.hud_width_pct === 85);
    await c.showStored(stored, false);
    assert.strictEqual(render.hudWidth, 100, 'on the F Series HUD, 85 % shown for 100 % stored: 100 % sent');
    c.close();
});

test('a driver profile changed while the F Series HUD still holds the map to 85 %: a render that says what was asked gets the new 100 %', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.cluster = 1;
    /* the first ~10 s on the F40: the HUD's feed still has the 800x480 hello, so the widest is 85 %;
     * the previous driver asked 85 %, the new one saved 100 % */
    Object.assign(render, { hudMax: 85, hudWidth: 85, hudX: 0, hudY: 0, asked: { w: 85, x: 0, y: 0 } });
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    await until('the render\'s status', () => c.renderStatus && c.renderStatus.hud_width_asked === 85);
    await c.showStored({ cluster: 1, hud: 1, hud_width_pct: 100, hud_offset_x: 0, hud_offset_y: 0 }, false);
    assert.strictEqual(render.asked.w, 100, '100 % sent, though 85 % is shown either way for now');
    assert.strictEqual(render.hudWidth, 85, 'still held to 85 % until the HUD\'s move');
    const sent = render.received.length, at = Date.now();
    await c.showStored({ cluster: 1, hud: 1, hud_width_pct: 100, hud_offset_x: 0, hud_offset_y: 0 }, false);
    assert(Date.now() - at < 500 && render.received.length === sent, 'asked already: shown at once, nothing sent again');
    c.close();
});

test('moving the HUD map up or down at 100 % on the F Series HUD keeps the side place asked for 85 %', async (render, patch) => {
    render.hud = 1;
    Object.assign(patch.map, { hud: 1, hud_width_pct: 100, hud_offset_x: 36 });
    /* 100 %: no room sideways, the 36 px right asked for 85 % kept by the render */
    Object.assign(render, { hudMax: 100, hudWidth: 100, hudX: 0, hudY: 0, hudMaxX: 0, asked: { w: 100, x: 36, y: 0 } });
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize() && c.renderStatus.hud_x_asked === 36);
    assert.strictEqual(c.hudPositionText(), 'Position: Centre', 'where it is');
    c.moveHud('down');
    await until('moved down', () => c.renderStatus.hud_y === 10);
    assert.deepStrictEqual(render.asked, { w: 100, x: 36, y: 10 }, 'the side place as asked, kept');
    await until('saved with it', () => { const p = patch.received.filter((m) => m.cmd === 'hud-pos').slice(-1)[0]; return p && p.hud_x === 36 && p.hud_y === 10; });
    await until('nothing waits as asked', () => c.hudPositionText() === 'Position: 10 px down');
    c.close();
});

test('at 100 % on the F Series HUD: no room sideways, Move left and right greyed and sending nothing; Centre clears the side place asked', async (render, patch) => {
    render.hud = 1;
    Object.assign(patch.map, { hud: 1, hud_width_pct: 100, hud_offset_x: 36 });
    Object.assign(render, { hudMax: 100, hudWidth: 100, hudX: 0, hudY: 0, hudMaxX: 0, asked: { w: 100, x: 36, y: 0 } });
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize() && c.renderStatus.hud_x_asked === 36);
    assert.deepStrictEqual(['left', 'right', 'up', 'down'].map((d) => c.canMoveHud(d)), [false, false, true, true], 'sideways greyed');
    const sent = render.received.length;
    c.moveHud('right'); c.moveHud('left');
    assert.strictEqual(render.received.length, sent, 'nothing sent sideways');
    assert(c.canCentreHud(), 'Centre offered: the side place asked is not the centre');
    c.centreHud();
    await until('centred as asked', () => render.asked.x === 0 && render.asked.y === 0 && !c.canCentreHud());
    c.setHudSizeStep(11);
    await until('85 %', () => c.renderStatus.hud_width_pct === 85);
    assert(c.canMoveHud('left') && c.canMoveHud('right'), 'sideways again below the whole width');
    c.close();
});

test('a press toward the edge the HUD holds the map at keeps the place asked; a press the other way moves it at once', async (render, patch) => {
    render.hud = 1;
    Object.assign(patch.map, { hud: 1, hud_width_pct: 85, hud_offset_x: 50 });
    /* asked 50 px right, held at 36 */
    Object.assign(render, { hudMax: 100, hudWidth: 85, hudX: 36, hudY: 0, hudMaxX: 36, asked: { w: 85, x: 50, y: 0 } });
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize() && c.renderStatus.hud_x_asked === 50);
    const sent = render.received.length;
    c.moveHud('right'); c.moveHud('right');
    assert.strictEqual(render.received.length, sent, 'toward the edge it is held at: nothing sent, the 50 px asked kept');
    c.moveHud('left');
    await until('moved left at once', () => c.renderStatus.hud_x === 26 && render.asked.x === 26);
    await until('saved', () => { const p = patch.received.filter((m) => m.cmd === 'hud-pos').slice(-1)[0]; return p && p.hud_x === 26; });
    c.close();
});

test('the HUD map over BMW\'s pop-ups: gives way by default; a flip goes to the render and patchd, the render\'s status shows it; ' +
    'greyed while the HUD is off and for a render without it', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('the HUD off', () => c.renderStatus && c.hudOn() === false);
    assert.deepStrictEqual([c.hudKeepShown(), c.canKeepHud()], [false, false], 'giving way, greyed while the HUD is off');
    c.toggleHudKeep();
    render.hud = 1; patch.map.hud = 1;
    render.announce(render.state, render.reason);
    await until('on', () => c.canKeepHud());
    assert.strictEqual(render.received.filter((m) => m.hud_keep_shown !== undefined).length, 0, 'nothing sent while greyed');
    c.toggleHudKeep();
    await until('kept shown', () => c.hudKeepShown() === true && render.hudKeep === 1);
    await until('saved', () => patch.map.hud_keep_shown === 1);
    c.toggleHudKeep();
    await until('gives way again', () => c.hudKeepShown() === false && patch.map.hud_keep_shown === 0);
    assert.deepStrictEqual(render.received.filter((m) => m.hud_keep_shown !== undefined), [{ cmd: 'hud', hud_keep_shown: '1' }, { cmd: 'hud', hud_keep_shown: '0' }]);
    assert.deepStrictEqual(patch.received.filter((m) => m.cmd === 'hud-keep-shown'), [{ cmd: 'hud-keep-shown', on: 1 }, { cmd: 'hud-keep-shown', on: 0 }]);
    render.hudKeep = null;
    render.announce(render.state, render.reason);
    await until('a render without it', () => c.hudKeepShown() === null && !c.canKeepHud());
    c.close();
});

test('an asked HUD size the render does not show: the render\'s own after a moment, at once on a render reconnect; ' +
    'the same step taken again', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudWidth = 50; patch.map.hud_width_pct = 50;
    const c = control();
    c.open();
    await until('on', () => c.renderStatus && c.canChangeHudSize() && c.hudSizeText() === 'Size: 50 %');
    /* a render that takes no size */
    const take = render._onCommand.bind(render);
    render._onCommand = (msg) => (msg.cmd === 'hud' && msg.hud_width_pct !== undefined ? render.received.push(msg) : take(msg));
    const asked = () => render.received.filter((m) => m.cmd === 'hud' && m.hud_width_pct !== undefined).length;
    c.setHudSizeStep(6);
    assert.strictEqual(c.hudSizeText(), 'Size: 60 %', 'shown at once');
    await until('the render\'s own again', () => c.hudSizeText() === 'Size: 50 %');
    c.setHudSizeStep(6);
    assert.strictEqual(c.hudSizeText(), 'Size: 60 %');
    await until('the same step taken again', () => asked() === 2);
    let t0 = Date.now();
    render.dropClients();
    await until('the render reconnecting: nothing asked kept', () => c.hudSizeText() === 'Size: —');
    assert(Date.now() - t0 < 250, 'at once, not after the wait');
    await until('the render\'s own after it reconnects', () => c.hudSizeText() === 'Size: 50 %');
    c.setHudSizeStep(6);
    await until('taken again after the reconnect', () => asked() === 3);
    c.close();
    assert.deepStrictEqual([c.hudSizeText(), c.hudSizeStep()], ['Size: —', null], 'nothing asked kept while closed');
});

test('the HUD map position: 10 px a press each way, Centre back; the render moves it and patchd saves it', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender() && c.connectedPatch());
    render.stream(true);
    await until('on', () => c.renderStatus && c.canChangeHudSize());
    assert.strictEqual(c.hudPositionText(), 'Position: Centre');
    assert(!c.canCentreHud(), 'Centre greyed while centred');
    c.moveHud('right'); c.moveHud('right'); c.moveHud('up');
    await until('moved', () => c.renderStatus.hud_x === 20 && c.renderStatus.hud_y === -10);
    assert.strictEqual(c.hudPositionText(), 'Position: 20 px right, 10 px up');
    assert(c.canCentreHud());
    c.moveHud('down'); c.moveHud('down'); c.moveHud('left');
    await until('moved back past the centre', () => c.renderStatus.hud_x === 10 && c.renderStatus.hud_y === 10);
    await until('saved', () => { const p = patch.received.filter((m) => m.cmd === 'hud-pos').slice(-1)[0]; return p && p.hud_x === 10 && p.hud_y === 10; });
    c.centreHud();
    await until('centred', () => c.renderStatus.hud_x === 0 && c.renderStatus.hud_y === 0);
    assert.strictEqual(c.hudPositionText(), 'Position: Centre');
    for (let i = 0; i < 50; i++) c.moveHud('left');
    await until('held at the limit', () => c.renderStatus.hud_x === -400);
    /* the render holds the map inside the HUD: past its edge, the place it reports */
    render.hudMaxX = 60;
    c.centreHud();
    await until('centred again', () => c.renderStatus.hud_x === 0);
    for (let i = 0; i < 9; i++) c.moveHud('right');
    assert.strictEqual(c.hudPositionText(), 'Position: 90 px right', 'as asked at first');
    await until('as far as it goes', () => c.hudPositionText() === 'Position: 60 px right');
    c.moveHud('left');
    await until('the next press moves it back at once', () => c.renderStatus.hud_x === 50);
    c.close();
});

test('a page opened while the map is up reads it, again after closing', async (render, patch) => {
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');
    const c = control();
    c.open();
    await until('showing', () => c.mapText() === `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`);
    c.close();
    await until('closed', () => render._clients.size === 0);
    c.open();
    await until('showing again', () => c.mapText() === `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`);
    c.close();
});

test('watching: the map\'s line from the render\'s status file and patchd, no render connection; open() takes the control socket, ' +
    'watch() gives it back', async (render, patch) => {
    render.useStatusFile(SFILE);
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');
    const c = control();
    c.watch();
    await until('working, from the file', () => c.summary() === 'Cluster map: Working' && c.statusText() === 'Status: Patched');
    assert.strictEqual(render.connections, 0, 'no connection to the render\'s control socket');
    assert(c.watching() && !c.isOpen() && !c.connectedRender() && c.connectedPatch(), 'patchd\'s socket alone');
    assert.strictEqual(c.mapText(), `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`, 'the render\'s words, from its file');
    assert.strictEqual(c.canChooseShownOn(), false, 'no render setting while watching');
    c.toggleGuidance();
    c.showOn('hud');
    c.setMirror('carplay');
    c.takeSnapshot();
    c.nextTurnCard();
    await sleep(80);
    assert.deepStrictEqual(render.received, [], 'nothing sent to the render while watching');
    assert.strictEqual(c.summary(), 'Cluster map: Working', 'nothing asked shows');
    render.stream(false);
    await until('a change in the file shows', () => c.summary() === 'Cluster map: Waiting for the map — open it in CarPlay');
    c.open();
    await until('open(): the control socket', () => c.connectedRender() && render.connections === 1 && c.renderStatus && c.renderStatus.state === 'idle');
    assert(!c.watching() && c.isOpen(), 'the file no longer read');
    c.watch();
    await until('watch() again: the socket given back', () => render._clients.size === 0 && !c.connectedRender());
    render.stream(true);
    await until('from the file again', () => c.summary() === 'Cluster map: Working');
    assert.strictEqual(render.connections, 1, 'no new connection while watching');
    c.close();
    assert(!c.watching() && !c.connectedPatch(), 'closed: neither');
    render.stream(false);
    await sleep(80);
    assert.strictEqual(c.renderStatus, null, 'the file not read once closed');
});

test('watch() after open() with a map setting still waiting for its driver profile\'s check (Back from More): it goes to the ' +
    'render and patchd, then the control socket is given back; nothing new is taken or sent meanwhile', async (render, patch) => {
    render.useStatusFile(SFILE);
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.mirror = { mode: 'carplay', crop: 'map', fps: 10, state: 'showing', source: 'mirror', tune: true, zoom: 1, dx: 1, dy: 0 };
    render.snapshot = { state: 'none' };
    render.hudTurn = 0;
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');
    patch.current = 'p1';
    patch.own.p1 = Object.assign({}, patch.map);
    const c = control();
    let checks = 0;
    /* a driver profile with its own settings, read again before each write in 150 ms */
    c.setWriteTarget(() => ({ profile: 'p1', own: 1 }), () => {
        checks++;
        return sleep(150).then(() => true);
    });
    c.open();
    await until('open', () => c.connectedRender() && c.connectedPatch() && c.shownOn() === 'cluster' && c.mirrorMode() === 'carplay' &&
        c.canResetMirrorTune() && c.canSetHudTurnCard() && c.canChooseShownOn());
    c.showOn('both');
    c.watch();
    assert(!c.isOpen() && !c.watching() && c.connectedRender(), 'the control socket kept while the setting waits');
    assert.deepStrictEqual([c.canChooseShownOn(), c.canSetHudTurnCard()], [false, false], 'nothing new to ask of the render');
    c.showOn('hud');
    c.toggleGuidance();
    c.toggleHudTurnCard();
    c.nextTurnCard();
    c.showTurnCardExample();
    c.setMirror('off');
    assert.strictEqual(c.mirrorMode(), 'carplay', 'the copy\'s choice not taken');
    c.nextMirrorCrop();
    c.zoomMirror(1);
    c.shiftMirror('up');
    c.resetMirrorTune();
    c.nextMirrorFps();
    c.testMirror();
    c.takeSnapshot();
    await until('the setting sent, then the socket given back', () => render._clients.size === 0 && !c.connectedRender() && c.watching());
    assert.deepStrictEqual(render.received, [{ cmd: 'hud', on: '1' }], 'the render: the setting asked on More, nothing else');
    assert.deepStrictEqual(patch.received.filter((m) => m.cmd === 'hud' || m.cmd === 'cluster'), [{ cmd: 'hud', on: 1, profile: 'p1', own: 1 }],
        'patchd saves it for the driver');
    assert.strictEqual(checks, 1, 'one check, for it');
    await until('saved', () => patch.map.hud === 1 && patch.map.cluster === 1);
    await until('the map\'s state from the file', () => c.renderStatus && c.renderStatus.hud === 1 && c.shownOn() === 'both');
    c.close();
});

test('watch() after open() with a setting waiting: open() meanwhile keeps the control socket, a second watch() waits as well, ' +
    'close() drops it', async (render, patch) => {
    render.useStatusFile(SFILE);
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');
    patch.current = 'p1';
    patch.own.p1 = Object.assign({}, patch.map);
    const c = control();
    c.setWriteTarget(() => ({ profile: 'p1', own: 1 }), () => sleep(150).then(() => true));
    c.open();
    await until('open', () => c.connectedRender() && c.connectedPatch() && c.shownOn() === 'cluster' && c.canChooseShownOn());
    c.showOn('both');
    c.watch();
    c.open();
    await until('sent', () => render.hud === 1);
    await sleep(100);
    assert(c.isOpen() && !c.watching() && c.connectedRender() && render.connections === 1 && render._clients.size === 1,
        'More shown again before the check ended: its connection kept');
    await until('its settings', () => c.canChooseShownOn() && c.shownOn() === 'both');
    c.showOn('cluster');
    c.watch();
    c.watch();
    assert(!c.watching() && c.connectedRender(), 'the Logs page meanwhile: the file not read before the socket is given back');
    await until('sent, then given back', () => render.hud === 0 && render._clients.size === 0 && c.watching());
    await until('the map\'s state from the file', () => c.renderStatus && c.renderStatus.hud === 0 && c.shownOn() === 'cluster');
    c.open();
    await until('open again', () => c.connectedRender() && c.canChooseShownOn());
    c.showOn('both');
    c.watch();
    c.close();
    await sleep(300);
    assert(!c.watching() && !c.connectedRender() && !c.connectedPatch() && c.renderStatus === null, 'hidden meanwhile: closed, no file read');
    assert.strictEqual(render.hud, 0, 'what waited goes with the page, as before');
});

test('patchd\'s answer to a setting from More after the control socket is given back: kept for no later open(), which sends ' +
    'the render nothing over a change made meanwhile', async (render, patch) => {
    render.useStatusFile(SFILE);
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');
    patch.saveMs = 100;
    const c = control();
    c.open();
    await until('open', () => c.connectedRender() && c.connectedPatch() && c.shownOn() === 'cluster' && c.canChooseShownOn());
    c.showOn('both');
    c.watch();
    await until('sent, then given back', () => render.hud === 1 && render._clients.size === 0 && c.watching());
    /* patchd answers with the settings it stored once the socket is given back */
    await sleep(250);
    assert.strictEqual(patch.map.hud, 1, 'saved');
    /* another app (Cat Clusters' Map) turns the HUD map off meanwhile, and patchd stores it */
    await new Promise((resolve) => {
        const s = net.connect(RSOCK, () => {
            s.write(`${JSON.stringify({ cmd: 'hud', on: '0' })}\n`);
            setTimeout(() => { s.end(); resolve(); }, 50);
        });
    });
    patch.map = Object.assign({}, patch.map, { hud: 0 });
    await until('the HUD map off, from the file', () => render.hud === 0 && c.renderStatus && c.renderStatus.hud === 0);
    render.received = [];
    c.open();
    await until('More again', () => c.connectedRender() && c.canChooseShownOn());
    await sleep(150);
    assert.deepStrictEqual(render.received, [], 'nothing pushed over the change made meanwhile');
    assert.strictEqual(render.hud, 0, 'the HUD map stays off');
    assert.strictEqual(c.shownOn(), 'cluster', 'as the render shows it');
    c.close();
});

test('a setting from More patchd refuses while the next one still waits for its driver profile\'s check (Back from More): the ' +
    'render to the settings patchd has stored, through the control socket still held', async (render, patch) => {
    render.useStatusFile(SFILE);
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    /* the render shows the HUD map, patchd has the cluster alone stored, for another driver profile than the page's */
    render.hud = 1;
    render.stream(true);
    await until('fake showing', () => render.state === 'showing');
    patch.current = 'p2';
    patch.own.p2 = Object.assign({}, patch.map, { hud: 0 });
    const c = control();
    c.setWriteTarget(() => ({ profile: 'p1', own: 1 }), () => sleep(150).then(() => true));
    c.open();
    await until('open', () => c.connectedRender() && c.connectedPatch() && c.shownOn() === 'both' && c.canChangeHudSize());
    c.setHudSizeStep(6);
    c.setHudSizeStep(7);
    c.watch();
    await until('both sent, then given back', () => patch.received.filter((m) => m.cmd === 'hud-size').length === 2 &&
        render._clients.size === 0 && c.watching());
    assert(render.received.some((m) => m.cmd === 'hud' && m.on === '0'), 'the first refusal put right while the socket was held');
    assert.strictEqual(render.hud, 0, 'the render on the settings patchd has stored');
    c.close();
});

test('watching: no status file, one without a status and a showing status not written again for 10 s read as a render not ' +
    'reachable; an older status of another state as it says', async (render, patch) => {
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    const c = control({ uptime: () => 3600 });
    const noLink = 'Cluster map: No link to Cluster renderer — update it in the Store';
    c.watch();
    await until('no file', () => c.statusText() === 'Status: Patched' && c.summary() === noLink);
    const status = (state, reason) => JSON.stringify({ ev: 'status', state, target: 'sail', page: state === 'showing' ? RENDER_PAGE : null,
        reason, cluster: 1, hud: 0, hud_state: 'off' });
    fs.writeFileSync(SFILE, status('showing', RENDER_FPS));
    await until('a fresh showing status', () => c.summary() === 'Cluster map: Working');
    const old = (Date.now() - 11000) / 1000;
    fs.utimesSync(SFILE, old, old);
    await until('not written again for 10 s', () => c.summary() === noLink && c.renderStatus === null);
    fs.writeFileSync(SFILE, status('showing', RENDER_FPS));
    await until('written again', () => c.summary() === 'Cluster map: Working');
    fs.writeFileSync(SFILE, '{"ev":"log","line":"x"}');
    await until('no status in it', () => c.summary() === noLink);
    fs.writeFileSync(SFILE, 'not json');
    await sleep(80);
    assert.strictEqual(c.summary(), noLink, 'not a status either');
    fs.writeFileSync(SFILE, status('idle', ''));
    fs.utimesSync(SFILE, old, old);
    await until('an older idle status: as it says', () => c.summary() === 'Cluster map: Waiting for the map — open it in CarPlay');
    fs.unlinkSync(SFILE);
    await until('the file gone again', () => c.summary() === noLink);
    c.close();
});

test('Starting map while the render is mapping', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender());
    patch.announce('patched', 'high', null);
    render.announce('starting', null);
    await until('starting', () => c.mapText() === 'Cluster map: Starting…');
    c.close();
});

test('a frozen stream: the map line says so', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedRender());
    patch.announce('patched', 'high', null);
    render.announce('frozen', "the phone's cluster stream froze");
    await until('frozen', () => c.mapText() === 'Cluster map: Frozen');
    c.close();
});

test('CarPlay\'s Remove patch button reverts', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.announce('patched', 'high', null);
    await until('patched', () => c.statusText() === 'Status: Patched');
    c.disableMap();
    await until('reverting', () => c.statusText() === 'Status: Removing patch…');
    assert.strictEqual(patch.count('revert'), 1);
    await until('original', () => c.statusText() === 'Status: Not patched');
    c.close();
});

test('status line on the link-up change, before the first patch status', async (render, patch) => {
    const c = control();
    /* The page renders on every change. The link-up change fires with the last
     * patch status cleared and the new one not yet arrived. */
    const seen = [];
    c.on('change', () => seen.push(c.statusText()));
    c.open();
    await until('connected', () => c.connectedPatch());
    assert(seen.includes('Status: Connecting…') && !seen.some((l) => /enable|reboot/i.test(l)),
        `status lines rendered on change: ${JSON.stringify(seen)}`);
    c.close();
});

test('extra status fields are ignored; an unrecognised state is not shown as patched', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch() && c.connectedRender());
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', selfstart: 'patched', edits: [1, 2, 3, 4] });
    await until('patched', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    /* e.g. a binary patched before the self-start edit, reported under a new state name */
    patch._broadcast({ ev: 'status', state: 'partial', panel: 'high', mode: 'udp' });
    await until('needs enable', () => c.statusText() === 'Status: Partly patched');
    /* written but deferred to the next head-unit start: show the restart-needed
     * line with the daemon's reason, not "enable" */
    patch._broadcast({ ev: 'status', state: 'unknown', panel: 'high', mode: 'udp', carplay: 'deferred', reason: 'patch written; takes effect at the next head-unit start' });
    await until('restart needed', () => c.statusText() === 'Status: Patched after restart');
    /* patched onto another sink by an older app: the stream never reaches the
     * render, so CarPlay's Patch button is prompted instead of the render line */
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'udp' });
    await until('update capture', () => c.statusText() === 'Status: Update needed');
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', res: '720x320' });
    await until('update resolution', () => c.statusText() === 'Status: Update needed');
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', res: '1088x480' });
    await until('patched avb', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    c.close();
});

test('a safe area other than the daemon\'s default prompts CarPlay\'s Patch button, which writes the default', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch() && c.connectedRender());
    /* 1088x480 with the whole frame as the safe area: the guidance banner
     * lands under the gauges, so CarPlay's Patch button is prompted. */
    patch.res = '1088x480';
    patch.safe = '1088x480+0+0';
    patch.announce('patched', 'high', null);
    await until('update safe area', () => c.statusText() === 'Status: Update needed');
    c.enableMap();
    await until('applied', () => patch.count('apply') === 1 && !patch.busy);
    assert.strictEqual(patch.safe, null);
    await until('current', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    /* A daemon that omits safe (before the safe area) is taken as current. */
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', res: '1088x480' });
    await until('older daemon', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone' && c.patchStatus.safe === undefined);
    /* Any safe area the daemon reports is not its default (504x368 at 286,72 of
     * earlier releases, 0.10.6's, a custom one): its Patch button is prompted and
     * writes the default, which the daemon reports as none. */
    let applies = 1;
    for (const other of ['504x368+286+72', '476x306+306+72', '8x368+534+72']) {
        patch.safe = other;
        patch.announce('patched', 'high', null);
        await until(other + ' safe area', () => c.statusText() === 'Status: Update needed');
        c.enableMap();
        applies++;
        await until('applied again', () => patch.count('apply') === applies && !patch.busy);
        assert.strictEqual(patch.safe, null);
        await until('current again', () => c.statusText() === 'Status: Patched');
    }
    c.close();
});

test('a patch with the URLs the phone is asked for in an earlier release\'s form prompts CarPlay\'s Patch button, which writes them', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch() && c.connectedRender());
    patch.res = SIZE;
    patch.safe = null;
    patch.mapurl = 'outdated';
    patch.announce('patched', 'high', null);
    await until('update map URL', () => c.statusText() === 'Status: Update needed' && c.canEnable());
    c.enableMap();
    await until('applied', () => patch.count('apply') === 1 && !patch.busy);
    await until('current', () => c.statusText() === 'Status: Patched' && !c.canEnable());
    /* The map alone, a build without the edits, and one where they are stock, are current. */
    for (const m of ['map', null, 'off']) {
        patch.mapurl = m;
        patch.announce('patched', 'high', null);
        await until('current with ' + m, () => c.patchStatus.mapurl === m && c.statusText() === 'Status: Patched' && !c.canEnable());
    }
    c.close();
});

test('installed, before the head-unit start: the marker shows the pending patch, no buttons', async () => {
    /* The install wrote the patch; the daemon starts at the next head-unit
     * start, so only its marker says so. */
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply', reason: 'patch written; takes effect at the next head-unit start' }) + '\n');
    const c = control();
    c.open();
    await until('patch absent', () => c.patch.link === 'absent');
    assert.strictEqual(c.statusText(), 'Status: Patched after restart');
    assert.strictEqual(c.canEnable(), false);
    assert.strictEqual(c.canDisable(), false);
    assert.strictEqual(c.restartNeeded(), false, 'no daemon to reboot through');
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'revert' }) + '\n');
    assert.strictEqual(c.statusText(), 'Status: Removed after restart');
    fs.unlinkSync(PENDING);
    assert.strictEqual(c.statusText(), 'Status: Unavailable');
    c.close();
});

test('a pending apply from the daemon: its line, a restart, Patch greyed and Remove patch offered; a pending removal greys both', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.pending = 'apply';
    patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
    await until('pending', () => c.statusText() === 'Status: Patched after restart');
    assert.strictEqual(c.canEnable(), false);
    assert.strictEqual(c.canDisable(), true);
    assert.strictEqual(c.restartNeeded(), true);
    patch.pending = 'revert';
    patch.announce('unknown', null, 'patch removed; the original carplay runs from the next head-unit start', 'deferred');
    await until('removal pending', () => c.statusText() === 'Status: Removed after restart');
    assert.strictEqual(c.canEnable(), false);
    assert.strictEqual(c.canDisable(), false);
    c.requestRestart();
    await until('restarting', () => c.restartText() === 'Restart: In progress');
    c.close();
});

test('CarPlay\'s Patch button only for original, unknown or outdated; CarPlay\'s Remove patch button only for a patch', async (render, patch) => {
    const c = control();
    c.open();
    await until('original', () => c.statusText() === 'Status: Not patched');
    assert.deepStrictEqual([c.canEnable(), c.canDisable()], [true, false], 'original');
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', res: SIZE, safe: null });
    await until('patched', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    assert.deepStrictEqual([c.canEnable(), c.canDisable()], [false, true], 'patched');
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'mid', mode: 'avb', res: null, safe: null });
    await until('outdated', () => c.statusText() === 'Status: Update needed');
    assert.deepStrictEqual([c.canEnable(), c.canDisable()], [true, true], 'outdated patch');
    patch._broadcast({ ev: 'status', state: 'unknown', panel: 'high', reason: 'self-start edit missing (older patch); CarPlay\'s Patch button applies it' });
    await until('unknown', () => c.statusText() === 'Status: Partly patched');
    assert.deepStrictEqual([c.canEnable(), c.canDisable()], [true, true], 'unknown');
    patch._broadcast({ ev: 'status', state: 'busy', reason: 'applying' });
    await until('busy', () => c.statusText() === 'Status: Patching…');
    assert.deepStrictEqual([c.canEnable(), c.canDisable()], [false, false], 'busy');
    c.close();
});

test('a patch turned off with Remove patch reads Removed, and Patch is offered', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.removed = 'user';
    patch.announce('original', null, null);
    await until('removed', () => c.statusText() === 'Status: Removed');
    assert.strictEqual(c.canEnable(), true);
    patch.removed = undefined;
    patch.announce('original', null, null);
    await until('not patched', () => c.statusText() === 'Status: Not patched');
    c.close();
});

test('a conflict the install left alone is shown; CarPlay\'s Patch button stays the user\'s choice except where no Patch gets past it, which shows also while patched', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.conflict = 'carplay.service starts /bin/sh (/etc/systemd/system/carplay.service.d/60-other.conf)';
    patch.announce('original', null, null);
    await until('conflict', () => c.statusText() === 'Status: Changed by another tool');
    assert.strictEqual(c.canEnable(), true);
    for (const [conflict, text] of [
        ['not patchable: self-start: onSuggestUi call not found', 'Status: Not supported — this CarPlay version'],
        ['not supported on this car (KI_KOMBI_VARIANT 0: no cluster display is coded)', 'Status: Not supported — no cluster display'],
        ['not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)', 'Status: Not supported — this cluster'],
        ['built in on this cluster (KI_KOMBI_VARIANT 9: CarPlay and Android Auto stream the cluster map themselves)', 'Status: Built in'],
        ['built in on this cluster (KI_KOMBI_VARIANT 10: CarPlay and Android Auto stream the cluster map themselves)', 'Status: Built in'],
        ['not supported on this car (kombi nicht_aktiv: no cluster display is coded)', 'Status: Not supported — no cluster display'],
        ['not supported on this cluster (kombi high_35up; the map is made for high_4_1)', 'Status: Not supported — this cluster'],
        ['not supported on this cluster (kombi unexpected; the map is made for high_4_1)', 'Status: Not supported — this cluster'],
        ['built in on this cluster (kombi ic_box_high: CarPlay and Android Auto stream the cluster map themselves)', 'Status: Built in'],
        ['built in on this cluster (kombi ic_box_mid: CarPlay and Android Auto stream the cluster map themselves)', 'Status: Built in']]) {
        for (const state of ['unknown', 'original', 'patched']) {
            patch.conflict = conflict;
            patch.announce(state, state === 'patched' ? 'high' : null, null);
            await until(text + ' ' + state, () => c.statusText() === text && !c.canEnable());
        }
    }
    patch.conflict = null;
    patch.announce('original', null, null);
    await until('not patched', () => c.statusText() === 'Status: Not patched');
    patch.conflict = 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)';
    patch.announce('error', null, 'the patch in memory could not be planned (planned for KI_KOMBI_VARIANT 7, the car reads 4)');
    await until('failed with an unsupported conflict', () => c.statusText() === 'Status: Not supported — this cluster' && !c.canEnable());
    patch.conflict = 'in-memory plan unusable: variant: slot 4 is not OTHER';
    patch.announce('unknown', null, null);
    await until('unusable plan', () => c.statusText() === 'Status: Failed — press Patch to try again' && c.canEnable());
    c.close();
});

test('head-unit software without vsomeip 3: not supported in both sections, no Patch', async (render, patch) => {
    const NOT = 'not supported on this car (head unit: software without vsomeip 3 is not supported (no libvsomeip3.so.3))';
    render.hide = null;
    render.guideDisabled = 1;
    render.hud = null;
    const c = control();
    c.open();
    await until('connected', () => c.aa() && c.connectedRender());
    render.announce('unsupported', NOT);
    patch.conflict = NOT;
    patch.aa = { state: 'original', density: 180, densities: [150, 400, 10], conflict: NOT };
    patch.announce('original', null, null);
    await until('not supported', () => c.statusText() === 'Status: Not supported on this head unit' && c.aaStatusText() === 'Status: Not supported on this head unit');
    assert.deepStrictEqual([c.canEnable(), c.canDisable(), c.canEnableAa(), c.canDisableAa()], [false, false, false, false]);
    assert.strictEqual(c.mapText(), 'Cluster map: Off');
    c.close();
});

test('a head unit that refuses the tool: not supported in both sections, also patched or with an apply pending; no Patch, zoom or card; the map unavailable; the turn box and the HUD greyed', async (render, patch) => {
    const NOT = 'not supported on this car (head unit: unknown variant is not supported (no hwvariant= on the kernel command line))';
    const D = [150, 400, 10];
    render.hide = null;
    render.guideDisabled = 1;
    render.hud = null;
    const c = control();
    c.open();
    await until('connected', () => c.aa() && c.connectedRender());
    render.announce('unsupported', NOT);
    patch.conflict = NOT;
    patch.aa = { state: 'original', density: 180, densities: D, conflict: NOT };
    patch.announce('original', null, null);
    await until('not supported', () => c.statusText() === 'Status: Not supported on this head unit' && c.aaStatusText() === 'Status: Not supported on this head unit');
    assert.deepStrictEqual([c.canEnable(), c.canDisable(), c.canEnableAa(), c.canDisableAa()], [false, false, false, false]);
    assert.strictEqual(c.mapText(), 'Cluster map: Off');
    assert.strictEqual(c.hideGuidance(), null, 'the turn box row is greyed');
    /* A patch still on disk until boot recovery restores it: still not
     * supported, Remove patch offered, the map unavailable. */
    patch.res = SIZE;
    patch.safe = null;
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, densities: D, conflict: NOT };
    patch.announce('patched', 'high', null);
    await until('patched, not supported', () => c.mapText() === 'Cluster map: Unavailable');
    assert.deepStrictEqual([c.statusText(), c.aaStatusText()], ['Status: Not supported on this head unit', 'Status: Not supported on this head unit']);
    assert.deepStrictEqual([c.canEnable(), c.canDisable(), c.canEnableAa(), c.canDisableAa()], [false, true, false, true]);
    assert.deepStrictEqual([c.canZoom(-ZOOM_STEP), c.canZoom(ZOOM_STEP), c.canToggleCard()], [false, false, false]);
    /* A patch written before, waiting for the start that boot recovery
     * removes it at: not supported, the restart still offered. */
    patch.pending = 'apply';
    patch.aa = { state: 'unknown', pending: 'apply', aapd: 'deferred', density: 180, densities: D, conflict: NOT };
    patch.announce('unknown', null, null, 'deferred');
    await until('pending, not supported', () => c.canRestart());
    assert.deepStrictEqual([c.statusText(), c.aaStatusText()], ['Status: Not supported on this head unit', 'Status: Not supported on this head unit']);
    patch.pending = null;
    assert.strictEqual(c.hudText(), 'HUD map: Unavailable');
    assert.deepStrictEqual([c.canChooseShownOn(), c.canChangeHudSize(), c.canCentreHud()], [false, false, false],
        'the choice and the HUD rows greyed');
    c.enableMap();
    c.toggleGuidance();
    c.showOn('hud');
    c.setHudSizeStep(6);
    c.moveHud('left');
    await sleep(50);
    assert.strictEqual(patch.count('apply'), 0);
    assert.strictEqual(patch.count('cluster') + patch.count('hud') + patch.count('hud-size') + patch.count('hud-pos'), 0, 'nothing saved');
    assert.deepStrictEqual(render.received, []);
    c.close();
});

test('a patch boot recovery removed says so until its Patch button applies it again', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.recovered = 2;
    patch.announce('original', null, null);
    await until('removed', () => c.statusText() === 'Status: Removed — head unit kept restarting');
    assert.deepStrictEqual([c.canEnable(), c.canDisable()], [true, false]);
    c.enableMap();
    await until('sent', () => patch.received.some((m) => m.cmd === 'apply'));
    patch.recovered = null;
    patch.announce('patched', 'high', null);
    await until('patched', () => c.statusText() === 'Status: Patched');
    patch.aa = { state: 'original', density: 180, densities: [150, 400, 10], recovered: 1 };
    patch.announce('patched', 'high', null);
    await until('aa removed', () => c.aaStatusText() === 'Status: Removed — head unit kept restarting');
    assert.strictEqual(c.canEnableAa(), true);
    patch.aa = { state: 'original', density: 180, densities: [150, 400, 10], recovered: 1, recoveredWhy: 'crash' };
    patch.announce('patched', 'high', null);
    await until('aa removed after a crash', () => c.aaStatusText() === 'Status: Removed — Android Auto crashed');
    assert.strictEqual(c.canEnableAa(), true);
    patch.aa = { state: 'patched', dpi: 180, density: 180, densities: [150, 400, 10] };
    patch.announce('patched', 'high', null);
    await until('aa patched', () => c.aaStatusText() === 'Status: Patched');
    /* aapd restored, its aapd.conf left patched: still the restore */
    patch.aa = { state: 'unknown', density: 180, densities: [150, 400, 10], recovered: 1 };
    patch.announce('patched', 'high', null);
    await until('aa partly', () => c.aaStatusText() === 'Status: Removed — head unit kept restarting');
    assert.strictEqual(c.canEnableAa(), true);
    /* A head unit that refuses the tool, after an earlier restore: not supported first */
    const NOT = 'not supported on this car (head unit: unknown variant is not supported (no hwvariant= on the kernel command line))';
    patch.recovered = 2;
    patch.conflict = NOT;
    patch.aa = { state: 'original', density: 180, densities: [150, 400, 10], recovered: 1, conflict: NOT };
    patch.announce('original', null, null);
    await until('refused first', () => c.statusText() === 'Status: Not supported on this head unit' && c.aaStatusText() === 'Status: Not supported on this head unit');
    assert.deepStrictEqual([c.canEnable(), c.canEnableAa()], [false, false]);
    c.close();
});

test('a deferred patch offers a restart; one press reboots once', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    assert.strictEqual(c.restartNeeded(), false, 'no restart before a deferred patch');
    patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
    await until('restart needed', () => c.restartNeeded());
    assert.strictEqual(c.statusText(), 'Status: Patched after restart');
    c.requestRestart();
    await until('reboot sent', () => patch.count('reboot') === 1);
    await until('restarting', () => c.restartText() === 'Restart: In progress');
    assert.strictEqual(c.restartRequested(), true);
    /* A second press does not send another reboot. */
    c.requestRestart();
    await sleep(50);
    assert.strictEqual(patch.count('reboot'), 1, 'the restart is sent once');
    assert.strictEqual(patch.reboots, 1, 'the daemon reboots once');
    c.close();
});

test('no restart button when carplay restarts at once (never deferred)', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    /* An apply that restarts carplay reports carplay "restarted", never
     * "deferred": the restart is not needed. */
    patch._broadcast({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', res: SIZE, safe: null, carplay: 'restarted' });
    await until('patched', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Waiting for the phone');
    assert.strictEqual(c.restartNeeded(), false);
    c.requestRestart();
    await sleep(50);
    assert.strictEqual(patch.count('reboot'), 0, 'no reboot is sent when none is needed');
    c.close();
});

test('a refused restart reply clears the asked flag so the button returns', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
    await until('restart needed', () => c.restartNeeded());
    /* The daemon refuses this request (a restart is already underway); its
     * reply carries no status, so the deferred state is unchanged. */
    patch._rebooting = true;
    c.requestRestart();
    await until('requested', () => c.restartRequested());
    await until('cleared', () => !c.restartRequested());
    assert.strictEqual(c.restartNeeded(), true, 'still deferred, so the button is offered again');
    assert.strictEqual(patch.reboots, 0, 'the refused request reboots nothing');
    c.close();
});

test('Android Auto: its line per state; Patch, Remove patch and zoom only where they apply, also while a change waits for the restart', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const D = [150, 400, 10];
    const cases = [
        [{ state: 'original', density: 180, densities: D }, 'Status: Not patched', [true, false, false, false]],
        [{ state: 'patched', dpi: 180, diskCard: 'shown', density: 180, densities: D }, 'Status: Patched', [false, true, true, true]],
        [{ state: 'patched', dpi: 400, diskCard: 'shown', density: 400, densities: D }, 'Status: Patched', [false, true, true, false]],
        [{ state: 'unknown', density: 180, densities: D }, 'Status: Partly patched', [true, true, false, false]],
        [{ state: 'original', density: 180, densities: D, removed: 'user' }, 'Status: Removed', [true, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'not supported on this car (KI_KOMBI_VARIANT 0: no cluster display is coded)' }, 'Status: Not supported — no cluster display', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'not patchable: gate: variant check not found' }, 'Status: Not supported — this Android Auto version', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'not supported on this cluster (KI_KOMBI_VARIANT 11; the map is made for KI_KOMBI_VARIANT 7)' }, 'Status: Not supported — this cluster', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'built in on this cluster (KI_KOMBI_VARIANT 9: CarPlay and Android Auto stream the cluster map themselves)' }, 'Status: Built in', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'built in on this cluster (KI_KOMBI_VARIANT 10: CarPlay and Android Auto stream the cluster map themselves)' }, 'Status: Built in', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'not supported on this car (kombi nicht_aktiv: no cluster display is coded)' }, 'Status: Not supported — no cluster display', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'not supported on this cluster (kombi high_35up; the map is made for high_4_1)' }, 'Status: Not supported — this cluster', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'built in on this cluster (kombi ic_box_mid: CarPlay and Android Auto stream the cluster map themselves)' }, 'Status: Built in', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'not supported on this car (head unit: software without vsomeip 3 is not supported (no libvsomeip3.so.3))' }, 'Status: Not supported on this head unit', [false, false, false, false]],
        [{ state: 'patched', dpi: 180, diskCard: 'shown', density: 180, densities: D, removable: true, conflict: 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)' },
            'Status: Not supported — this cluster', [false, true, false, false]],
        [{ state: 'unknown', density: 180, densities: D, conflict: 'in-memory plan unusable: readystart: not located' }, 'Status: Failed — press Patch to try again', [true, true, false, false]],
        [{ state: 'error', reason: 'the patch in memory could not be planned (planned for KI_KOMBI_VARIANT 7, the car reads 4)', density: 180, densities: D,
            conflict: 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)' }, 'Status: Not supported — this cluster', [false, true, false, false]],
        [{ state: 'original', density: 180, conflict: 'aapd.conf not usable: no number SCREENS/KOMBI_DISPLAY/DIMENSIONS/12.3/SA_WIDTHPIXELS' }, 'Status: Changed by another tool', [false, false, false, false]],
        [{ state: 'original', density: 180, conflict: 'aapd.service starts /opt/other/aapd (/etc/systemd/system/aapd.service.d/x.conf)' }, 'Status: Changed by another tool', [false, false, false, false]],
        [{ state: 'absent', conflict: 'no Android Auto on this head unit' }, 'Status: Not supported on this head unit', [false, false, false, false]],
        [{ state: 'unknown', pending: 'apply', aapd: 'deferred', density: 180 }, 'Status: Patched after restart', [false, false, false, false]],
        [{ state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 170, diskCard: 'shown', density: 170, densities: D, runDpi: 180, runCard: 'shown', removable: true },
            'Status: Patched after restart', [false, true, true, true]],
        [{ state: 'unknown', pending: 'revert', aapd: 'deferred', density: 180 }, 'Status: Removed after restart', [true, false, false, false]],
        [{ state: 'busy', reason: 'applying', density: 180 }, 'Status: Patching…', [false, false, false, false]],
        [{ state: 'busy', reason: 'reverting', density: 180 }, 'Status: Removing patch…', [false, false, false, false]],
        [{ state: 'error', reason: 'another change to / is running; try again', density: 180 }, 'Status: Failed — press Patch to try again', [true, true, false, false]],
        [{ state: 'patched', dpi: 180, diskCard: 'shown', density: 170, densities: D, error: 'Command failed' }, 'Status: Failed', [false, true, true, true]],
        [{ state: 'original', density: 180, conflict: 'aapd was modified by something else' }, 'Status: Changed by another tool', [false, false, false, false]],
        [{ state: 'unknown', density: 180, conflict: 'aapd status unreadable: Error: Command failed: …' }, 'Status: Unavailable', [false, true, false, false]],
    ];
    for (const [aa, line, can] of cases) {
        patch.aa = aa;
        patch.announce('patched', 'high', null);
        await until(`${line} ${JSON.stringify(aa)}`, () => JSON.stringify(c.aa()) === JSON.stringify(aa));
        assert.strictEqual(c.aaStatusText(), line);
        assert.deepStrictEqual([c.canEnableAa(), c.canDisableAa(), c.canZoom(-10), c.canZoom(10)], can, line);
    }
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: D };
    patch.announce('patched', 'high', null);
    await until('patched', () => c.canZoom(-10) && !c.aa().error);
    assert.strictEqual(c.zoomText(), 'Zoom: 180 dpi');
    assert.deepStrictEqual([c.cardText(), c.cardHidden()], ["Hide phone's turn card", false]);
    /* Each change waits for the next head-unit start, and the next one is
     * taken meanwhile: that start runs the last. */
    c.zoom(-10);
    await until('zoom sent', () => patch.count('aa-density') === 1);
    await until('zoom waits', () => c.aa().pending === 'apply' && c.aa().dpi === 170 && c.aa().runDpi === 180);
    assert.deepStrictEqual([c.aaStatusText(), c.zoomText(), c.canZoom(-10), c.canToggleCard(), c.canEnableAa(), c.canDisableAa()],
        ['Status: Patched after restart', 'Zoom: 170 dpi (after restart)', true, true, false, true]);
    c.toggleCard();
    await until('card sent', () => patch.count('aa-card') === 1);
    await until('card waits', () => c.aa().pending === 'apply' && c.aa().diskCard === 'hidden' && c.aa().runCard === 'shown');
    c.disableAa();
    await until('revert sent', () => patch.count('aa-revert') === 1);
    await until('removal waits', () => c.aa().pending === 'revert' && c.aa().runDpi === 180);
    assert.deepStrictEqual([c.aaStatusText(), c.canEnableAa(), c.canDisableAa(), c.canZoom(-10), c.canToggleCard()],
        ['Status: Removed after restart', true, false, false, false], 'Patch offered over a waiting removal; Zoom and the card without a planned patch');
    c.enableAa();
    await until('apply sent', () => patch.count('aa-apply') === 1);
    await until('patch waits again', () => c.aa().pending === 'apply' && c.aa().dpi === 170 && c.aa().diskCard === 'hidden');
    patch.aaStart();
    await until('the head-unit start runs the last', () => c.aa().state === 'patched' && !c.aa().pending && c.aa().dpi === 170 &&
        c.aa().diskCard === 'hidden');
    assert.deepStrictEqual(patch.received.filter((m) => /^aa-/.test(m.cmd)),
        [{ cmd: 'aa-density', value: 170 }, { cmd: 'aa-card', value: 'hidden' }, { cmd: 'aa-revert' }, { cmd: 'aa-apply' }]);
    c.close();
    assert.deepStrictEqual([c.zoomText(), c.cardText(), c.cardHidden()], ['Zoom: —', "Hide phone's turn card", false], 'no value while closed');
});

test('Remove patch while something of ours is on disk, pending too; greyed otherwise and while any change runs', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const cases = [
        [{ state: 'unknown', pending: 'apply', carplay: 'deferred', removable: true }, true],
        [{ state: 'unknown', pending: 'revert', carplay: 'deferred', removable: false }, false],
        [{ state: 'patched', removable: true }, true],
        [{ state: 'unknown', removable: true }, true],
        [{ state: 'error', removable: true }, true],
        [{ state: 'original', conflict: 'carplay was modified by something else', removable: true }, true],
        [{ state: 'original', removable: false }, false],
        [{ state: 'original', removable: undefined }, false],
        [{ state: 'patched', removable: undefined }, true],
        [{ state: 'unknown', pending: 'apply', carplay: 'deferred', removable: undefined }, false],
    ];
    for (const [s, can] of cases) {
        patch.pending = s.pending || null;
        patch.conflict = s.conflict || null;
        patch.removable = s.removable;
        patch.announce(s.state, 'high', null, s.carplay);
        await until(JSON.stringify(s), () => c.patchStatus && c.patchStatus.state === s.state && c.patchStatus.removable === s.removable &&
            (c.patchStatus.pending || null) === (s.pending || null));
        assert.strictEqual(c.canDisable(), can, JSON.stringify(s));
    }
    const aaCases = [
        [{ state: 'unknown', pending: 'apply', aapd: 'deferred', density: 180, removable: true }, true],
        [{ state: 'unknown', pending: 'revert', aapd: 'deferred', density: 180, removable: false }, false],
        [{ state: 'patched', dpi: 180, diskCard: 'shown', density: 180, removable: true }, true],
        [{ state: 'original', density: 180, conflict: 'aapd was modified by something else', removable: true }, true],
        [{ state: 'original', density: 180, removable: false }, false],
        [{ state: 'busy', reason: 'applying', density: 180, removable: true }, false],
    ];
    patch.pending = null;
    patch.removable = undefined;
    for (const [aa, can] of aaCases) {
        patch.aa = aa;
        patch.announce('original', null, null);
        await until(JSON.stringify(aa), () => JSON.stringify(c.aa()) === JSON.stringify(aa));
        assert.strictEqual(c.canDisableAa(), can, JSON.stringify(aa));
    }
    patch.aa = { state: 'unknown', pending: 'apply', aapd: 'deferred', density: 180, removable: true };
    patch.announce('original', null, null);
    await until('pending', () => c.canDisableAa());
    c.disableAa();
    await until('revert sent', () => patch.count('aa-revert') === 1);
    c.close();
});

test('Android Auto patched with a conflict patchd refuses changes for: Zoom and the turn card greyed, the conflict named, Remove patch offered', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const D = [150, 400, 10];
    const patched = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: D, removable: true };
    const cases = [
        [null, true, 'Status: Patched', [false, true, true, true, true]],
        ['aapd.service starts /opt/other/aapd (/etc/systemd/system/aapd.service.d/x.conf)', true, 'Status: Changed by another tool', [false, true, false, false, false]],
        ['aapd is another build than our backup', false, 'Status: Changed by another tool', [false, false, false, false, false]],
        ['not supported on this car (KI_KOMBI_VARIANT 0: no cluster display is coded)', true, 'Status: Not supported — no cluster display', [false, true, false, false, false]],
        ['aapd state unreadable: timed out', true, 'Status: Unavailable', [false, true, false, false, false]],
    ];
    for (const [conflict, removable, line, can] of cases) {
        const aa = Object.assign({}, patched, { removable }, conflict ? { conflict } : {});
        patch.aa = aa;
        patch.announce('patched', 'high', null);
        await until(`${conflict}`, () => JSON.stringify(c.aa()) === JSON.stringify(aa));
        assert.strictEqual(c.aaStatusText(), line, `${conflict}`);
        assert.deepStrictEqual([c.canEnableAa(), c.canDisableAa(), c.canZoom(-10), c.canZoom(10), c.canToggleCard()], can, `${conflict}`);
    }
    c.zoom(-10);
    c.toggleCard();
    await sleep(100);
    assert.strictEqual(patch.received.filter((m) => /^aa-(density|card)$/.test(m.cmd)).length, 0, 'a greyed Zoom or turn card sends nothing');
    c.close();
});

test('zoom and turn card: the value on disk, "(after restart)" only for the setting that waits, none without the patch', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const D = [150, 400, 10];
    const show = async (aa) => {
        patch.aa = aa;
        patch.announce('patched', 'high', null);
        await until(JSON.stringify(aa), () => JSON.stringify(c.aa()) === JSON.stringify(aa));
        return [c.zoomText(), c.cardText(), c.cardHidden()];
    };
    assert.deepStrictEqual(await show({ state: 'original', density: 200, card: 'hidden', densities: D }), ['Zoom: —', "Hide phone's turn card", false]);
    assert.deepStrictEqual([c.canZoom(-10), c.canToggleCard()], [false, false], 'greyed without the patch');
    assert.deepStrictEqual(await show({ state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 170, diskCard: 'shown', runDpi: 180,
        runCard: 'shown', density: 170, card: 'shown', densities: D }), ['Zoom: 170 dpi (after restart)', "Hide phone's turn card", false]);
    assert.deepStrictEqual(await show({ state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 180, diskCard: 'hidden', runDpi: 180,
        runCard: 'shown', density: 180, card: 'hidden', densities: D }), ['Zoom: 180 dpi', "Hide phone's turn card (after restart)", true]);
    assert.deepStrictEqual(await show({ state: 'unknown', pending: 'apply', aapd: 'deferred', dpi: 180, diskCard: 'shown', runDpi: null,
        runCard: null, density: 180, card: 'shown', densities: D }), ['Zoom: 180 dpi (after restart)', "Hide phone's turn card (after restart)", false]);
    assert.deepStrictEqual([c.canZoom(-10), c.canZoom(10), c.canToggleCard()], [true, true, true], 'offered while a change waits');
    /* chosen 170, the apply failed: the disk's 180 and the failure */
    assert.deepStrictEqual(await show({ state: 'patched', dpi: 180, diskCard: 'shown', density: 170, card: 'shown', densities: D, error: 'x' }),
        ['Zoom: 180 dpi', "Hide phone's turn card", false]);
    assert.strictEqual(c.aaStatusText(), 'Status: Failed');
    c.close();
});

test('the spacing between zoom and card changes greys both until it ends', async (render, patch) => {
    const c = control();
    let changes = 0;
    c.on('change', () => changes++);
    c.open();
    await until('connected', () => c.aa());
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: [150, 400, 10], changeAt: Date.now() + 300 };
    patch.announce('patched', 'high', null);
    await until('spaced', () => c.aa().changeAt && !c.canZoom(-10) && !c.canToggleCard());
    assert.strictEqual(c.canDisableAa(), true, 'only the zoom and the card wait');
    c.zoom(-10);
    c.toggleCard();
    const before = changes;
    await until('a change when the spacing ends, for the page to render', () => changes > before);
    assert.deepStrictEqual([c.canZoom(-10), c.canToggleCard()], [true, true], 'taken again');
    assert.strictEqual(patch.count('aa-density') + patch.count('aa-card'), 0, 'nothing sent while greyed');
    c.close();
});

test('while any operation runs, every operation is greyed in both sections and nothing is sent', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const D = [150, 400, 10];
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: D };
    patch.announce('original', null, null);
    await until('idle', () => c.canEnable() && c.canDisableAa());
    const all = () => [c.canEnable(), c.canDisable(), c.canEnableAa(), c.canDisableAa(), c.canZoom(-10), c.canZoom(10), c.canToggleCard()];
    for (const busy of ['carplay', 'aa', 'restart']) {
        patch._broadcast(Object.assign(patch._status(), { busy }));
        await until(busy, () => c.patchStatus.busy === busy);
        assert.deepStrictEqual(all(), [false, false, false, false, false, false, false], busy);
        c.enableMap();
        c.disableMap();
        c.enableAa();
        c.disableAa();
        c.zoom(-10);
        c.toggleCard();
        c.requestRestart();
    }
    await sleep(50);
    assert.deepStrictEqual(patch.received.filter((m) => m.cmd !== 'status'), [], 'nothing sent');
    assert.strictEqual(c.statusText(), 'Status: Not patched', 'CarPlay\'s line is its own while Android Auto runs');
    patch._broadcast(patch._status());
    await until('idle again', () => c.canEnable() && c.canDisableAa());
    c.close();
});

test('a refused command changes neither section', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    patch.aa = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, card: 'shown', densities: [150, 400, 10] };
    patch.announce('patched', 'high', null);
    await until('on', () => c.aaStatusText() === 'Status: Patched' && c.statusText() === 'Status: Patched');
    const lines = [c.statusText(), c.aaStatusText(), c.canEnable(), c.canDisableAa()];
    patch._broadcast({ ev: 'refused', cmd: 'aa-density', reason: 'changed moments ago; try again in a few seconds' });
    await sleep(50);
    assert.deepStrictEqual([c.statusText(), c.aaStatusText(), c.canEnable(), c.canDisableAa()], lines);
    c.close();
});

test('Android Auto before the daemon runs: its marker, else unavailable; a marker with an earlier boot\'s id is done', async () => {
    const aaPending = `${PENDING}.aa`;
    const boot = `${PENDING}.boot`;
    fs.writeFileSync(boot, 'boot-2\n');
    const c = new WazeClusterControl({ renderPath: RSOCK, patchPath: PSOCK, pendingPath: PENDING, aaPendingPath: aaPending,
        bootIdPath: boot, retryMs: 100 });
    assert.strictEqual(c.aaStatusText(), 'Status: Connecting…');
    c.open();
    await until('patch absent', () => c.patch.link === 'absent');
    assert.strictEqual(c.aaStatusText(), 'Status: Unavailable');
    fs.writeFileSync(aaPending, JSON.stringify({ action: 'apply', boot: 'boot-2' }) + '\n');
    assert.strictEqual(c.aaStatusText(), 'Status: Patched after restart');
    fs.writeFileSync(aaPending, JSON.stringify({ action: 'apply', boot: 'boot-1' }) + '\n');
    assert.strictEqual(c.aaStatusText(), 'Status: Unavailable', 'an earlier boot\'s marker');
    /* an older patchd's marker, no boot id, however old it looks */
    fs.writeFileSync(aaPending, JSON.stringify({ action: 'revert' }) + '\n');
    fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply' }) + '\n');
    [aaPending, PENDING].forEach((f) => fs.utimesSync(f, Date.now() / 1000 - 86400, Date.now() / 1000 - 86400));
    assert.deepStrictEqual([c.aaStatusText(), c.statusText()], ['Status: Removed after restart', 'Status: Patched after restart']);
    [aaPending, boot].forEach((f) => fs.unlinkSync(f));
    c.close();
});

test('patchd 0.8.0: an Android Auto refusal and failure, the bare busy of its restart and its failed restart', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.aa());
    const D = [150, 400, 10];
    const on = { state: 'patched', dpi: 180, diskCard: 'shown', density: 180, densities: D };
    const old = (extra) => Object.assign({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', res: SIZE, safe: null }, extra);
    patch._broadcast(old({ aa: on }));
    await until('on', () => c.aaStatusText() === 'Status: Patched' && c.canZoom(-10));
    /* turned away, as 0.8.0 does: an error or busy Android Auto status with
     * the refusal's reason, and no status after it */
    patch._broadcast(old({ aa: { state: 'error', reason: 'changed moments ago; try again in a few seconds', density: 170, densities: D } }));
    patch._broadcast(old({ aa: { state: 'busy', reason: 'another operation is running', density: 170, densities: D } }));
    await sleep(50);
    assert.deepStrictEqual([c.aaStatusText(), c.zoomText(), c.canZoom(-10), c.canDisableAa()], ['Status: Patched', 'Zoom: 180 dpi', true, true],
        'Android Auto as it was, no text, nothing greyed');
    patch._broadcast(old({ state: 'unknown', carplay: 'deferred', pending: 'apply', reason: 'patch written; takes effect at the next head-unit start', aa: on }));
    await until('pending', () => c.statusText() === 'Status: Patched after restart' && c.canRestart());
    patch._broadcast({ ev: 'status', state: 'busy', reason: 'restarting the head unit' });
    await until('restarting', () => c.restartText() === 'Restart: In progress');
    assert.strictEqual(c.statusText(), 'Status: Patched after restart', 'CarPlay\'s line as it was');
    patch._broadcast({ ev: 'status', state: 'busy', reason: 'another operation is running' });
    await sleep(50);
    assert.strictEqual(c.statusText(), 'Status: Patched after restart', 'a refusal leaves it too');
    patch._broadcast(old({ state: 'error', reason: 'reboot failed: Command failed', carplay: 'deferred', pending: 'apply', aa: on }));
    await until('failed', () => c.restartText() === 'Restart: Failed, command failed');
    assert.deepStrictEqual([c.statusText(), c.canRestart()], ['Status: Patched after restart', true]);
    /* an Android Auto change that failed, not a refusal */
    patch._broadcast(old({ aa: { state: 'error', reason: 'saving the choice failed: EROFS', density: 170, densities: D } }));
    await until('Android Auto failed', () => c.aaStatusText() === 'Status: Failed — press Patch to try again');
    c.close();
});

test('a failed restart: its own line with a short reason, the limit greys the button, CarPlay\'s state as it was', async (render, patch) => {
    const c = control();
    c.open();
    await until('connected', () => c.connectedPatch());
    patch.pending = 'apply';
    patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
    await until('pending', () => c.canRestart());
    const carplay = [c.statusText(), c.canEnable(), c.canDisable()];
    patch.rebootFails = 'refused';
    c.requestRestart();
    await until('failed', () => c.restartText() === 'Restart: Failed, not accepted' && !c.restartRequested());
    assert.deepStrictEqual([c.statusText(), c.canEnable(), c.canDisable()], carplay, 'CarPlay untouched by the failure');
    assert.strictEqual(c.canRestart(), true, 'a refused restart can be asked again');
    patch.rebootFails = 'stayed';
    c.requestRestart();
    await until('stayed', () => c.restartText() === 'Restart: Failed, the head unit stayed on — possible in 10 min');
    assert.strictEqual(c.canRestart(), false, 'held by the limit');
    assert.deepStrictEqual([c.statusText(), c.canEnable(), c.canDisable()], carplay);
    c.requestRestart();
    await sleep(50);
    assert.strictEqual(patch.count('reboot'), 2, 'nothing sent while held');
    patch.restart = { state: 'idle', possibleAt: Date.now() + 90000 };
    patch._broadcast(patch._status());
    await until('limit line', () => c.restartText() === 'Restart: Possible in 2 min' && !c.canRestart());
    c.close();
});

test('capture texts; capture sends nothing while closing', async (render, patch) => {
    const c = control();
    const text = (capture) => { c.captureState = capture; return [c.captureButtonText(), c.captureText()]; };
    assert.deepStrictEqual(text({ state: 'unavailable' }), ['Start capture', 'Capture: Unavailable']);
    assert.deepStrictEqual(text({ state: 'closed' }), ['Start capture', 'Capture: Off']);
    assert.deepStrictEqual(text({ state: 'opening' }), ['Stop capture', 'Capture: Starting…']);
    assert.deepStrictEqual(text({ state: 'open' }), ['Stop capture', 'Capture: On']);
    assert.deepStrictEqual(text({ state: 'closing' }), ['Start capture', 'Capture: Stopping…']);
    assert.deepStrictEqual(text({ state: 'restore_failed', error: 'daemon unavailable' }), ['Start capture', 'Capture: Failed']);
    c.open();
    await until('connected', () => c.connectedPatch());
    c.captureState = { state: 'closing' };
    c.capture();
    await sleep(50);
    assert.strictEqual(patch.count('capture-start') + patch.count('capture-stop'), 0);
    c.close();
});

test('a map-only status event keeps the Android Auto line', async (render, patch) => {
    const c = control();
    c.open();
    patch.aa = { state: 'patched', dpi: 180, density: 180, densities: [150, 400, 10] };
    patch.announce('patched', 'high', null);
    await until('patched', () => c.aaStatusText() === 'Status: Patched');
    patch._broadcast({ ev: 'status', state: 'error', reason: 'another change to / is running; try again' });
    await until('map error', () => c.patchStatus.state === 'error');
    assert.strictEqual(c.aaStatusText(), 'Status: Patched');
    assert.strictEqual(c.canDisableAa(), true);
    c.close();
});

test('a pending Android Auto change alone offers the restart; CarPlay\'s line is unchanged', async (render, patch) => {
    const c = control();
    c.open();
    patch.announce('patched', 'high', null);
    await until('connected', () => c.aa());
    assert.strictEqual(c.restartNeeded(), false);
    patch.aa = { state: 'unknown', pending: 'apply', aapd: 'deferred', density: 180 };
    patch.res = SIZE;
    patch.safe = null;
    patch.announce('patched', 'high', null);
    await until('restart needed', () => c.restartNeeded());
    assert.strictEqual(c.statusText(), 'Status: Patched', 'CarPlay has nothing pending');
    assert.strictEqual(c.canRestart(), true);
    c.requestRestart();
    await until('rebooted', () => patch.reboots === 1);
    c.close();
});

test('CarPlay Wi-Fi: the band patchd knows, the line to turn the iPhone\'s Wi-Fi off and on on 2.4 GHz only; nothing without either', async (render, patch) => {
    const c = control();
    c.open();
    await until('original', () => c.statusText() === 'Status: Not patched');
    assert.deepStrictEqual([c.wifiBand(), c.wifiText(), c.wifiHint()], [null, '', ''], 'no band');
    patch.setWifi({ band: '5', iface: 'p2p-wlan0-0', freq: 5785 });
    await until('5 GHz', () => c.wifiText() === 'CarPlay Wi-Fi: 5 GHz');
    assert.deepStrictEqual([c.wifiBand(), c.wifiHint()], ['5', '']);
    patch.setWifi({ band: '2.4', iface: 'p2p-wfd0-1', freq: 2437 });
    await until('2.4 GHz', () => c.wifiText() === 'CarPlay Wi-Fi: 2.4 GHz');
    assert.strictEqual(c.wifiHint(), 'Audio may cut out. On your iPhone, turn Wi-Fi off and on.');
    patch.setWifi({ band: '6', iface: 'p2p-wlan0-0', freq: 5955 });
    await until('a band the app does not know', () => c.wifiText() === '' && c.wifiHint() === '');
    patch.setWifi(null);
    await until('unknown', () => c.wifiBand() === null);
    patch.setWifi({ band: '2.4', iface: 'p2p-wlan0-1', freq: 2462 });
    await until('2.4 GHz again', () => c.wifiBand() === '2.4');
    patch.announce('patched', 'high', null);
    await until('a status of another change keeps it', () => c.statusText() === 'Status: Patched');
    assert.strictEqual(c.wifiBand(), '2.4');
    await patch.close();
    await until('patchd gone', () => !c.connectedPatch());
    assert.deepStrictEqual([c.wifiBand(), c.wifiText(), c.wifiHint()], [null, '', ''], 'patchd gone: no band');
    c.close();
});

test('the turn card example: its end timer cleared when the page closes', async (render, patch) => {
    const c = control();
    c.open();
    await until('the card at the top', () => c.canShowTurnCardExample());
    c.showTurnCardExample();
    await until('the example sent', () => (render.maneuvers || []).length === 1);
    assert(c._turnCardExample, 'its end timed');
    c.close();
    assert.strictEqual(c._turnCardExample, null, 'its end timer cleared');
});

test('CarPlay Wi-Fi from a patchd before it: none', async (render, patch) => {
    const c = control();
    c.open();
    await until('original', () => c.statusText() === 'Status: Not patched');
    const older = patch._status();
    delete older.wifi;
    patch._broadcast(older);
    await sleep(50);
    assert.deepStrictEqual([c.wifiBand(), c.wifiText(), c.wifiHint()], [null, '', '']);
    c.close();
});

test('render unreachable while patched', async (render, patch) => {
    /* Only the patch daemon is up (the render socket is absent in this case). */
    const c = new WazeClusterControl({ renderPath: `/tmp/woc-none-${process.pid}.sock`, patchPath: PSOCK, retryMs: 100 });
    c.open();
    await until('patch up', () => c.connectedPatch());
    patch.announce('patched', 'high', null);
    await until('map unavailable', () => c.statusText() === 'Status: Patched' && c.mapText() === 'Cluster map: Unavailable');
    assert.strictEqual(c.connectedRender(), false);
    c.close();
});

/* ---- the main page's line (summary) ---- */

/* A control whose head unit started `up()` seconds ago. */
function controlUp(up) {
    return new WazeClusterControl({ renderPath: RSOCK, patchPath: PSOCK, pendingPath: PENDING, retryMs: 100, uptime: up });
}

test('summary(): the main page\'s line, the first row of its table that holds; Patch on the main page only where it puts CarPlay right',
    async (render, patch) => {
        let up = 600;
        const c = controlUp(() => up);
        const line = (what, text, fix) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}` &&
            (fix === undefined || c.canFix() === fix));
        const status = (state, panel, reason, carplay) => patch.announce(state, panel || null, reason || null, carplay);
        assert.strictEqual(c.summary(), 'Cluster map: Connecting…', 'not open: connecting');
        c.open();
        /* CarPlay's state, while Android Auto's patch is not in effect: each row and whether the main page offers Patch */
        await line('not patched', 'Not connected to CarPlay — press Patch', true);
        assert.strictEqual(c.statusText(), 'Status: Not patched');
        const fixable = [
            ['removed with Remove patch', () => { patch.removed = 'user'; status('original'); }, 'Status: Removed'],
            ['an update needed', () => { patch.removed = undefined; status('patched', 'mid'); }, 'Status: Update needed'],
            ['removed after failed starts', () => { patch.recovered = 3; status('original'); }, 'Status: Removed — head unit kept restarting'],
            ['a failure Patch tries again', () => { patch.recovered = null; status('error', null, 'apply failed: write error'); },
                'Status: Failed — press Patch to try again'],
            ['a plan to make again', () => { patch.conflict = 'not applied in memory (the plan no longer matches)'; status('unknown'); },
                'Status: Failed — press Patch to try again']
        ];
        for (const [what, set, text] of fixable) {
            set();
            await until(what, () => c.statusText() === text);
            await line(what, 'Not connected to CarPlay — press Patch', true);
        }
        const notFixable = [
            ['not supported', 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)', 'original',
                'Status: Not supported — this cluster', 'Not supported in this car'],
            ['a head unit that refuses it', 'not supported on this car (head unit: no vsomeip 3)', 'original',
                'Status: Not supported on this head unit', 'Not supported in this car'],
            ['not patchable', 'not patchable (edit sites not found)', 'original', 'Status: Not supported — this CarPlay version',
                'Not supported in this car'],
            ['built in', 'built in on this cluster (it streams the map itself)', 'original', 'Status: Built in', 'Built into this car'],
            ['another tool\'s change', 'changed on disk since the install', 'original', 'Status: Changed by another tool',
                'Something is wrong — see More › Logs'],
            ['partly patched', null, 'unknown', 'Status: Partly patched', 'Something is wrong — see More › Logs']
        ];
        for (const [what, conflict, state, text, said] of notFixable) {
            patch.conflict = conflict;
            status(state);
            await until(what, () => c.statusText() === text);
            await line(what, said, false);
        }
        patch.conflict = null;
        status('patched', 'high');
        await line('patched, no stream', 'Waiting for the map — open it in CarPlay', false);
        /* a change under way */
        patch.busy = true;
        patch._broadcast(patch._status());
        await line('patching', 'Connecting to CarPlay…', false);
        patch.busy = false;
        status('patched', 'high');
        await line('patched again', 'Waiting for the map — open it in CarPlay');
        patch.mute = true;
        c.disableMap();
        await until('revert asked', () => patch.count('revert') === 1);
        patch.busy = true;
        patch._broadcast(patch._status());
        await line('removing', 'Disconnecting from CarPlay…', false);
        patch.mute = false;
        patch.busy = false;
        /* a change waiting for the restart comes first */
        patch.pending = 'apply';
        status('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
        await line('waiting for a restart', 'Restart iDrive to finish', false);
        patch.pending = null;
        status('patched', 'high');
        /* the render: its stream, Show on, its states */
        render.stream(true);
        await line('showing', 'Working');
        assert.strictEqual(c.detailText(), `Details: Showing ${RENDER_PAGE} — ${RENDER_FPS}`, 'the render\'s own words on the More page');
        assert.strictEqual(c.mapText(), `Cluster map: Showing ${RENDER_PAGE} — ${RENDER_FPS}`, 'mapText() as it was');
        const summaries = new Set();
        c.on('change', () => summaries.add(c.summary()));
        ['24 frames/s (12 MB, 4521 frames)', '25 frames/s (12 MB, 4546 frames)'].forEach((r) => render._set('showing', 'sail', RENDER_PAGE, r));
        await until('the frame rate changed', () => /4546/.test(c.detailText()));
        assert.deepStrictEqual([...summaries], ['Cluster map: Working'], 'frame rates change the details, never the line');
        c.showOn('both');
        await line('both', 'Working on the cluster and the HUD');
        c.showOn('hud');
        await line('the HUD alone', 'Working on the HUD');
        c.showOn('off');
        await line('Show on Off', 'Turned off in Show on');
        c.showOn('cluster');
        await line('the cluster again', 'Working');
        await until('the render and patchd done with Show on', () => render.cluster === 1 && render.hud === 0 &&
            c.renderStatus.cluster === 1 && c.renderStatus.hud === 0 && patch.map.cluster === 1);
        await sleep(100);
        render._broadcast(Object.assign(render._status(), { hosted: 1 }));
        await line('hosted by a theme', 'Working inside the Cat Clusters theme');
        assert(c.hostedMap() && !c.canSetTurnCard() && !c.canShowTurnCardExample(), 'hosted: no turn card to set');
        assert.strictEqual(c.turnCardHint(), 'No turn card inside a Cat Clusters theme');
        render._broadcast(Object.assign(render._status(), { state: 'idle', reason: 'hidden by the app it is shown in', hosted: 1 }));
        await line('hidden by the theme', 'Working inside the Cat Clusters theme');
        render._set('showing', 'sail', RENDER_PAGE, RENDER_FPS);
        await line('in its own slot again', 'Working');
        assert(!c.hostedMap() && c.canSetTurnCard() && c.turnCardHint() === '', 'the turn card back');
        render._set('starting', 'sail', null, null);
        await line('starting', 'Starting…');
        render._set('frozen', 'sail', null, 'the phone\'s cluster stream froze');
        await line('frozen', 'Picture frozen — reconnect the phone');
        render._set('error', 'sail', null, 'layer refused');
        await line('error', 'Something is wrong — see More › Logs');
        render._set('unsupported', null, null, 'the head unit refuses the tool');
        await line('unsupported', 'Not supported in this car');
        render._set('error', 'sail', null, 'cluster renderer not reachable');
        await line('cluster-render down for a while', 'No link to Cluster renderer — update it in the Store');
        up = 60;
        await line('the same just after the head unit started', 'Waiting for iDrive to start');
        render._set('starting', 'sail', null, 'waiting for the cluster renderer');
        await line('cluster-render not yet up, just after the start', 'Waiting for iDrive to start');
        up = 600;
        await line('cluster-render not yet up, later', 'Starting…');
        render._set('idle', 'sail', null, '');
        await line('idle', 'Waiting for the map — open it in CarPlay');
        /* the HUD alone: no cluster feed (state off) to give a reason, only the HUD feed's state */
        c.showOn('hud');
        await until('the HUD alone', () => render.cluster === 0 && render.hud === 1 && c.renderStatus.cluster === 0 &&
            c.renderStatus.hud === 1 && patch.map.hud === 1 && patch.map.cluster === 0);
        await sleep(100);
        const hudAlone = (hudState, reason) => render._broadcast(Object.assign(render._status(),
            { state: 'off', page: null, reason: reason || '', hud_state: hudState }));
        hudAlone('error');
        await line('the HUD alone, a bare error', 'Something is wrong — see More › Logs');
        up = 60;
        await line('the HUD alone, a bare error just after the start (cluster-render not yet up)', 'Waiting for iDrive to start');
        hudAlone('error', 'layer refused');
        await line('the HUD alone, an error with a reason, just after the start', 'Something is wrong — see More › Logs');
        hudAlone('error', 'cluster renderer not reachable');
        await line('a render that passes the HUD feed\'s reason, just after the start', 'Waiting for iDrive to start');
        up = 600;
        await line('a render that passes the HUD feed\'s reason, later', 'No link to Cluster renderer — update it in the Store');
        hudAlone('starting');
        await line('the HUD alone starting', 'Starting…');
        hudAlone('showing');
        await line('the HUD alone showing', 'Working on the HUD');
        c.showOn('cluster');
        await until('the cluster again', () => render.cluster === 1 && render.hud === 0 && c.renderStatus.cluster === 1 &&
            c.renderStatus.hud === 0 && patch.map.cluster === 1 && patch.map.hud === 0);
        await sleep(100);
        render._set('idle', 'sail', null, '');
        await line('idle on the cluster again', 'Waiting for the map — open it in CarPlay');
        /* Android Auto's patch in effect: CarPlay's not supported does not hide the map */
        patch.aa = { state: 'patched', dpi: 160, density: 160, densities: [150, 400, 10], removable: true };
        patch.conflict = 'not supported on this cluster (KI_KOMBI_VARIANT 4; the map is made for KI_KOMBI_VARIANT 7)';
        status('original');
        render.stream(true);
        await line('Android Auto\'s map, CarPlay not supported', 'Working', false);
        c.close();
    });

test('summary() without the daemon: the marker\'s pending change; the render not reachable, just after the head unit started and later',
    async () => {
        let up = 30;
        const c = controlUp(() => up);
        c.open();
        await until('both absent', () => c.patch.link === 'absent' && c.render.link === 'absent');
        assert.strictEqual(c.summary(), 'Cluster map: Waiting for iDrive to start');
        up = 181;
        assert.strictEqual(c.summary(), 'Cluster map: No link to Cluster renderer — update it in the Store');
        fs.writeFileSync(PENDING, JSON.stringify({ action: 'apply' }) + '\n');
        assert.strictEqual(c.summary(), 'Cluster map: Connects after a restart');
        fs.writeFileSync(PENDING, JSON.stringify({ action: 'revert' }) + '\n');
        assert.strictEqual(c.summary(), 'Cluster map: Restart iDrive to finish');
        assert.strictEqual(c.canFix(), false, 'no daemon: no Patch');
        fs.unlinkSync(PENDING);
        c.close();
    });

test('Android Auto\'s section offered unless Android Auto is not supported or built in with nothing of ours to remove', async (render, patch) => {
    const c = control();
    assert.strictEqual(c.aaOffered(), true, 'nothing known: offered');
    c.open();
    await until('Android Auto known', () => c.aa() && c.aa().state === 'original');
    assert.strictEqual(c.aaOffered(), true, 'not patched: offered');
    const KI4 = 'not supported on this cluster (KI_KOMBI_VARIANT 4)';
    /* [aa, offered, Remove patch can act]; removable absent: a patchd without it */
    for (const [aa, offered, removable] of [[{ state: 'absent' }, false, false],
        [{ state: 'original', conflict: 'no Android Auto on this head unit' }, false, false],
        [{ state: 'original', conflict: KI4 }, false, false],
        [{ state: 'original', conflict: 'built in on this cluster' }, false, false],
        [{ state: 'original', conflict: 'not patchable (edit sites not found)' }, false, false],
        [{ state: 'original', conflict: 'changed on disk since the install' }, true, false],
        [{ state: 'patched', dpi: 160 }, true, true],
        /* patched while the coding could not be read, refused since: Remove patch still takes it off */
        [{ state: 'patched', dpi: 160, removable: true, conflict: KI4 }, true, true],
        [{ state: 'original', removable: false, conflict: KI4 }, false, false],
        [{ state: 'patched', dpi: 160, conflict: 'built in on this cluster' }, true, true],
        [{ state: 'error', error: 'aapd failed to start', removable: true, conflict: 'built in on this cluster' }, true, true],
        [{ state: 'unknown', pending: 'revert', aapd: 'deferred', removable: false, conflict: KI4 }, false, false]]) {
        patch.aa = Object.assign({ density: 160, densities: [150, 400, 10] }, aa);
        patch.announce('patched', 'high', null);
        await until(JSON.stringify(aa), () => c.aa() && c.aa().state === aa.state && c.aa().conflict === aa.conflict &&
            c.aa().removable === aa.removable);
        assert.strictEqual(c.aaOffered(), offered, JSON.stringify(aa));
        assert.strictEqual(c.canDisableAa(), removable, `Remove patch: ${JSON.stringify(aa)}`);
    }
    /* while another change runs: Remove patch waits, the section stays */
    patch.aa = Object.assign({ density: 160, densities: [150, 400, 10] }, { state: 'patched', dpi: 160, removable: true, conflict: KI4 });
    patch.busy = true;
    patch.announce('patched', 'high', null);
    await until('CarPlay busy', () => c.busy() && c.aa() && c.aa().conflict === KI4);
    assert.strictEqual(c.canDisableAa(), false, 'busy: Remove patch waits');
    assert.strictEqual(c.aaOffered(), true, 'busy: the section stays');
    patch.busy = false;
    c.close();
});

/* ---- the copy of the centre screen (the render's mirror) ---- */

const mirrorCmds = (server) => server.received.filter((m) => m.cmd === 'mirror');

test('the copy of the centre screen from a render without it: not known, every text a dash, nothing sent; the main line as before',
    async (render, patch) => {
        const c = controlUp(() => 600);
        assert.strictEqual(c.mirrorSupported(), null, 'closed: not known');
        c.open();
        patch.announce('patched', 'high', null);
        render.stream(true);
        await until('working', () => c.summary() === 'Cluster map: Working');
        assert.strictEqual(c.mirrorSupported(), false, 'a render without the mirror field');
        assert.deepStrictEqual([c.mirrorMode(), c.mirrorTesting(), c.canChooseMirror(), c.canSetMirror()], [null, false, false, false]);
        assert.deepStrictEqual([c.mirrorText(), c.mirrorCropText(), c.mirrorFpsText(), c.mirrorDetailText()],
            ['Screen copy: —', 'Crop: —', 'Frame rate: —', 'Copy: —']);
        c.setMirror('carplay');
        c.nextMirrorCrop();
        c.nextMirrorFps();
        c.testMirror();
        await sleep(100);
        assert.deepStrictEqual(mirrorCmds(render), [], 'nothing to a render without the copy');
        assert.deepStrictEqual(mirrorCmds(patch), [], 'nor to patchd');
        c.close();
    });

test('the copy\'s choice: one command to the render, none to patchd; shown as asked until the render says, the render\'s own after a reconnect; ' +
    'none while Show on leaves the cluster out', async (render, patch) => {
    render.mirror = { mode: 'off', crop: 'dock_left', fps: 10, state: 'off' };
    const c = control();
    c.open();
    await until('the render has the copy', () => c.mirrorSupported() === true && c.mirrorMode() === 'off' && c.canChooseMirror() &&
        c.canSetMirror() && c.mirrorText() === 'Screen copy: Off');
    render.statusDelayMs = 150;
    c.setMirror('carplay');
    assert.strictEqual(c.mirrorMode(), 'carplay', 'as asked at once');
    await sleep(50);
    assert.strictEqual(c.renderStatus.mirror, 'off', 'the render not yet');
    assert.strictEqual(c.mirrorMode(), 'carplay', 'still as asked');
    c.setMirror('carplay');
    c.setMirror('test');
    c.setMirror(undefined);
    await until('the render has it', () => c.renderStatus.mirror === 'carplay');
    assert.strictEqual(c.mirrorMode(), 'carplay');
    assert.deepStrictEqual(mirrorCmds(render), [{ cmd: 'mirror', mode: 'carplay' }], 'one command, only for a choice of the two');
    render.statusDelayMs = 0;
    /* a render that turns the choice down: as asked until the connection is new */
    render.mirrorMute = true;
    c.setMirror('off');
    await sleep(50);
    assert.strictEqual(c.mirrorMode(), 'off', 'as asked');
    render.dropClients();
    await until('reconnected: the render\'s own', () => c.connectedRender() && c.renderStatus && c.mirrorMode() === 'carplay');
    render.mirrorMute = false;
    /* failed: picking the choice it has sends it again, which is how the render leaves it */
    render.mirror.state = 'failed';
    render.mirror.why = 'crash';
    render.announce(render.state, render.reason);
    await until('failed', () => c.mirrorText() === 'Screen copy: Not working: map service restarted — choose the copy again');
    const before = mirrorCmds(render).length;
    c.setMirror('carplay');
    await until('sent again', () => mirrorCmds(render).length === before + 1);
    assert.deepStrictEqual(mirrorCmds(render).slice(-1), [{ cmd: 'mirror', mode: 'carplay' }]);
    /* Show on without the cluster: no choice to make */
    await sleep(450);
    c.showOn('hud');
    await until('the HUD alone', () => c.renderStatus.cluster === 0 && c.renderStatus.hud === 1 && patch.map.hud === 1);
    assert.strictEqual(c.canChooseMirror(), false, 'Show on without the cluster');
    assert.strictEqual(c.canSetMirror(), true, 'the More page\'s rows still act');
    const n = mirrorCmds(render).length;
    c.setMirror('off');
    await sleep(50);
    assert.strictEqual(mirrorCmds(render).length, n, 'nothing sent');
    assert.deepStrictEqual(mirrorCmds(patch), [], 'never to patchd');
    c.close();
    assert.deepStrictEqual([c.mirrorSupported(), c.mirrorMode(), c.canChooseMirror(), c.canSetMirror()], [null, null, false, false],
        'closed: greyed, not known');
});

test('the copy\'s crop and frame rate, each the next in turn (one of the render\'s own back to the first); the test: 15 minutes, ' +
    'the choice greyed meanwhile, stopped by a second press; nothing to patchd, nothing while closed', async (render, patch) => {
    render.mirror = { mode: 'carplay', crop: 'dock_left', fps: 10, state: 'waiting', why: 'other' };
    const c = control();
    c.open();
    await until('the render has the copy', () => c.mirrorCropText() === 'Crop: CarPlay, panel on the left' &&
        c.mirrorFpsText() === 'Frame rate: 10 fps');
    for (const [crop, text] of [['dock_right', 'Crop: CarPlay, panel on the right'], ['full', 'Crop: Whole screen'],
        ['dock_left', 'Crop: CarPlay, panel on the left']]) {
        c.nextMirrorCrop();
        await until(crop, () => render.mirror.crop === crop && c.mirrorCropText() === text);
    }
    render.mirror.crop = '128,0,1632,720';
    render.announce(render.state, render.reason);
    await until('one of its own', () => c.mirrorCropText() === 'Crop: Custom');
    c.nextMirrorCrop();
    await until('back to the first', () => render.mirror.crop === 'dock_left' && c.mirrorCropText() === 'Crop: CarPlay, panel on the left');
    for (const fps of [15, 5, 10]) {
        c.nextMirrorFps();
        await until(`${fps} fps`, () => render.mirror.fps === fps && c.mirrorFpsText() === `Frame rate: ${fps} fps`);
    }
    render.mirror.fps = 12;
    render.announce(render.state, render.reason);
    await until('12 fps from the render\'s conf', () => c.mirrorFpsText() === 'Frame rate: 12 fps');
    c.nextMirrorFps();
    await until('the next up', () => render.mirror.fps === 15);
    assert.strictEqual(c.mirrorTestText(), 'Test without CarPlay (15 min)');
    c.testMirror();
    await until('testing', () => c.mirrorTesting() && c.mirrorTestText() === 'Stop the test (15 min left)');
    assert.deepStrictEqual([c.mirrorMode(), c.canChooseMirror(), c.canSetMirror()], [null, false, true],
        'a test: the choice not known and greyed, the crop, the frame rate and Stop act');
    c.setMirror('off');
    render.mirror.test_min = 2.4;
    render.announce(render.state, render.reason);
    await until('minutes left, rounded up', () => c.mirrorTestText() === 'Stop the test (3 min left)');
    c.testMirror();
    await until('stopped: the choice as it was', () => !c.mirrorTesting() && c.mirrorMode() === 'carplay' &&
        c.mirrorTestText() === 'Test without CarPlay (15 min)');
    assert.deepStrictEqual(mirrorCmds(render), ['dock_right', 'full', 'dock_left', 'dock_left'].map((crop) => ({ cmd: 'mirror', crop }))
        .concat(['15', '5', '10', '15'].map((fps) => ({ cmd: 'mirror', fps })), [{ cmd: 'mirror', test: '15' }, { cmd: 'mirror', test: '0' }]),
    'one command a press, nothing for a choice during the test');
    assert.deepStrictEqual(mirrorCmds(patch), [], 'never to patchd');
    c.close();
    c.nextMirrorCrop();
    c.nextMirrorFps();
    c.testMirror();
    c.setMirror('off');
    await sleep(50);
    assert.strictEqual(mirrorCmds(render).length, 10, 'closed: nothing sent');
});

test('the More page\'s copy line: what the copy does, and why not, in words; the render\'s own words under For checks', async (render) => {
    render.mirror = { mode: 'carplay', crop: 'dock_left', fps: 10, state: 'off' };
    const c = control();
    c.open();
    await until('the render has the copy', () => c.mirrorSupported() === true);
    const reasons = {
        no_grabber: 'no screen grabber', no_access: 'no access to the screen', no_wayland: 'the screen is not ready yet',
        exited: 'the screen grabber stopped', no_frames: 'no frames from the screen grabber', decoder: 'decoder error',
        blank: 'the screen is black', crash: 'map service restarted — choose the copy again',
        too_many: 'too many failures', resources: 'not enough resources', something_newer: 'something_newer'
    };
    const cases = [
        [{ state: 'off' }, 'Off'],
        [{ state: 'waiting', why: 'other' }, 'Waiting for CarPlay on the screen'],
        [{ state: 'waiting', why: '' }, 'Waiting for CarPlay on the screen'],
        [{ state: 'waiting', why: 'unknown' }, "Can't tell what is on the screen"],
        [{ state: 'waiting', why: 'not_hosted' }, 'Only in the Cat Clusters map window'],
        [{ state: 'waiting', why: 'cluster_off' }, 'Cluster map turned off'],
        [{ state: 'waiting', why: 'blank' }, 'Stopped: the screen is black'],
        [{ state: 'starting' }, 'Starting…'],
        [{ state: 'showing', rate: 9.6 }, 'Running, 10 fps'],
        [{ state: 'showing', rate: 0 }, 'Running, 0 fps'],
        [{ state: 'retrying', why: 'exited', retry_s: 4 }, 'Stopped: the screen grabber stopped — retry in 4 s'],
        [{ state: 'retrying', why: 'no_wayland' }, 'Stopped: the screen is not ready yet'],
        [{ state: 'failed', why: '' }, 'Not working: —'],
        [{ state: 'something_newer' }, 'something_newer']
    ].concat(Object.keys(reasons).map((why) => [{ state: 'failed', why }, `Not working: ${reasons[why]}`]));
    for (const [m, text] of cases) {
        render.mirror = Object.assign({ mode: 'carplay', crop: 'dock_left', fps: 10 }, m);
        render.announce(render.state, render.reason);
        await until(JSON.stringify(m), () => c.mirrorText() === `Screen copy: ${text}`);
    }
    assert.strictEqual(c.mirrorDetailText(), 'Copy: —', 'no words: a dash');
    render.mirror.detail = '6030 connected x3, carplay ports 5000 6030 7000, grabber pid 4242 up 12 s';
    render.announce(render.state, render.reason);
    await until('the render\'s own words', () => c.mirrorDetailText() === `Copy: ${render.mirror.detail}`);
    /* in rows of at most 70 for the For checks line, broken between words, the last with the rest */
    const rows = (detail) => {
        c.renderStatus = Object.assign({}, c.renderStatus, { mirror_detail: detail });
        return c.mirrorDetailRows();
    };
    assert.deepStrictEqual(rows('6030 connected x3'), ['Copy: 6030 connected x3', '', ''], 'short: one row');
    assert.deepStrictEqual(rows(''), ['Copy: —', '', ''], 'none: a dash');
    assert.deepStrictEqual(rows(`${'a'.repeat(63)} bc`), [`Copy: ${'a'.repeat(63)}`, 'bc', ''], 'at most 70: the next word on the next row');
    assert.deepStrictEqual(rows(`${'a'.repeat(64)} bc`), [`Copy: ${'a'.repeat(64)}`, 'bc', ''], '70 exactly');
    assert.deepStrictEqual(rows(`x ${'b'.repeat(150)}`), ['Copy: x', 'b'.repeat(70), 'b'.repeat(80)], 'a word longer than a row: broken in it');
    assert.deepStrictEqual(rows(' one\n two   three '), ['Copy: one two three', '', ''], 'one space between words');
    const long = rows('6030 connected (connected 3, absent 2 times); carplay ports 5000 6030 7000 7100; stream 1280x480; ' +
        'crop 86,0,1088,480; grabber backoff exited, retry in 8 s; last: exited code 1 after 2 s: no wayland');
    assert.deepStrictEqual(long, ['Copy: 6030 connected (connected 3, absent 2 times); carplay ports 5000',
        '6030 7000 7100; stream 1280x480; crop 86,0,1088,480; grabber backoff', 'exited, retry in 8 s; last: exited code 1 after 2 s: no wayland'],
    'the render\'s 200 characters: all of them, the grabber\'s failure in the last row');
    c.close();
});

test('summary() with the copy: the copy on the cluster right after a restart waiting, with no patch needed, a test\'s minutes; ' +
    'the phone\'s map while the copy is chosen, with why; as before with the copy off or the phone\'s map not shown', async (render, patch) => {
    const c = controlUp(() => 600);
    const line = (what, text) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}`);
    const mirror = (m) => {
        render.mirror = Object.assign({ mode: 'carplay', crop: 'dock_left', fps: 10, source: 'phone' }, m);
        render.announce(render.state, render.reason);
    };
    c.open();
    patch.announce('patched', 'high', null);
    render.stream(true);
    await line('the phone\'s map, a render without the copy', 'Working');
    mirror({ mode: 'off', state: 'off' });
    await line('the copy off', 'Working');
    mirror({ state: 'waiting', why: 'other' });
    await line('CarPlay not in front', "Phone's map — CarPlay is not on the screen");
    mirror({ state: 'waiting', why: 'unknown' });
    await line('the screen not known', "Phone's map — can't tell what is on the screen");
    mirror({ state: 'waiting', why: 'not_hosted' });
    await line('no theme window', "Phone's map — the copy shows only in Cat Clusters");
    mirror({ state: 'starting' });
    await line('starting', "Phone's map — the copy is starting…");
    mirror({ state: 'retrying', why: 'exited', retry_s: 2 });
    await line('retrying', "Phone's map — the copy is not working, see More");
    mirror({ state: 'failed', why: 'too_many' });
    await line('failed', "Phone's map — the copy is not working, see More");
    mirror({ state: 'waiting', why: 'blank' });
    await line('a black screen', "Phone's map — the copy is not working, see More");
    mirror({ state: 'off' });
    await line('carplay, the copy says nothing', 'Working');
    mirror({ state: 'showing', source: 'mirror', rate: 10 });
    await line('the copy on the cluster', 'Copy of the centre screen');
    render._broadcast(Object.assign(render._status(), { hosted: 1 }));
    await line('the copy in the theme\'s window', 'Copy of the centre screen');
    mirror({ mode: 'test', state: 'showing', source: 'mirror', test_min: 12 });
    await line('a test', 'Copy of the centre screen (test, 12 min left)');
    mirror({ state: 'waiting', why: 'other' });
    render._broadcast(Object.assign(render._status(), { hosted: 1 }));
    await line('the phone\'s map in the theme\'s window', "Phone's map — CarPlay is not on the screen");
    /* the copy needs no patch; a change waiting for the restart still comes first */
    mirror({ state: 'showing', source: 'mirror' });
    patch.announce('original', null, null);
    await until('not patched', () => c.statusText() === 'Status: Not patched');
    await line('the copy with CarPlay\'s patch removed', 'Copy of the centre screen');
    mirror({ state: 'waiting', why: 'other' });
    await line('the phone\'s map with CarPlay\'s patch removed', 'Not connected to CarPlay — press Patch');
    mirror({ state: 'showing', source: 'mirror' });
    patch.pending = 'apply';
    patch.announce('unknown', 'high', 'patch written; takes effect at the next head-unit start', 'deferred');
    await line('a change waiting for the restart', 'Restart iDrive to finish');
    patch.pending = null;
    patch.announce('patched', 'high', null);
    await line('the copy again', 'Copy of the centre screen');
    /* the phone's map not shown: as before */
    render.stream(false);
    mirror({ state: 'waiting', why: 'other' });
    await line('no phone map, CarPlay not in front', 'Waiting for the map — open it in CarPlay');
    render.stream(true);
    await line('the phone\'s map back', "Phone's map — CarPlay is not on the screen");
    await sleep(450);
    c.showOn('hud');
    await until('the HUD alone', () => c.renderStatus.cluster === 0 && patch.map.hud === 1);
    await line('the HUD alone', 'Working on the HUD');
    mirror({ state: 'showing', source: 'mirror' });
    await sleep(50);
    assert.strictEqual(c.summary(), 'Cluster map: Working on the HUD', 'the cluster off: never the copy');
    await sleep(450);
    c.showOn('off');
    await line('Show on Off', 'Turned off in Show on');
    c.close();
});

test('summary() with the copy chosen and the map in a Cat Clusters theme: the phone\'s map frozen, lost, starting or wrong keeps ' +
    'its own line, whatever the copy does; a theme that hides its window reads as working inside the theme', async (render, patch) => {
    const c = controlUp(() => 600);
    const line = (what, text) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}`);
    /* the phone's map (state, reason) and the copy (m) as the render says them while a theme hosts the map */
    const hosted = (state, reason, m) => {
        render.mirror = Object.assign({ mode: 'carplay', crop: 'dock_left', fps: 10, source: 'phone' }, m);
        render.state = state;
        render.page = state === 'showing' ? RENDER_PAGE : null;
        render.reason = reason;
        render._broadcast(Object.assign(render._status(), { hosted: 1 }));
    };
    c.open();
    patch.announce('patched', 'high', null);
    await until('patched', () => c.statusText() === 'Status: Patched');
    const copies = [
        { state: 'waiting', why: 'other' },
        { state: 'waiting', why: 'unknown' },
        { state: 'starting' },
        { state: 'retrying', why: 'exited', retry_s: 4 },
        { state: 'failed', why: 'too_many' },
        { state: 'waiting', why: 'blank' },
        { mode: 'test', state: 'starting', test_min: 12 }
    ];
    for (const m of copies) {
        const what = JSON.stringify(m);
        hosted('showing', RENDER_FPS, m);
        await until(`${what}, the phone's map showing: the copy's line`, () => /^Cluster map: Phone's map — /.test(c.summary()));
        hosted('frozen', 'the phone\'s cluster stream froze', m);
        await line(`${what}, frozen`, 'Picture frozen — reconnect the phone');
        hosted('idle', '', m);
        await line(`${what}, no phone's map`, 'Waiting for the map — open it in CarPlay');
        hosted('error', 'layer refused', m);
        await line(`${what}, an error`, 'Something is wrong — see More › Logs');
        hosted('starting', 'the stock map holds the slot', m);
        await line(`${what}, the phone's map starting`, 'Starting…');
    }
    /* the theme hides its window: the copy waits for it (not_hosted), the user is in the theme */
    hosted('idle', 'hidden by the app it is shown in', { state: 'waiting', why: 'not_hosted' });
    await line('the window hidden', 'Working inside the Cat Clusters theme');
    hosted('idle', 'hidden by the app it is shown in', { mode: 'test', state: 'waiting', why: 'not_hosted', test_min: 12 });
    await line('the window hidden during a test', 'Working inside the Cat Clusters theme');
    /* as without the copy */
    hosted('showing', RENDER_FPS, { mode: 'off', state: 'off' });
    await line('the copy off', 'Working inside the Cat Clusters theme');
    hosted('frozen', 'the phone\'s cluster stream froze', { mode: 'off', state: 'off' });
    await line('the copy off, frozen', 'Picture frozen — reconnect the phone');
    /* the copy on the cluster: its own line */
    hosted('showing', RENDER_FPS, { state: 'showing', source: 'mirror', rate: 10 });
    await line('the copy in the window', 'Copy of the centre screen');
    c.close();
});

/* ---- why the HUD map is not shown (the render's hud_why) ---- */

/* The HUD map line's words for each hud_why, and the short ones the main page's line ends with (none for '' and off). */
const HUD_WHY = {
    '': 'Showing', off: 'Off', disabled: 'Disabled after errors', no_renderer: 'No link to Cluster renderer',
    refused: 'Refused by Cluster renderer', no_phone_stream: 'The phone sends no cluster map',
    stream_lost: "Phone's map lost — reconnect the phone", no_picture: 'Waiting for the first frame',
    blank: 'The phone sends a blank map', frozen: 'Frozen', slot_stock: 'HUD taken by BMW', slot_foreign: 'HUD taken by another app',
    under_alert: 'A HUD test runs over it', waiting: 'Waiting for its turn', stalled: 'The phone stopped sending frames',
    shared: 'A Cat Clusters HUD theme draws over it'
};
const HUD_SHORT = Object.assign({}, HUD_WHY, { stream_lost: 'Reconnect the phone', slot_stock: 'Taken by BMW',
    slot_foreign: 'Taken by another app', under_alert: 'Test running', shared: 'Cat Clusters theme over it' });
delete HUD_SHORT[''];
delete HUD_SHORT.off;

test('the HUD map line says why the HUD map is not shown, for each hud_why the render says; the words of before from a render ' +
    'that does not say and for a code the app does not know; Russian', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    const c = control();
    c.open();
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('both, a render before hud_why', () => c.shownOn() === 'both' && c.hudText() === 'HUD map: Showing' &&
        c.renderStatus.hud_why === undefined);
    /* a render before hud_why: the words of 0.7.6, by hud_state; nothing at the end of the main page's line */
    for (const [hudState, text] of [['idle', 'Waiting for the phone'], ['starting', 'Starting…'], ['frozen', 'Frozen'], ['error', 'Error'],
        ['disabled', 'Disabled after errors'], ['showing', 'Showing']]) {
        render.hudState = hudState;
        render.announce(render.state, render.reason);
        await until(`no hud_why, ${hudState}`, () => c.renderStatus.hud_state === hudState && c.hudText() === `HUD map: ${text}`);
        assert.strictEqual(c.summary(), hudState === 'showing' ? 'Cluster map: Working on the cluster and the HUD' : 'Cluster map: Working',
            `no hud_why, ${hudState}: the main page's line as before`);
    }
    /* each code: its words, whatever hud_state says */
    render.hudState = 'idle';
    for (const why of Object.keys(HUD_WHY)) {
        render.hudWhy = why;
        render.hudReason = why ? `the render's words about ${why}` : '';
        render.announce(render.state, render.reason);
        await until(`hud_why "${why}"`, () => c.renderStatus.hud_why === why && c.hudText() === `HUD map: ${HUD_WHY[why]}`);
    }
    /* shared with the apps the render names (hud_others): the same words */
    render.hudWhy = 'shared';
    render.hudOthers = ['cat_clusters_hud'];
    render.announce(render.state, render.reason);
    await until('shared, the others named', () => JSON.stringify(c.renderStatus.hud_others) === '["cat_clusters_hud"]');
    assert.strictEqual(c.hudText(), `HUD map: ${HUD_WHY.shared}`, 'hud_others changes nothing');
    render.hudOthers = null;
    /* a code the app does not know: by hud_state, as before */
    render.hudWhy = 'something_new';
    render.announce(render.state, render.reason);
    await until('an unknown code', () => c.renderStatus.hud_why === 'something_new' && c.hudText() === 'HUD map: Waiting for the phone');
    render.hudState = 'frozen';
    render.announce(render.state, render.reason);
    await until('an unknown code, frozen', () => c.hudText() === 'HUD map: Frozen');
    /* the HUD off in Show on: Off, whatever the render said last */
    render.hudState = 'idle';
    render.hudWhy = 'stream_lost';
    render.announce(render.state, render.reason);
    await until('lost again', () => c.hudText() === "HUD map: Phone's map lost — reconnect the phone");
    await sleep(450);
    c.showOn('cluster');
    await until('the cluster alone', () => c.renderStatus.hud === 0 && c.renderStatus.hud_why === 'off' && c.hudText() === 'HUD map: Off');
    await sleep(450);
    c.showOn('both');
    await until('both again', () => c.renderStatus.hud === 1 && c.hudText() === "HUD map: Phone's map lost — reconnect the phone");
    try {
        i18n.setHmiLanguage('RUSSISCH');
        assert.strictEqual(c.hudText(), 'Карта на HUD: карта телефона потеряна — переподключите телефон');
        for (const [why, text] of [['no_phone_stream', 'телефон не шлёт карту для приборов'], ['no_picture', 'ждём первый кадр'],
            ['blank', 'телефон шлёт пустую карту'], ['frozen', 'изображение зависло'], ['stalled', 'телефон перестал слать кадры'],
            ['slot_stock', 'HUD занят BMW'], ['slot_foreign', 'HUD занят другим приложением'], ['under_alert', 'поверх идёт проба HUD'],
            ['shared', 'поверх рисует тема HUD Cat Clusters'], ['off', 'Выкл.'], ['disabled', 'отключена после ошибок'],
            ['no_renderer', 'нет связи с Cluster renderer']]) {
            render.hudWhy = why;
            render.announce(render.state, render.reason);
            await until(`${why} in Russian`, () => c.renderStatus.hud_why === why && c.hudText() === `Карта на HUD: ${text}`);
        }
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    c.close();
    assert.strictEqual(c.hudText(), 'HUD map: Unavailable', 'closed');
});

test('the main page\'s line with Show on both: why the HUD map is not shown at its end while the cluster\'s part works (the copy, ' +
    'the phone\'s map, a theme\'s), the cluster\'s part as Working where the line would not fit a row; nothing about the HUD while it ' +
    'shows or is off, from a render before hud_why, for a code the app does not know, while the cluster\'s part does not work, ' +
    'with the cluster or the HUD alone; Russian', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudWhy = '';
    const c = controlUp(() => 600);
    const line = (what, text) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}`);
    /* the render says why the HUD map is not shown (its hud_state with it), with the status's other fields as given */
    const hud = (why, hudState, fields) => {
        render.hudWhy = why;
        render.hudState = hudState || (why === '' || why === 'shared' ? 'showing' : 'idle');
        render._broadcast(Object.assign(render._status(), fields));
    };
    const mirror = (m) => {
        render.mirror = m && Object.assign({ mode: 'carplay', crop: 'map', fps: 10, source: 'phone' }, m);
        render.announce(render.state, render.reason);
    };
    c.open();
    patch.announce('patched', 'high', null);
    render.stream(true);
    await line('both, the HUD map shown', 'Working on the cluster and the HUD');
    /* each code, the phone's map on the cluster */
    for (const why of Object.keys(HUD_SHORT)) {
        hud(why);
        await line(`hud_why "${why}"`, `Working · HUD: ${HUD_SHORT[why]}`);
    }
    hud('frozen', 'showing');
    await line('the HUD map frozen, hud_state still showing: the cluster and the HUD fit', 'Working on the cluster and the HUD · HUD: Frozen');
    hud('shared');
    await line('shared: too wide with the cluster and the HUD', 'Working · HUD: Cat Clusters theme over it');
    hud('');
    await line('shown again', 'Working on the cluster and the HUD');
    hud('something_new');
    await line('a code the app does not know', 'Working');
    /* CarPlay on the centre screen, the copy on the cluster, the phone's stream lost: the HUD's map lost (this page on the
     * screen shuts the copy's gate: the owner's morning, in the next test) */
    mirror({ state: 'showing', source: 'mirror', rate: 10 });
    hud('stream_lost');
    await line('the copy, the phone\'s map lost', 'Copy of the centre screen · HUD: Reconnect the phone');
    assert.deepStrictEqual([c.renderStatus.source, c.renderStatus.hud_why, c.hudText()],
        ['mirror', 'stream_lost', "HUD map: Phone's map lost — reconnect the phone"]);
    try {
        i18n.setHmiLanguage('RUSSISCH');
        assert.strictEqual(c.summary(), 'Карта на приборах: работает · HUD: переподключите телефон',
            'Russian: the copy\'s words would not fit the row, Working in their place');
        hud('no_picture');
        await until('Russian, the copy fits', () => c.summary() === 'Карта на приборах: копия центрального экрана · HUD: ждём первый кадр');
        hud('stream_lost');
        await until('Russian, lost again', () => c.summary() === 'Карта на приборах: работает · HUD: переподключите телефон');
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    hud('off');
    await line('the render says off', 'Copy of the centre screen');
    hud('');
    await line('the HUD map shown', 'Copy of the centre screen');
    render.hudWhy = null;
    render.hudState = 'idle';
    render.announce(render.state, render.reason);
    await until('a render before hud_why: as before', () => c.renderStatus.hud_why === undefined && c.summary() === 'Cluster map: Copy of the centre screen' &&
        c.hudText() === 'HUD map: Waiting for the phone');
    /* the copy's test: its own line, minutes and all, whatever the HUD (its reason on More) */
    mirror({ mode: 'test', state: 'showing', source: 'mirror', test_min: 12 });
    hud('under_alert');
    await line('a test, the HUD under a probe', 'Copy of the centre screen (test, 12 min left)');
    hud('no_phone_stream');
    await until('a test, no phone stream', () => c.renderStatus.hud_why === 'no_phone_stream');
    assert.deepStrictEqual([c.summary(), c.hudText()], ['Cluster map: Copy of the centre screen (test, 12 min left)',
        'HUD map: The phone sends no cluster map'], 'a test: its own line, the HUD\'s reason on More');
    hud('frozen');
    mirror({ mode: 'test', state: 'showing', source: 'mirror', test_min: 5 });
    await line('a test, the HUD frozen', 'Copy of the centre screen (test, 5 min left)');
    try {
        i18n.setHmiLanguage('RUSSISCH');
        hud('no_phone_stream');
        mirror({ mode: 'test', state: 'showing', source: 'mirror', test_min: 12 });
        await until('Russian, a test', () => c.summary() === 'Карта на приборах: копия центрального экрана (проверка, ещё 12 мин)');
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    hud('');
    await line('a test, the HUD map shown', 'Copy of the centre screen (test, 12 min left)');
    /* the copy chosen, the phone's map on the cluster, and why */
    mirror({ state: 'waiting', why: 'other' });
    hud('frozen');
    await line('the phone\'s map, fits', "Phone's map — CarPlay is not on the screen · HUD: Frozen");
    hud('slot_stock');
    await line('the phone\'s map, too wide', 'Working · HUD: Taken by BMW');
    /* a Cat Clusters theme's window */
    render.mirror = null;
    hud('slot_stock', null, { hosted: 1 });
    await line('a theme, fits', 'Working inside the Cat Clusters theme · HUD: Taken by BMW');
    hud('stream_lost', null, { hosted: 1 });
    await until('a theme, the phone\'s map lost', () => c.hostedMap() && c.renderStatus.hud_why === 'stream_lost');
    assert.strictEqual(c.summary(), 'Cluster map: Working · HUD: Reconnect the phone', 'a theme, too wide');
    hud('stream_lost', null, { state: 'idle', reason: 'hidden by the app it is shown in', hosted: 1 });
    await line('a theme hiding its window', 'Working · HUD: Reconnect the phone');
    /* the cluster's part does not work: its own line alone */
    render._set('frozen', 'sail', null, 'the phone\'s cluster stream froze');
    await line('the cluster frozen', 'Picture frozen — reconnect the phone');
    render._set('idle', 'sail', null, 'Stream lost: the stream arrives with nothing decoded since 00:19:58');
    await line('the cluster\'s map lost', "Phone's map lost — reconnect the phone");
    render._set('idle', 'sail', null, '');
    await line('the cluster waiting', 'Waiting for the map — open it in CarPlay');
    render._set('starting', 'sail', null, null);
    await line('the cluster starting', 'Starting…');
    /* the cluster alone: nothing about the HUD, whatever a status says */
    mirror({ state: 'showing', source: 'mirror', rate: 10 });
    await line('the copy, both', 'Copy of the centre screen · HUD: Reconnect the phone');
    await sleep(450);
    c.showOn('cluster');
    await until('the cluster alone', () => c.renderStatus.hud === 0 && c.shownOn() === 'cluster');
    await line('the cluster alone', 'Copy of the centre screen');
    render._broadcast(Object.assign(render._status(), { hud_why: 'stream_lost', hud_reason: 'Stream lost' }));
    await until('a status that says stream_lost', () => c.renderStatus.hud_why === 'stream_lost');
    assert.deepStrictEqual([c.summary(), c.hudText()], ['Cluster map: Copy of the centre screen', 'HUD map: Off'], 'the cluster alone');
    render.stream(true);
    mirror({ mode: 'off', state: 'off' });
    await line('the phone\'s map, the cluster alone', 'Working');
    /* the HUD alone: its own lines, as before */
    await sleep(450);
    c.showOn('hud');
    await until('the HUD alone', () => c.renderStatus.cluster === 0 && c.renderStatus.hud === 1 && patch.map.hud === 1);
    hud('shared');
    await line('the HUD alone, shared', 'Working · HUD: Cat Clusters theme over it');
    assert.strictEqual(c.hudText(), 'HUD map: A Cat Clusters HUD theme draws over it');
    c.close();
});

test('the owner\'s morning: an update installed during CarPlay lost the phone\'s map; this page on the centre screen shuts the ' +
    'copy\'s gate, so the cluster shows the phone\'s map, lost too: the main page\'s line says reconnect the phone, as Cat Clusters ' +
    'does, with the copy chosen or not, in a theme\'s window or not, on the cluster alone or with the HUD; Russian', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudWhy = '';
    const c = controlUp(() => 600);
    const line = (what, text) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}`);
    c.open();
    patch.announce('patched', 'high', null);
    render.stream(true);
    await line('both, the HUD map shown', 'Working on the cluster and the HUD');
    const LOST = 'Stream lost: the stream arrives with nothing decoded since 00:19:58';
    render.mirror = { mode: 'carplay', crop: 'map', fps: 10, source: 'phone', state: 'waiting', why: 'other' };
    render.hudWhy = 'stream_lost';
    render.hudState = 'idle';
    render.hudReason = LOST;
    render._set('idle', 'sail', null, LOST);
    await line('the copy chosen, this page on the screen, the phone\'s map lost', "Phone's map lost — reconnect the phone");
    assert.deepStrictEqual([c.renderStatus.source, c.renderStatus.mirror_state, c.renderStatus.mirror_screen, c.hudText()],
        ['phone', 'waiting', 'other', "HUD map: Phone's map lost — reconnect the phone"], 'the status of that morning');
    try {
        i18n.setHmiLanguage('RUSSISCH');
        assert.deepStrictEqual([c.summary(), c.hudText()], ['Карта на приборах: карта телефона потеряна — переподключите телефон',
            'Карта на HUD: карта телефона потеряна — переподключите телефон'], 'Russian: both lines say the same');
        /* where the whole line would not fit a row: in short */
        i18n.setHmiLanguage('NORWEGISCH');
        assert.strictEqual(c.summary(), 'Kart i instrumentpanel: Koble til telefonen på nytt', 'Norwegian: too wide, in short');
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    render._broadcast(Object.assign(render._status(), { hosted: 1 }));
    await until('in a theme\'s window', () => c.renderStatus.hosted === 1);
    assert.strictEqual(c.summary(), "Cluster map: Phone's map lost — reconnect the phone", 'in a theme\'s window');
    render.mirror = { mode: 'off', crop: 'map', fps: 10, state: 'off' };
    render._set('idle', 'sail', null, 'Stream lost: the decoder gave up its sequence at 00:20:01 and waits for a keyframe');
    await until('the copy not chosen', () => c.renderStatus.mirror === 'off');
    assert.strictEqual(c.summary(), "Cluster map: Phone's map lost — reconnect the phone", 'the copy not chosen, the decoder gave up');
    await sleep(450);
    c.showOn('cluster');
    await until('the cluster alone', () => c.renderStatus.hud === 0 && c.shownOn() === 'cluster');
    await line('the cluster alone', "Phone's map lost — reconnect the phone");
    /* not for another reason, nor while the map shows (its picture kept) */
    render._set('idle', 'sail', null, 'waiting for the stream');
    await line('another reason', 'Waiting for the map — open it in CarPlay');
    render._set('showing', 'sail', 'map', LOST);
    await line('the map showing with the stream\'s reason', 'Working');
    c.close();
});

test('the main page\'s line with Show on the HUD alone: why the HUD map is not shown, where the HUD\'s own words say more than its ' +
    'state\'s (the phone\'s map lost, BMW or another app holding the HUD, a probe over it, the first frame, frames stopped, a theme ' +
    'over it); the state\'s lines otherwise and from a render before hud_why; Russian', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.cluster = 0; patch.map.cluster = 0;
    render.hudWhy = '';
    const c = controlUp(() => 600);
    const line = (what, text) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}`);
    c.open();
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('the HUD alone', () => c.shownOn() === 'hud' && c.renderStatus.hud_state === 'showing');
    render._set('off', 'sail', null, '');
    await line('shown', 'Working on the HUD');
    const hud = (why, hudState) => {
        render.hudWhy = why;
        render.hudState = hudState;
        render._broadcast(render._status());
    };
    for (const [why, hudState, text] of [
        ['stream_lost', 'idle', "Phone's map lost — reconnect the phone"], ['slot_stock', 'starting', 'HUD taken by BMW'],
        ['slot_foreign', 'starting', 'HUD taken by another app'], ['under_alert', 'starting', 'A HUD test runs over it'],
        ['no_picture', 'idle', 'Waiting for the first frame'], ['stalled', 'idle', 'The phone stopped sending frames'],
        ['shared', 'showing', 'Working · HUD: Cat Clusters theme over it'], ['', 'showing', 'Working on the HUD'],
        ['no_phone_stream', 'idle', 'Waiting for the map — open it in CarPlay'], ['blank', 'idle', 'Waiting for the map — open it in CarPlay'],
        ['waiting', 'starting', 'Starting…'], ['frozen', 'frozen', 'Picture frozen — reconnect the phone'],
        ['refused', 'error', 'Something is wrong — see More › Logs'], ['disabled', 'disabled', 'Something is wrong — see More › Logs'],
        ['something_new', 'starting', 'Starting…'], ['constructor', 'starting', 'Starting…'], [null, 'starting', 'Starting…']]) {
        hud(why, hudState);
        await until(`HUD alone, ${why}, ${hudState}`, () => c.renderStatus.hud_state === hudState &&
            c.renderStatus.hud_why === (why === null ? undefined : why));
        assert.strictEqual(c.summary(), `Cluster map: ${text}`, `HUD alone, ${why}`);
    }
    try {
        i18n.setHmiLanguage('RUSSISCH');
        hud('slot_stock', 'starting');
        await until('Russian, BMW', () => c.summary() === 'Карта на приборах: HUD занят BMW');
        hud('stream_lost', 'idle');
        await until('Russian, lost', () => c.summary() === 'Карта на приборах: карта телефона потеряна — переподключите телефон');
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    c.close();
});

test('the HUD feed without its link to cluster-render while it or iDrive starts: Starting or Waiting for iDrive to start on ' +
    'HUD map, nothing at the end of the main page\'s line; once started, its own words', async (render, patch) => {
    render.hud = 1; patch.map.hud = 1;
    render.hudWhy = '';
    let up = 30;
    const c = controlUp(() => up);
    const line = (what, text) => until(`${what}: "${text}"`, () => c.summary() === `Cluster map: ${text}`);
    c.open();
    patch.announce('patched', 'high', null);
    render.hudWhy = 'no_renderer';
    render.hudState = 'starting';
    render.hudReason = 'waiting for the cluster renderer';
    render._set('starting', 'sail', null, 'waiting for the cluster renderer');
    await line('iDrive starting, both feeds waiting', 'Waiting for iDrive to start');
    assert.strictEqual(c.hudText(), 'HUD map: Starting…', 'the HUD feed starting');
    render.hudState = 'error';
    render.hudReason = 'cluster renderer not reachable';
    render._set('error', 'sail', null, 'cluster renderer not reachable');
    await until('iDrive starting, 15 s on', () => c.renderStatus.hud_state === 'error');
    assert.strictEqual(c.summary(), 'Cluster map: Waiting for iDrive to start', 'iDrive starting, 15 s on');
    assert.strictEqual(c.hudText(), 'HUD map: Waiting for iDrive to start', 'the HUD feed past its first seconds, iDrive starting');
    try {
        i18n.setHmiLanguage('RUSSISCH');
        assert.strictEqual(c.hudText(), 'Карта на HUD: ждёт запуска iDrive', 'Russian');
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    render.stream(true);
    await line('the cluster shown, the HUD\'s feed still without its link', 'Working');
    up = 600;
    render.hudState = 'starting';
    render.hudReason = 'waiting for the cluster renderer';
    render._broadcast(render._status());
    await until('a reconnect, started', () => c.renderStatus.hud_state === 'starting' && c.hudText() === 'HUD map: Starting…');
    assert.strictEqual(c.summary(), 'Cluster map: Working', 'a reconnect of the HUD\'s feed: nothing at the end');
    render.hudState = 'error';
    render.hudReason = 'cluster renderer not reachable';
    render._broadcast(render._status());
    await line('started, the HUD\'s feed without its link', 'Working · HUD: No link to Cluster renderer');
    assert.strictEqual(c.hudText(), 'HUD map: No link to Cluster renderer', 'its own words');
    c.close();
});

test('the copy as the render takes its commands: a second test starts again from 15 minutes, a test ended without CarPlay on the ' +
    'screen gives the phone\'s map, a mode ends a test; a choice or a test takes the copy out of failed, a crop or a frame rate only ' +
    'out of the grabber\'s own failures', async (render, patch) => {
    render.mirror = { mode: 'carplay', crop: 'dock_left', fps: 10, state: 'waiting', why: 'other' };
    const c = controlUp(() => 600);
    const say = (m) => {
        Object.assign(render.mirror, m);
        render.announce(render.state, render.reason);
    };
    c.open();
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('the phone\'s map, the copy waiting', () => c.summary() === "Cluster map: Phone's map — CarPlay is not on the screen");
    c.testMirror();
    await until('a test', () => c.mirrorTesting() && c.mirrorText() === 'Screen copy: Starting…');
    say({ state: 'showing', source: 'mirror', rate: 10, test_min: 3 });
    await until('the copy in a test', () => c.summary() === 'Cluster map: Copy of the centre screen (test, 3 min left)');
    /* the app sends a test only while none runs: the render's answer to a second one, as it is */
    c.render.send({ cmd: 'mirror', test: '15' });
    await until('again from 15 minutes', () => c.mirrorTestText() === 'Stop the test (15 min left)' &&
        c.summary() === 'Cluster map: Copy of the centre screen (test, 15 min left)');
    c.testMirror();
    await until('the test ended, CarPlay not on the screen: the phone\'s map', () => !c.mirrorTesting() && c.mirrorMode() === 'carplay' &&
        c.renderStatus.source === 'phone' && c.mirrorText() === 'Screen copy: Waiting for CarPlay on the screen' &&
        c.summary() === "Cluster map: Phone's map — CarPlay is not on the screen");
    /* the app sends no mode during a test: the render's answer to one, as it is */
    c.testMirror();
    await until('a test again', () => c.mirrorTesting());
    c.render.send({ cmd: 'mirror', mode: 'off' });
    await until('a mode ends the test', () => !c.mirrorTesting() && c.mirrorMode() === 'off' && c.renderStatus.mirror_test_min === 0 &&
        c.mirrorText() === 'Screen copy: Off' && c.summary() === 'Cluster map: Working');
    c.setMirror('carplay');
    await until('the copy chosen', () => c.renderStatus.mirror === 'carplay');
    /* the grabber failed too often: the next frame rate lets go of it */
    say({ state: 'failed', why: 'too_many' });
    await until('too many failures', () => c.mirrorText() === 'Screen copy: Not working: too many failures');
    c.nextMirrorFps();
    await until('a frame rate: no longer failed', () => c.renderStatus.mirror_fps === 15 &&
        c.mirrorText() === 'Screen copy: Waiting for CarPlay on the screen');
    /* the render restarted during the copy: a crop does not let go of it, a test or the choice does */
    say({ state: 'failed', why: 'crash' });
    await until('held off', () => c.renderStatus.mirror_why === 'crash');
    const held = c.mirrorText();
    c.nextMirrorCrop();
    await until('a crop', () => c.renderStatus.mirror_crop === 'dock_right');
    assert.strictEqual(c.mirrorText(), held, 'a crop: still held off');
    c.testMirror();
    await until('a test lets go', () => c.mirrorTesting() && c.mirrorText() === 'Screen copy: Starting…');
    c.testMirror();
    await until('the test ended', () => !c.mirrorTesting() && c.mirrorText() === 'Screen copy: Waiting for CarPlay on the screen');
    say({ state: 'failed', why: 'crash' });
    await until('held off again', () => c.mirrorText() === held);
    c.setMirror('carplay');
    await until('the choice again lets go', () => c.mirrorText() === 'Screen copy: Waiting for CarPlay on the screen');
    assert.deepStrictEqual(mirrorCmds(patch), [], 'never to patchd');
    c.close();
});

const applies = (patch) => patch.received.filter((m) => m.cmd === 'apply');

test('the snapshot from a render without it: not known, nothing sent, a dash', async (render, patch) => {
    const c = control();
    assert.deepStrictEqual([c.snapshotSupported(), c.canSnapshot()], [null, false], 'closed: not known');
    c.open();
    patch.res = SIZE;
    patch.announce('patched', 'high', null);
    render.stream(true);
    await until('patched, the map up', () => c.statusText() === 'Status: Patched' && c.renderStatus && c.renderStatus.state === 'showing');
    assert.deepStrictEqual([c.snapshotSupported(), c.canSnapshot(), c.snapshotText(), c.snapshotRows()],
        [false, false, 'Snapshot: —', ['Snapshot: —', '', '']], 'a render without the snapshot');
    c.takeSnapshot();
    await sleep(100);
    assert.deepStrictEqual([render.count('snapshot'), patch.count('snapshot')], [0, 0], 'nothing sent');
    c.close();
});

test('CarPlay\'s views no longer offered: no pick in the app; with map saved Patch sends no view; a test view (wide, classic) ' +
    'saved or running reads Update needed and Patch sends view map, one press back; another plan\'s safe area is outdated',
async (render, patch) => {
    const MAP = { cmd: 'apply', panel: 'high', mode: 'avb' }, BACK = Object.assign({ view: 'map' }, MAP);
    patch.viewSpacingMs = 0;   /* the test views were chosen long before */
    /* a test build chose wide and patched with it: the patch in effect, patchd plans wide at every Patch without a view */
    Object.assign(patch, { view: 'wide', viewApplied: 'wide', res: SIZE, safe: null, mapurl: 'map' });
    patch.announce('patched', 'high', null);
    const c = control();
    ['viewSupported', 'viewOffered', 'view', 'canChooseView', 'setView', 'viewHintRows'].forEach((m) =>
        assert.strictEqual(c[m], undefined, `no ${m}()`));
    c.open();
    await until('wide in effect: Update needed, Patch offered (the main page\'s too)', () => c.patchStatus &&
        c.patchStatus.view_applied === 'wide' && c.statusText() === 'Status: Update needed' && c.canEnable() && c.canFix());
    c.enableMap();
    await until('one press: patched with map', () => applies(patch).length === 1 && !c.busy() &&
        c.patchStatus.view === 'map' && c.patchStatus.view_applied === 'map' && c.statusText() === 'Status: Patched');
    assert.deepStrictEqual(applies(patch), [BACK], 'Patch: view map');
    assert.deepStrictEqual([c.canEnable(), c.canFix()], [false, false], 'map in effect: no Patch to offer');
    /* Remove patch, then Patch: map saved, no view sent */
    c.disableMap();
    await until('removed', () => !c.busy() && c.canEnable() && c.statusText() === 'Status: Not patched');
    c.enableMap();
    await until('patched again', () => applies(patch).length === 2 && !c.busy() && c.statusText() === 'Status: Patched');
    assert.deepStrictEqual(applies(patch)[1], MAP, 'map saved: Patch sends no view');
    /* how patchd's status reads: a test view saved or running, or another plan's safe area, is a patch to update */
    const reads = (view, applied, safe, mapurl, text) => {
        Object.assign(patch, { view, viewApplied: applied, safe, mapurl });
        patch._broadcast(patch._status());
        return until(`${view} saved, ${applied} running, safe ${safe}, mapurl ${mapurl}: ${text}`, () =>
            c.patchStatus.view === view && c.patchStatus.view_applied === applied && c.patchStatus.safe === safe &&
            c.patchStatus.mapurl === mapurl && c.statusText() === text && c.canEnable() === (text === 'Status: Update needed'));
    };
    await reads('map', 'map', null, 'map', 'Status: Patched');
    await reads('map', 'map', '504x368+286+72', 'map', 'Status: Update needed');
    await reads('wide', 'wide', null, 'map', 'Status: Update needed');
    await reads('wide', 'wide', '504x368+286+72', 'map', 'Status: Update needed');
    await reads('classic', 'classic', null, 'off', 'Status: Update needed');
    await reads('classic', 'classic', '504x368+286+72', 'off', 'Status: Update needed');
    await reads('map', 'classic', null, 'off', 'Status: Update needed');
    await reads('wide', 'map', null, 'map', 'Status: Update needed');
    await reads('map', 'map', null, 'outdated', 'Status: Update needed');
    await reads('map', null, null, 'map', 'Status: Patched');
    /* the classic plan still running with map saved: Patch sends map all the same */
    await reads('map', 'classic', null, 'off', 'Status: Update needed');
    c.enableMap();
    await until('patched with map', () => applies(patch).length === 3 && !c.busy() && c.patchStatus.view_applied === 'map' &&
        c.statusText() === 'Status: Patched');
    assert.deepStrictEqual(applies(patch)[2], BACK);
    /* removed while classic is saved: Patch sends map */
    patch.view = 'classic';
    c.disableMap();
    await until('removed, classic saved', () => !c.busy() && c.canEnable() && c.patchStatus.view === 'classic');
    c.enableMap();
    await until('patched with map', () => applies(patch).length === 4 && !c.busy() && c.patchStatus.view === 'map' &&
        c.patchStatus.view_applied === 'map' && c.statusText() === 'Status: Patched');
    assert.deepStrictEqual(applies(patch)[3], BACK);
    assert(!render.received.some((m) => 'view' in m), 'the render never sent a view');
    c.close();
});

test('a patchd before the views (no view fields): Patch sends no view, its patch not outdated for it', async (render, patch) => {
    const c = control();
    c.open();
    await until('not patched', () => c.statusText() === 'Status: Not patched' && c.canEnable() && c.patchStatus.view === undefined);
    c.enableMap();
    await until('patched', () => applies(patch).length === 1 && !c.busy() && c.statusText() === 'Status: Patched' && !c.canEnable());
    assert.deepStrictEqual(applies(patch), [{ cmd: 'apply', panel: 'high', mode: 'avb' }]);
    c.close();
});

test('the snapshot of the centre screen: one command to the render, none to patchd; its line for every state, the render\'s words ' +
    'after them over up to three rows; greyed while one is taken; Russian as locales/ru.json has it', async (render, patch) => {
    render.snapshot = { state: 'none' };
    render.snapshotMs = { settle: 30, blind: 60, max: 150, take: 200 };
    const c = control();
    c.open();
    await until('the render takes it', () => c.snapshotSupported() === true && c.canSnapshot() && c.snapshotText() === 'Snapshot: —');
    assert.deepStrictEqual(c.snapshotRows(), ['Snapshot: —', '', '']);
    const WAIT = 'Snapshot: Open CarPlay on the centre screen — snapshot in 2 s';
    const READY = ['Snapshot: Ready, goes into the logs', '— 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05', ''];
    c.takeSnapshot();
    await until('waiting', () => c.snapshotText() === WAIT && c.canSnapshot());
    assert.deepStrictEqual(c.snapshotRows(), [WAIT, '', ''], 'one row');
    await until('no CarPlay', () => c.snapshotText() === 'Snapshot: Not taken: no CarPlay on the centre screen in 120 s');
    /* a press while it waits starts the wait again */
    c.takeSnapshot();
    await until('waiting again', () => c.snapshotText() === WAIT);
    await sleep(100);
    c.takeSnapshot();
    await until('again from the start', () => render.count('snapshot') === 3);
    await sleep(80);
    assert.strictEqual(c.snapshotText(), WAIT, 'still waiting');
    render.centreScreen(true);
    await until('taking: greyed', () => c.snapshotText() === 'Snapshot: Taking…' && !c.canSnapshot());
    c.takeSnapshot();
    await until('ready', () => c.snapshotRows().join('|') === READY.join('|') && c.canSnapshot());
    assert.strictEqual(c.snapshotText(), 'Snapshot: Ready, goes into the logs — 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05');
    assert.strictEqual(render.count('snapshot'), 3, 'a press while taking: nothing sent');
    /* no reading of the centre screen: taken after the blind wait */
    render.centre = null;
    c.takeSnapshot();
    await until('blind, then ready', () => c.snapshotRows().join('|') === READY.join('|') && render.count('snapshot') === 4);
    /* the render's states as it says them */
    const says = (state, detail, rows) => {
        render.snapshot = { state, detail };
        render.announce(render.state, render.reason);
        return until(`${state} "${detail}"`, () => c.snapshotRows().join('|') === rows.join('|'));
    };
    /* busy: another snapshot's, its words; none: try again later; the copy no longer has a line of its own (the
     * render pauses the copy for a snapshot) */
    await says('busy', 'an earlier snapshot\'s grabber (pid 12345) has not gone',
        ['Snapshot: Busy, try again later', '— an earlier snapshot\'s grabber (pid 12345) has not gone', '']);
    await says('busy', '', ['Snapshot: Busy, try again later', '', '']);
    render.mirror = { mode: 'carplay', crop: 'map', fps: 10, state: 'showing', source: 'mirror', tune: true };
    render.announce(render.state, render.reason);
    await until('the copy on', () => c.mirrorMode() === 'carplay' && c.renderStatus.snapshot === 'busy');
    await says('busy', '', ['Snapshot: Busy, try again later', '', '']);
    render.mirror = null;
    await says('ok', '', ['Snapshot: Ready, goes into the logs', '', '']);
    await says('failed', '', ['Snapshot: Not taken: —', '', '']);
    await says('failed', 'timeout', ['Snapshot: Not taken: timeout', '', '']);
    await says('later', 'a state the app does not know', ['Snapshot: later', '', '']);
    const long = 'grabber exit 1: libva info: VA-API version 1.14.0; libva error: vaGetDriverNameByIndex() failed with unknown libva error, ' +
        'driver_name = (null) after 0.4 s';
    render.snapshot = { state: 'failed', detail: long };
    render.announce(render.state, render.reason);
    await until('the long words', () => c.snapshotRows()[0].startsWith('Snapshot: Not taken: grabber exit 1:') && c.snapshotRows()[2] !== '');
    assert(c.snapshotRows().every((r) => r.length <= 70) && c.snapshotRows().join(' ') === `Snapshot: Not taken: ${long}`,
        `the render's words over three rows of at most 70: ${JSON.stringify(c.snapshotRows())}`);
    /* Russian */
    try {
        i18n.setHmiLanguage('RUSSISCH');
        await says('waiting', 'waiting for CarPlay on the centre screen (37 s left)',
            ['Снимок: откройте CarPlay на центральном экране — снимок через 2 с', '', '']);
        await says('taking', '', ['Снимок: идёт съёмка…', '', '']);
        await says('ok', '1920x720 JPEG, 183 KB, 0.6 s, 18:42:05', ['Снимок: готов, попадёт в журналы', '— 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05', '']);
        assert.strictEqual(c.snapshotText(), 'Снимок: готов, попадёт в журналы — 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05');
        await says('failed', 'no grabber', ['Снимок: не вышел: no grabber', '', '']);
        await says('busy', '', ['Снимок: занято, попробуйте позже', '', '']);
        await says('none', '', ['Снимок: —', '', '']);
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    assert.strictEqual(patch.count('snapshot'), 0, 'none to patchd');
    c.close();
    assert.deepStrictEqual([c.snapshotSupported(), c.canSnapshot(), c.snapshotText()], [null, false, 'Snapshot: —'], 'closed');
    c.takeSnapshot();
    await sleep(50);
    assert.strictEqual(render.count('snapshot'), 4, 'nothing sent once closed');
});

test('a snapshot during the copy: taken, the render pausing the copy for it, its words ending with what the copy shows; ' +
    'the app sends the copy nothing for it', async (render, patch) => {
    render.snapshot = { state: 'none' };
    render.snapshotMs = { settle: 30, blind: 60, max: 150, take: 150 };
    render.centre = true;
    render.mirror = { mode: 'carplay', crop: 'map', fps: 10, state: 'showing', source: 'mirror', screen: 'carplay', tune: true };
    render.guide(true);
    const c = control();
    c.open();
    await until('the copy with a route', () => c.canSnapshot() && c.mirrorCropText() === 'Crop: Map only (auto), with a route');
    c.takeSnapshot();
    await until('taking, the copy paused', () => c.snapshotText() === 'Snapshot: Taking…' && render.copyHeld && !c.canSnapshot());
    await until('ready', () => c.snapshotText() === 'Snapshot: Ready, goes into the logs — 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05, route' &&
        !render.copyHeld && c.canSnapshot());
    assert.deepStrictEqual(c.snapshotRows(), ['Snapshot: Ready, goes into the logs', '— 1920x720 JPEG, 183 KB, 0.6 s, 18:42:05, route', '']);
    assert.strictEqual(render.copyHolds, 1, 'the copy paused once');
    assert.deepStrictEqual(mirrorCmds(render), [], 'nothing sent to the copy');
    assert.deepStrictEqual([render.count('snapshot'), patch.count('snapshot')], [1, 0]);
    c.close();
});

test('the copy\'s crop with a render that has the fine-tune: the map alone (the render\'s pick with a route or without), the map with ' +
    'Google\'s cards, the whole screen, in turn; another crop Custom, a press back to the first; Russian', async (render, patch) => {
    render.mirror = { mode: 'carplay', crop: 'map', fps: 10, state: 'waiting', why: 'other', tune: true };
    render.mirrorMs = { free: 150, remake: 250 };
    const c = control();
    c.open();
    await until('the map alone, no route', () => c.mirrorTuneSupported() === true &&
        c.mirrorCropText() === 'Crop: Map only (auto), without a route' && c.renderStatus.mirror_rect === '396,176,1280,544');
    render.guide(true);
    await until('with a route at once', () => c.mirrorCropText() === 'Crop: Map only (auto), with a route' &&
        c.renderStatus.mirror_rect === '822,284,968,412' && c.renderStatus.mirror_crop_now === 'route');
    for (const [crop, text] of [['map_cards', "Crop: Map with Google's cards"], ['full', 'Crop: Whole screen'],
        ['map', 'Crop: Map only (auto), with a route']]) {
        c.nextMirrorCrop();
        await until(crop, () => render.mirror.crop === crop && c.mirrorCropText() === text);
        assert.strictEqual(c.renderStatus.mirror_crop_now, crop === 'map' ? 'route' : '', 'the pick said only for map');
    }
    render.guide(false);
    await sleep(80);
    assert.strictEqual(c.mirrorCropText(), 'Crop: Map only (auto), with a route', 'the route\'s view a while after the guidance stops');
    await until('then the map around the car', () => c.mirrorCropText() === 'Crop: Map only (auto), without a route');
    for (const other of ['dock_left', 'dock_right', 'map_route', 'map_free', '128,0,1632,720']) {
        render.mirror.crop = other;
        render.announce(render.state, render.reason);
        await until(`${other}: custom`, () => c.mirrorCropText() === 'Crop: Custom');
    }
    c.nextMirrorCrop();
    await until('back to the first', () => render.mirror.crop === 'map' && c.mirrorCropText() === 'Crop: Map only (auto), without a route');
    assert.deepStrictEqual(mirrorCmds(render), ['map_cards', 'full', 'map', 'map'].map((crop) => ({ cmd: 'mirror', crop })),
        'one command a press, the three crops in turn');
    assert.deepStrictEqual(mirrorCmds(patch), [], 'never to patchd');
    try {
        i18n.setHmiLanguage('RUSSISCH');
        assert.strictEqual(c.mirrorCropText(), 'Обрезка: только карта (авто), без маршрута');
        render.guide(true);
        await until('с маршрутом', () => c.mirrorCropText() === 'Обрезка: только карта (авто), с маршрутом');
        for (const [crop, text] of [['map_cards', 'Обрезка: карта и подсказки Google'], ['full', 'Обрезка: весь экран'], ['dock_left', 'Обрезка: своя']]) {
            render.mirror.crop = crop;
            render.announce(render.state, render.reason);
            await until(crop, () => c.mirrorCropText() === text);
        }
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    c.close();
    assert.strictEqual(c.mirrorCropText(), 'Crop: —', 'closed');
});

test('the copy\'s fine-tune: offered while the copy is chosen or tested with a render that has it; Larger, Smaller, Higher and ' +
    'Lower one command a press, greyed at the render\'s ends; Reset sends what is not there yet; the line; Russian', async (render, patch) => {
    render.mirror = { mode: 'off', crop: 'map', fps: 10, state: 'off', tune: true };
    const c = control();
    const can = () => [c.canZoomMirror(1), c.canZoomMirror(-1), c.canShiftMirror('up'), c.canShiftMirror('down'), c.canResetMirrorTune()];
    assert.deepStrictEqual([c.mirrorTuneSupported(), c.mirrorTuneOffered(), c.mirrorTuneText()], [null, null, 'Scale: —, shift: —'], 'closed');
    c.open();
    await until('the render has it, the copy not chosen', () => c.mirrorTuneSupported() === true && c.mirrorTuneOffered() === false);
    assert.deepStrictEqual(can(), [false, false, false, false, false], 'not offered: greyed');
    assert.strictEqual(c.mirrorTuneText(), 'Scale: 0, shift: None');
    c.zoomMirror(1);
    c.shiftMirror('up');
    c.resetMirrorTune();
    await sleep(50);
    assert.deepStrictEqual(mirrorCmds(render), [], 'not offered: nothing sent');
    c.setMirror('carplay');
    await until('the copy chosen: offered', () => c.mirrorTuneOffered() === true &&
        JSON.stringify(can()) === JSON.stringify([true, true, true, true, false]));
    const step = async (act, text) => {
        act();
        await until(text, () => c.mirrorTuneText() === text);
    };
    await step(() => c.zoomMirror(1), 'Scale: +1, shift: None');
    assert.strictEqual(c.canResetMirrorTune(), true, 'Reset once something is to reset');
    assert.strictEqual(c.renderStatus.mirror_rect, '460,218,1152,490', 'the render\'s rect: 0.9 of it around the car (1034,590)');
    await step(() => c.shiftMirror('up'), 'Scale: +1, shift: up 1');
    await step(() => c.shiftMirror('up'), 'Scale: +1, shift: up 2');
    await step(() => c.shiftMirror('left'), 'Scale: +1, shift: up 2, left 1');
    await step(() => c.shiftMirror('right'), 'Scale: +1, shift: up 2');
    for (const text of ['up 1', 'None', 'down 1']) {
        await step(() => c.shiftMirror('down'), `Scale: +1, shift: ${text}`);
    }
    await step(() => c.zoomMirror(-1), 'Scale: 0, shift: down 1');
    await step(() => c.zoomMirror(-1), 'Scale: -1, shift: down 1');
    c.zoomMirror(0);
    c.zoomMirror(2);
    c.shiftMirror('north');
    /* the render's ends: the scale -5..5, the shift 10 steps each way */
    Object.assign(render.mirror, { zoom: 5, dx: 0, dy: -10 });
    render.announce(render.state, render.reason);
    await until('at the top ends', () => JSON.stringify(can()) === JSON.stringify([false, true, false, true, true]) &&
        c.mirrorTuneText() === 'Scale: +5, shift: up 10');
    Object.assign(render.mirror, { zoom: -5, dy: 10 });
    render.announce(render.state, render.reason);
    await until('at the bottom ends', () => JSON.stringify(can()) === JSON.stringify([true, false, true, false, true]) &&
        c.mirrorTuneText() === 'Scale: -5, shift: down 10');
    const n = mirrorCmds(render).length;
    c.zoomMirror(-1);
    c.shiftMirror('down');
    await sleep(50);
    assert.strictEqual(mirrorCmds(render).length, n, 'past an end: nothing sent');
    /* Reset: the scale and the shift, each only when it is not there yet */
    c.resetMirrorTune();
    await until('reset', () => c.mirrorTuneText() === 'Scale: 0, shift: None' && !c.canResetMirrorTune());
    assert.deepStrictEqual(mirrorCmds(render).slice(n), [{ cmd: 'mirror', zoom: '0' }, { cmd: 'mirror', shift: 'reset' }]);
    c.resetMirrorTune();
    Object.assign(render.mirror, { dx: 3 });
    render.announce(render.state, render.reason);
    await until('right 3', () => c.mirrorTuneText() === 'Scale: 0, shift: right 3');
    c.resetMirrorTune();
    await until('the shift reset', () => c.mirrorTuneText() === 'Scale: 0, shift: None');
    Object.assign(render.mirror, { zoom: 2 });
    render.announce(render.state, render.reason);
    await until('+2', () => c.mirrorTuneText() === 'Scale: +2, shift: None');
    c.resetMirrorTune();
    await until('the scale reset', () => c.mirrorTuneText() === 'Scale: 0, shift: None');
    assert.deepStrictEqual(mirrorCmds(render).slice(n + 2), [{ cmd: 'mirror', shift: 'reset' }, { cmd: 'mirror', zoom: '0' }],
        'Reset: only what is not there yet');
    assert.deepStrictEqual(mirrorCmds(render).slice(0, n).filter((m) => !m.mode), ['+1', 'up', 'up', 'left', 'right', 'down', 'down', 'down',
        '-1', '-1'].map((v) => (/^[+-]/.test(v) ? { cmd: 'mirror', zoom: v } : { cmd: 'mirror', shift: v })),
    'one command a press, none for a step the render does not take');
    /* the phone's map: not offered; a test: offered */
    c.setMirror('off');
    await until('the phone\'s map: not offered', () => c.mirrorTuneOffered() === false && !can().some((v) => v));
    c.testMirror();
    await until('a test: offered', () => c.mirrorTesting() && c.mirrorTuneOffered() === true && c.canZoomMirror(1));
    c.testMirror();
    await until('the test stopped', () => !c.mirrorTesting() && c.mirrorTuneOffered() === false);
    try {
        i18n.setHmiLanguage('RUSSISCH');
        for (const [zoom, dx, dy, text] of [[0, 0, 0, 'Масштаб: 0, сдвиг: нет'], [2, -3, -1, 'Масштаб: +2, сдвиг: выше на 1, левее на 3'],
            [-1, 4, 2, 'Масштаб: -1, сдвиг: ниже на 2, правее на 4']]) {
            Object.assign(render.mirror, { zoom, dx, dy });
            render.announce(render.state, render.reason);
            await until(text, () => c.mirrorTuneText() === text);
        }
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    assert.deepStrictEqual(mirrorCmds(patch), [], 'never to patchd');
    c.close();
    assert.deepStrictEqual([c.mirrorTuneSupported(), c.mirrorTuneOffered(), c.mirrorTuneText()].concat(can()),
        [null, null, 'Scale: —, shift: —', false, false, false, false, false], 'closed: not known, greyed');
});

test('a render with the copy before its fine-tune: no fine-tune, the crops of before in turn, nothing of the fine-tune sent', async (render) => {
    render.mirror = { mode: 'carplay', crop: 'dock_left', fps: 10, state: 'waiting', why: 'other' };
    const c = control();
    c.open();
    await until('the copy', () => c.mirrorSupported() === true && c.mirrorCropText() === 'Crop: CarPlay, panel on the left');
    assert.deepStrictEqual([c.mirrorTuneSupported(), c.mirrorTuneOffered(), c.mirrorTuneText(), c.canZoomMirror(1), c.canShiftMirror('up'),
        c.canResetMirrorTune()], [false, false, 'Scale: —, shift: —', false, false, false]);
    c.zoomMirror(1);
    c.shiftMirror('down');
    c.resetMirrorTune();
    c.nextMirrorCrop();
    await until('the next crop of before', () => render.mirror.crop === 'dock_right' && c.mirrorCropText() === 'Crop: CarPlay, panel on the right');
    render.mirror.crop = 'map';
    render.announce(render.state, render.reason);
    await until('a crop it does not have: a dash', () => c.mirrorCropText() === 'Crop: —');
    c.nextMirrorCrop();
    await until('the first of before', () => render.mirror.crop === 'dock_left');
    assert.deepStrictEqual(mirrorCmds(render), [{ cmd: 'mirror', crop: 'dock_right' }, { cmd: 'mirror', crop: 'dock_left' }],
        'crops only, those it takes');
    c.close();
});

test('the HUD\'s turn arrow: a checkbox through the render alone, which saves it; its line for each state the render says; none ' +
    'from a render without it; Russian', async (render, patch) => {
    const c = control();
    assert.deepStrictEqual([c.hudTurnCardSupported(), c.hudTurnCard(), c.canSetHudTurnCard(), c.hudTurnCardText()],
        [null, null, false, 'HUD arrow: —'], 'closed: not known');
    c.open();
    await until('a render without it', () => c.hudTurnCardSupported() === false);
    assert.deepStrictEqual([c.hudTurnCard(), c.canSetHudTurnCard(), c.hudTurnCardText()], [null, false, 'HUD arrow: —']);
    c.toggleHudTurnCard();
    await sleep(50);
    assert.strictEqual(render.count('turn_card'), 0, 'nothing to a render without it');
    render.hudTurn = 1;
    render.announce(render.state, render.reason);
    await until('on, no live map on the HUD', () => c.hudTurnCard() === true && c.canSetHudTurnCard() &&
        c.hudTurnCardText() === 'HUD arrow: No map on the HUD');
    assert.deepStrictEqual(['turn', 'turn_exit_deg', 'turn_dist', 'turn_src', 'turn_age_ms'].map((k) => c.renderStatus[k]), ['none', 0, '', '', -1],
        'the status\'s turn fields, as the render says them without a manoeuvre');
    render.hud = 1;
    render.stream(true);
    await until('the HUD map live, no manoeuvre', () => c.hudTurnCardText() === 'HUD arrow: No route');
    render._onCommand({ cmd: 'maneuver', kind: 'left', distance: '200 m' });
    await until('a manoeuvre: shown', () => c.hudTurnCardText() === 'HUD arrow: Shown');
    c.toggleHudTurnCard();
    await until('off', () => render.hudTurn === 0 && c.hudTurnCard() === false && c.hudTurnCardText() === 'HUD arrow: Turned off');
    c.toggleHudTurnCard();
    await until('on again', () => render.hudTurn === 1 && c.hudTurnCard() === true && c.hudTurnCardText() === 'HUD arrow: Shown');
    assert.deepStrictEqual(render.received.filter((m) => m.cmd === 'turn_card'), [{ cmd: 'turn_card', hud: '0' }, { cmd: 'turn_card', hud: '1' }],
        'one command a press, to the render');
    assert.strictEqual(patch.count('turn_card'), 0, 'none to patchd');
    /* a state the app does not know: a dash; off without the state: turned off */
    render._broadcast(Object.assign(render._status(), { hud_card: 'later' }));
    await until('unknown', () => c.hudTurnCardText() === 'HUD arrow: —');
    render._broadcast(Object.assign(render._status(), { hud_turn_card: 0, hud_card: undefined }));
    await until('off, nothing said', () => c.hudTurnCardText() === 'HUD arrow: Turned off');
    try {
        i18n.setHmiLanguage('RUSSISCH');
        for (const [card, text] of [['on', 'показана'], ['off', 'выключена'], ['no_route', 'нет маршрута'], ['no_map', 'нет карты на HUD']]) {
            render._broadcast(Object.assign(render._status(), { hud_card: card }));
            await until(card, () => c.hudTurnCardText() === `Стрелка на HUD: ${text}`);
        }
    } finally {
        i18n.setHmiLanguage('ENGLISCH__UK');
    }
    render.hudTurn = null;
    render.announce(render.state, render.reason);
    await until('a render without it again', () => c.hudTurnCardSupported() === false && c.hudTurnCard() === null && !c.canSetHudTurnCard());
    c.close();
    assert.deepStrictEqual([c.hudTurnCardSupported(), c.hudTurnCard(), c.canSetHudTurnCard()], [null, null, false], 'closed');
});

test('logs: before the logs service runs, unavailable and nothing to save', async () => {
    const l = new LogsControl({ path: LSOCK, retryMs: 50 });
    l.open();
    assert.strictEqual(l.statusText(), 'Saved logs: Connecting…');
    await until('absent', () => l.socket.link === 'absent');
    assert.strictEqual(l.statusText(), 'Saved logs: Unavailable');
    assert.strictEqual(l.canSave(), false);
    assert.strictEqual(l.url(), null);
    assert.strictEqual(l.urlText(), 'Address: —');
    assert.deepStrictEqual(l.rows(), ['', '', '', '', '']);
    l.close();
});

test('logs: Save logs saves once, then lists the archive; the address and QR text follow the service', async () => {
    const logs = new FakeLogs(LSOCK);
    await logs.listen();
    try {
        const l = new LogsControl({ path: LSOCK, retryMs: 50 });
        l.open();
        await until('state', () => l.state);
        assert.strictEqual(l.statusText(), 'Saved logs: None');
        assert.strictEqual(l.urlText(), `Address: ${logs.url}`);
        assert.strictEqual(l.canSave(), true);
        l.save();
        await until('saving', () => l.statusText() === 'Saved logs: Saving…');
        assert.strictEqual(l.canSave(), false, 'no second save while one runs');
        await until('saved', () => l.statusText() === 'Saved logs: 1');
        assert.strictEqual(logs.count('save'), 1);
        assert(/^woc-logs-\d{8}T\d{6}Z\.tar\.gz · 412 KB$/.test(l.rows()[0]), l.rows()[0]);
        assert.deepStrictEqual(l.rows().slice(1), ['', '', '', '']);
        logs.url = null;
        logs.announce();
        await until('hotspot off', () => l.urlText() === 'Address: Wi-Fi hotspot off');
        assert.strictEqual(l.url(), null);
        logs.failWith = 'no-space';
        l.save();
        await until('no space', () => l.statusText() === 'Saved logs: Not enough space');
        logs.failWith = 'too-large';
        l.save();
        await until('too large', () => l.statusText() === 'Saved logs: Too large to save');
        l.close();
        await until('closed', () => logs._clients.size === 0);
        assert.strictEqual(l.state, null);
        l.save();
        await sleep(50);
        assert.strictEqual(logs.count('save'), 3, 'nothing sent once closed');
    } finally {
        await logs.close();
        try { fs.unlinkSync(LSOCK); } catch (e) { /* gone */ }
    }
});

async function main() {
    let failed = 0;
    for (const t of tests) {
        const needsServers = t.fn.length > 0;
        const render = new FakeRender(RSOCK);
        const patch = new FakePatch(PSOCK);
        if (needsServers) {
            await render.listen();
            await patch.listen();
        }
        try {
            await t.fn(render, patch);
            console.log(`ok   ${t.name}`);
        } catch (err) {
            failed++;
            console.log(`FAIL ${t.name}\n     ${err && err.stack}`);
        } finally {
            if (needsServers) {
                await render.close();
                await patch.close();
            }
            [RSOCK, PSOCK, PENDING, SFILE, `${SFILE}.tmp`].forEach((p) => {
                try {
                    fs.unlinkSync(p);
                } catch (e) {
                    /* gone */
                }
            });
        }
    }
    console.log(`${tests.length - failed}/${tests.length} passed`);
    process.exit(failed ? 1 : 0);
}

main();
