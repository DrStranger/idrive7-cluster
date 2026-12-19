// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the copy of the centre screen's
// lines no wider than a row (71 characters, or the main page's widest line before the copy).
// 2026-12-15, DrStranger: the rows of CarPlay's Test variant hint and of the snapshot of the centre
// screen no wider than a row either.
// 2026-12-15, DrStranger: Test variant's hint gone; the copy's crops and fine-tune of a render that has
// it, and the HUD's turn arrow's rows, no wider than a row.
// 2026-12-16, DrStranger: the HUD map line for each reason the render gives for it, and the main page's line with that
// reason at its end, no wider than a row either; so are the main page's line with the phone's map lost and with the HUD
// alone, and HUD map while the HUD's feed starts.
// 2026-12-19, DrStranger: the main page's Map settings line and its More row no wider than a row either, Cat Clusters' name
// and its Map kept as Cat Clusters shows them (Карта in Russian, Map in every other language).
'use strict';
/**
 * Offline check of the app's languages (src/i18n.js, locales/*.json and
 * what tools/gen_locales.js writes from them): every word the app shows
 * (the src/*.js t() literals, the words of the lists t() is given an
 * element of, the RHMI string ids' English) is a key, and every t() call
 * is one of those; every locale is one of the Store's languages with the
 * oap-sdk's text file names, and has a translation of every key with the
 * same {n} placeholders and no other; src/locales.js and the RHMI text
 * files are as the tool writes them, one for each HMI display language;
 * the HMI's display language picks the locale, English for any other; a
 * word a language lacks is its English; arguments are data; every line of
 * the copy of the centre screen (the main page's and the More page's, as
 * the app writes them, the crops of a render with the fine-tune too) fits
 * one row in every language: at most 71 characters (CJK twice as wide), or
 * the main page's widest line before the copy in that language; so does
 * every row of the copy's fine-tune (its line at the render's ends, its
 * buttons), of the HUD's turn arrow (its checkbox and its line for each
 * state) and of the snapshot of the centre screen (its button, note and
 * line, with the render's short words), as the app writes them; so do
 * the HUD map line for each reason the render gives why the HUD map is not
 * shown (hud_why), and the main page's line with Show on both and that
 * reason at its end, for each way the cluster's part works, which says the
 * reason in every language.
 *
 *   node tools/test_i18n.js
 */
const assert = require('assert');
const fs = require('fs');
const path = require('path');

const HERE = path.join(__dirname, '..');
const SRC = path.join(HERE, 'src');
const TREE = path.join(HERE, JSON.parse(fs.readFileSync(path.join(HERE, 'mgu-app.json'), 'utf8')).tree);
const locales = require('./gen_locales.js');
const i18n = require(path.join(SRC, 'i18n.js'));

let checks = 0;
const ok = (cond, msg) => { checks += 1; assert(cond, msg); };
const eq = (got, want, msg) => { checks += 1; assert.deepStrictEqual(got, want, msg); };

/* ---- the words the app shows ---- */
const used = new Set();
const literal = /\bt\(\s*(['"])((?:\\.|(?!\1)[^\\])*)\1\s*[,)]/g;
// t() given an element of a list: the list's words are keys
const DYNAMIC = {
    'waze_cluster_control.js': ['t(RESTART_FAILED[r.code] || RESTART_FAILED.error)'],
    'logs_control.js': ['t(ERRORS[s.error] || ERRORS.failed)']
};
const MODULES = JSON.parse(fs.readFileSync(path.join(HERE, 'mgu-app.json'), 'utf8')).modules
    .filter((m) => !/locales\.js$|i18n\.js$|qrcodegen\.js$/.test(m));
MODULES.forEach((m) => {
    const name = path.basename(m);
    const s = fs.readFileSync(path.join(HERE, m), 'utf8');
    let x;
    while ((x = literal.exec(s))) {
        used.add(x[2].replace(/\\'/g, '\''));
    }
    const other = (s.match(/\bt\((?!\s*['"])[^)]*\)/g) || []);
    eq(other, DYNAMIC[name] || [], `${name}: every t() of a word not written out is a known list's`);
});
Object.values(require(path.join(SRC, 'waze_cluster_control.js')).RESTART_FAILED).forEach((w) => used.add(w));
Object.values(require(path.join(SRC, 'logs_control.js')).ERRORS).forEach((w) => used.add(w));
Object.values(locales.RHMI_TEXTS).forEach((w) => used.add(w));
ok(used.size > 40, `the app's words (${used.size})`);
['Status: {0}', 'Patched', 'Restart: {0}', 'Save logs', 'Maps on cluster', 'the head unit stayed on', 'Not enough space', 'HUD map: {0}', 'Move left']
    .forEach((w) => ok(used.has(w), `"${w}" is a key`));

/* ---- each locale ---- */
// the oap-sdk's text file of each HMI display language (CommonTypesConverters LANGUAGE_SOMEIP_TO_TS_MAP)
const SDK_TEXTS = {
    ARABISCH: 'ar_AE', CHINESISCH_SIMPLE: 'zh_CN', CHINESISCH_TRADITIONELL: 'zh_TW', DAENISCH: 'da_DK', DEUTSCH: 'de_DE',
    ENGLISCH__UK: 'en_GB', ENGLISCH__US: 'en_US', FINNISCH: 'fi_FI', FLAEMISCH: 'nl_BE', FRANZOESISCH: 'fr_FR',
    FRANZOESISCH__CA: 'fr_CA', GRIECHISCH: 'el_GR', HEBRAEISCH_IVRIT: 'he_IL', INDONESISCH: 'id_ID', ITALIENISCH: 'it_IT',
    JAPANISCH: 'ja_JP', KANTONESISCH_SIMPLE: 'zh_yue_Hans_CN', KANTONESISCH_TRADITIONELL: 'zh_yue_Hant_CN', KOREANISCH: 'ko_KR',
    NIEDERLAENDISCH: 'nl_NL', NORWEGISCH: 'no_NO', POLNISCH: 'pl_PL', PORTUGIESISCH: 'pt_PT', PORTUGIESISCH__BR: 'pt_BR',
    RUMAENISCH: 'ro_RO', RUSSISCH: 'ru_RU', SCHWEDISCH: 'sv_SE', SLOWAKISCH: 'sk_SK', SLOWENISCH: 'sl_SI', SPANISCH: 'es_ES',
    SPANISCH__US: 'es_MX', THAI: 'th_TH', TSCHECHISCH: 'cs_CZ', TUERKISCH: 'tr_TR', UKRAINISCH: 'uk_UA', UNGARISCH: 'hu_HU',
    VIETNAMESISCH: 'vi_VN'
};
// the Store's languages (mgu-store apps/robertn_store/locales)
const CODES = ['ar', 'cs', 'da', 'de', 'el', 'es', 'es-US', 'fi', 'fr', 'fr-CA', 'he', 'hu', 'id', 'it', 'ja', 'ko', 'nb', 'nl',
    'pl', 'pt', 'pt-BR', 'ro', 'ru', 'sk', 'sl', 'sv', 'th', 'tr', 'uk', 'vi', 'zh-CN', 'zh-TW'];
const placeholders = (s) => (s.match(/\{\d+\}/g) || []).sort();
const all = locales.read();
eq(all.map((l) => l.code).sort(), CODES.slice().sort(), 'the Store\'s languages');
eq(fs.readFileSync(locales.OUT, 'utf8'), locales.source(), 'src/locales.js as tools/gen_locales.js writes it');
eq(i18n.codes(), all.map((l) => l.code), 'every locale in the app');
const pkgFiles = JSON.parse(fs.readFileSync(path.join(TREE, 'package.json'), 'utf8')).files || [];
ok(pkgFiles.indexOf('locales') >= 0, 'package.json ships locales/');
const runtime = locales.runtimeFiles();
eq(fs.readdirSync(locales.LOCALES_DIR).sort(), Object.keys(runtime).sort(), 'one runtime locale file per language, no other');
Object.keys(runtime).forEach((n) => eq(fs.readFileSync(path.join(locales.LOCALES_DIR, n), 'utf8'), runtime[n],
    `package/locales/${n}: as tools/gen_locales.js writes it`));
const TEXTS = path.join(TREE, 'rhmiData', 'variantGroups', 'Common', 'texts');
const readText = (name) => JSON.parse(fs.readFileSync(path.join(TEXTS, `${name}.json`), 'utf8'));
const generated = locales.texts();
const untranslated = [];
all.forEach((l) => {
    const n = `${l.code}.json`;
    ok(Array.isArray(l.hmiLanguages) && l.hmiLanguages.length && l.hmiLanguages.every((h) => SDK_TEXTS[h]), `${n}: hmiLanguages`);
    eq(l.rhmiTexts, l.hmiLanguages.map((h) => SDK_TEXTS[h]), `${n}: rhmiTexts, the oap-sdk's file of each of its HMI languages`);
    eq(Object.keys(l).sort(), ['code', 'hmiLanguages', 'rhmiTexts', 'words'], `${n}: hmiLanguages, rhmiTexts, words`);
    Object.keys(l.words).forEach((k) => {
        ok(typeof l.words[k] === 'string' && l.words[k].trim() !== '', `${n}: "${k}" is translated`);
        eq(placeholders(l.words[k]), placeholders(k), `${n}: "${k}" has the placeholders of its English`);
        ok(!/[​-‏‪-‮⁠-⁤⁦-⁩﻿]/.test(l.words[k]), `${n}: "${k}" has no hidden characters`);
        eq(l.words[k], l.words[k].normalize('NFC'), `${n}: "${k}" is NFC`);
    });
    eq(Object.keys(l.words).filter((k) => !used.has(k)), [], `${n}: translations of words the app does not show`);
    const missing = Array.from(used).filter((k) => !Object.prototype.hasOwnProperty.call(l.words, k));
    if (missing.length) {
        untranslated.push(`${n}: ${missing.length} of ${used.size} words without a translation`);
    }
    l.rhmiTexts.forEach((name) => eq(readText(name), generated[`${name}.json`], `${name}.json: as tools/gen_locales.js writes it`));
});
['en_GB', 'en_US'].forEach((name) => eq(readText(name), locales.RHMI_TEXTS, `${name}.json: English`));
eq(JSON.parse(fs.readFileSync(path.join(TREE, 'rhmiData', 'application.json'), 'utf8')).application.defaultLanguage, 'en_GB',
    'application.json: English by default');
// every HMI display language: English or one locale's, with its text file
const covered = ['ENGLISCH__UK', 'ENGLISCH__US'].concat(...all.map((l) => l.hmiLanguages));
eq(covered.slice().sort(), Object.keys(SDK_TEXTS).sort(), 'every HMI display language, once');
eq(fs.readdirSync(TEXTS).sort(), Object.keys(SDK_TEXTS).map((h) => `${SDK_TEXTS[h]}.json`).sort(),
    'a text file for each HMI display language, no other');

/* ---- the display language ---- */
const LIVE = require(path.join(SRC, 'locales.js'));
ok(LIVE.every((l) => Object.keys(l).sort().join(',') === 'code,hmiLanguages'), 'src/locales.js keeps only the mapping table');
const deDisk = all.find((l) => l.code === 'de').words;
ok(i18n.setHmiLanguage('DEUTSCH'), 'German loaded from package/locales/de.json');
eq(i18n.t('Patched'), deDisk.Patched, 'runtime translation read from disk');
ok(i18n.setHmiLanguage('ENGLISCH__UK'), 'back to English');
const de = LIVE.find((l) => l.code === 'de');
const deWords = de.words;
de.words = { 'Status: {0}': 'Zustand: {0}', Patched: 'Gepatcht', 'Possible in {0} min': 'Möglich in {0} Min.' };
eq(i18n.language(), 'en', 'English at first');
eq(i18n.t('Status: {0}', i18n.t('Patched')), 'Status: Patched', 'English with its arguments');
ok(i18n.setHmiLanguage('DEUTSCH'), 'German: a change');
eq(i18n.language(), 'de', 'DEUTSCH: de');
ok(!i18n.setHmiLanguage('DEUTSCH'), 'the same language: no change');
eq(i18n.t('Status: {0}', i18n.t('Patched')), 'Zustand: Gepatcht', 'the name and the value each translated');
eq(i18n.t('Status: {0}', '{1} Failed'), 'Zustand: {1} Failed', 'arguments are data');
eq(i18n.t('Possible in {0} min', 8), 'Möglich in 8 Min.', 'a number in its place');
eq(i18n.t('Zoom out'), 'Zoom out', 'a word the language lacks: its English');
eq(i18n.t('Not a word the app has'), 'Not a word the app has', 'an unknown word: itself');
[['FLAEMISCH', 'nl'], ['KANTONESISCH_SIMPLE', 'zh-CN'], ['KANTONESISCH_TRADITIONELL', 'zh-TW'], ['PORTUGIESISCH__BR', 'pt-BR'],
    ['SPANISCH__US', 'es-US'], ['FRANZOESISCH__CA', 'fr-CA'], ['NORWEGISCH', 'nb'], ['ARABISCH', 'ar']].forEach(([h, code]) => {
    i18n.setHmiLanguage(h);
    eq(i18n.language(), code, `${h}: ${code}`);
});
['ENGLISCH__UK', 'ENGLISCH__US', 'SIGNAL_UNGUELTIG', 'KEINE_SPRACHE', 'KLINGONISCH', 11, null, undefined, {}].forEach((v) => {
    i18n.setHmiLanguage('DEUTSCH');
    ok(i18n.setHmiLanguage(v), `${JSON.stringify(v)}: a change`);
    eq([i18n.language(), i18n.t('Status: {0}', i18n.t('Patched'))], ['en', 'Status: Patched'], `${JSON.stringify(v)}: English`);
});
de.words = deWords;

/* ---- the copy of the centre screen's lines fit a row ---- */
// The main page's line and the More page's rows are single rows that do not scroll: one shows about 71
// characters (a CJK one is twice as wide, a combining mark takes none). No line of the copy is wider than 71,
// or than the widest main-page line the app had before the copy in that language. Its lines as the app writes
// them, for every state and reason the render says (mirror_gate.h), with two-digit numbers.
const ROW_WIDTH = 71;
const wide = (c) => (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0x303E) || (c >= 0x3041 && c <= 0x33FF) ||
    (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xA000 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) ||
    (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE6);
const mark = (c) => (c >= 0x0300 && c <= 0x036F) || (c >= 0x0591 && c <= 0x05C7) || (c >= 0x0610 && c <= 0x061A) ||
    (c >= 0x064B && c <= 0x065F) || c === 0x0670 || c === 0x0E31 || (c >= 0x0E34 && c <= 0x0E3A) || (c >= 0x0E47 && c <= 0x0E4E);
const width = (s) => Array.from(s).reduce((n, ch) => n + (mark(ch.codePointAt(0)) ? 0 : wide(ch.codePointAt(0)) ? 2 : 1), 0);
eq([width('Cluster map: Working'), width('屏幕副本'), width('แผนที่'), width('Ελλάδα'), width('שָׁלוֹם')], [20, 8, 4, 6, 4], 'widths');
// the main page's lines before the copy (summary())
const BEFORE = ['Restart iDrive to finish', 'Not supported in this car', 'Built into this car', ['Not connected to CarPlay — press {0}', 'Patch'],
    'Connects after a restart', 'Connecting to CarPlay…', 'Disconnecting from CarPlay…', ['Turned off in {0}', 'Show on'], 'Connecting…',
    'Waiting for iDrive to start', 'No link to Cluster renderer — update it in the Store', 'Working inside the Cat Clusters theme',
    'Working on the HUD', 'Working on the cluster and the HUD', 'Working', 'Starting…', 'Picture frozen — reconnect the phone',
    'Something is wrong — see More › Logs', 'Waiting for the map — open it in CarPlay'];
BEFORE.forEach((w) => ok(used.has(Array.isArray(w) ? w[0] : w), `"${w}" is still a word of the main page's line`));
const { WazeClusterControl } = require(path.join(SRC, 'waze_cluster_control.js'));
const copy = new WazeClusterControl({ renderPath: '/nonexistent/r', patchPath: '/nonexistent/p', pendingPath: '/nonexistent/x',
    uptime: () => 600 });
copy.render.link = 'up';
copy.patch.link = 'up';
copy._onPatch({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb' });
const WHY = {
    waiting: ['other', 'unknown', 'not_hosted', 'cluster_off', 'blank', ''], starting: [''], showing: [''],
    retrying: ['no_wayland', 'exited', 'no_frames', 'decoder', 'resources'], failed: ['crash', 'resources', 'no_grabber', 'no_access', 'too_many']
};
// a render before the fine-tune (no mirror_zoom) with its crops, and one with it with its own
const TUNE = [{ crops: ['dock_left', 'dock_right', 'full', '128,0,1632,720'] }].concat(['map', 'map_cards', 'full', 'map_route'].map((crop) => ({
    crops: [crop], mirror_zoom: 0, mirror_dx: 0, mirror_dy: 0, mirror_rect: '822,284,968,412', mirror_crop_now: crop === 'map' ? 'route' : '' })),
[{ crops: ['map'], mirror_zoom: 0, mirror_dx: 0, mirror_dy: 0, mirror_rect: '396,176,1280,544', mirror_crop_now: 'free' }]);
const copyLines = () => {
    const lines = new Set();
    ['carplay', 'test'].forEach((mode) => Object.keys(WHY).forEach((state) => WHY[state].forEach((why) => ['phone', 'mirror'].forEach((source) =>
        TUNE.forEach((tune) => tune.crops.forEach((crop) => {
            const fields = Object.assign({}, tune, { mirror_crop: crop });
            delete fields.crops;
            copy._onRender(Object.assign({ ev: 'status', state: 'showing', target: 'sail', page: 'map', reason: '', cluster: 1, hud: 0, hud_state: 'off',
                hosted: 1, source, mirror: mode, mirror_state: state, mirror_why: why, mirror_screen: 'other', mirror_fps: 15,
                mirror_rate: 15, mirror_test_min: 15, mirror_retry_s: 60, mirror_detail: '' }, fields));
            [copy.summary(), copy.mirrorText(), copy.mirrorCropText(), copy.mirrorFpsText(), copy.mirrorTestText()].forEach((l) => lines.add(l));
        }))))));
    return Array.from(lines);
};
const tooWide = [];
[{ code: 'en', hmiLanguages: ['ENGLISCH__UK'] }].concat(all).forEach((l) => {
    i18n.setHmiLanguage(l.hmiLanguages[0]);
    const before = Math.max(...BEFORE.map((w) => width(i18n.t('Cluster map: {0}', Array.isArray(w) ? i18n.t(w[0], i18n.t(w[1])) : i18n.t(w)))));
    const most = Math.max(ROW_WIDTH, before);
    const lines = copyLines();
    ok(lines.length > 30, `${l.code}: the copy's lines (${lines.length})`);
    lines.filter((line) => width(line) > most).forEach((line) => tooWide.push(`${l.code} (at most ${most}): ${width(line)} "${line}"`));
});
i18n.setHmiLanguage('ENGLISCH__UK');
copy.close();
eq(tooWide, [], 'every line of the copy fits a row');

/* ---- the fine-tune's, the HUD arrow's and the snapshot's rows fit a row ---- */
// as the app writes them: the fine-tune's line at the render's ends and its buttons; the HUD arrow's checkbox and its line
// for each state; the snapshot's for every state the render says (src/snapshot.h) with its short words (the crop at the
// end of them during the copy)
const SNAPSHOT_SAYS = { none: [''], waiting: ['waiting for CarPlay on the centre screen (37 s left)'], taking: ['', 'the copy paused; winston-grabber running'],
    busy: ['', 'an earlier snapshot\'s grabber (pid 12345) has not gone'],
    ok: ['', '1920x720 JPEG, 183 KB, 0.6 s, 18:42:05', '1920x720 JPEG, 183 KB, 0.6 s, 18:42:05, route', '1920x720 JPEG, 183 KB, 0.6 s, 18:42:05, map_cards'],
    failed: ['', 'timeout', 'no grabber', 'no access to wayland-0', 'not a JPEG', 'no CarPlay on the centre screen in 120 s'] };
const HUD_CARDS = ['on', 'off', 'no_route', 'no_map', 'later'];
const SHIFTS = [[0, 0], [-10, -10], [10, 10], [0, -10], [10, 0]];
const tests = new WazeClusterControl({ renderPath: '/nonexistent/r', patchPath: '/nonexistent/p', pendingPath: '/nonexistent/x', uptime: () => 600 });
tests.render.link = 'up';
tests.patch.link = 'up';
tests._onPatch({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', view: 'map', view_applied: 'map' });
const testRows = () => {
    const rows = new Set(['Snapshot of the centre screen', 'Everything on the screen goes into the snapshot', 'Larger', 'Smaller', 'Higher', 'Lower',
        'Reset', 'Turn arrow on the HUD'].map((w) => i18n.t(w)));
    const status = { ev: 'status', state: 'showing', target: 'sail', page: 'map', reason: '', cluster: 1, hud: 1, hud_state: 'showing',
        mirror: 'carplay', mirror_state: 'showing', source: 'mirror', mirror_crop: 'map', mirror_crop_now: 'free', mirror_rect: '396,176,1280,544' };
    tests._onRender(Object.assign({}, status));
    rows.add(tests.mirrorTuneText());
    [-5, 0, 5].forEach((zoom) => SHIFTS.forEach(([dx, dy]) => {
        tests._onRender(Object.assign({}, status, { mirror_zoom: zoom, mirror_dx: dx, mirror_dy: dy }));
        rows.add(tests.mirrorTuneText());
    }));
    [0, 1].forEach((on) => HUD_CARDS.forEach((card) => {
        tests._onRender(Object.assign({}, status, { hud_turn_card: on, hud_card: card }));
        rows.add(tests.hudTurnCardText());
    }));
    Object.keys(SNAPSHOT_SAYS).forEach((state) => SNAPSHOT_SAYS[state].forEach((detail) => {
        tests._onRender(Object.assign({}, status, { snapshot: state, snapshot_detail: detail }));
        tests.snapshotRows().forEach((r) => rows.add(r));
    }));
    return Array.from(rows).filter((r) => r !== '');
};
const tooWideRows = [];
[{ code: 'en', hmiLanguages: ['ENGLISCH__UK'] }].concat(all).forEach((l) => {
    i18n.setHmiLanguage(l.hmiLanguages[0]);
    const rows = testRows();
    ok(rows.length >= 30, `${l.code}: the fine-tune's, the HUD arrow's and the snapshot's rows (${rows.length})`);
    rows.filter((r) => width(r) > ROW_WIDTH).forEach((r) => tooWideRows.push(`${l.code}: ${width(r)} "${r}"`));
});
i18n.setHmiLanguage('ENGLISCH__UK');
tests.close();
eq(tooWideRows, [], 'every row of the fine-tune, the HUD arrow and the snapshot fits a row');

/* ---- why the HUD map is not shown: the HUD map line and the main page's line fit a row ---- */
// the HUD map line for each hud_why the render says (src/map_feed.cpp), at most 71; the main page's line with Show on both
// for each of them while the cluster's part works (the phone's map shown, alone or with the HUD's, the copy chosen and the
// phone's map shown with why, the copy and its test, a Cat Clusters theme's window shown or hidden), with the HUD's reason
// at its end for every code but '' and off (not the line of a render before hud_why with the same hud_state) and then at
// most 71, the row the app fits it to (SUMMARY_CHARS); for '' and off the line of before, at most 71 or the main page's
// widest line before the copy in that language
const HUD_WHYS = ['', 'off', 'disabled', 'no_renderer', 'refused', 'no_phone_stream', 'stream_lost', 'no_picture', 'blank', 'frozen',
    'slot_stock', 'slot_foreign', 'under_alert', 'waiting', 'stalled', 'shared'];
const COPY = { mirror_screen: 'carplay', mirror_fps: 15, mirror_rate: 15, mirror_test_min: 15, mirror_retry_s: 60, mirror_detail: '' };
const CLUSTER_WORKS = [{}, { hud_state: 'showing' }, { hosted: 1 }, { state: 'idle', reason: 'hidden by the app it is shown in', hosted: 1 }]
    .concat([['showing', ''], ['starting', ''], ['retrying', 'exited'], ['failed', 'too_many']].concat(WHY.waiting.map((why) => ['waiting', why]))
        .map(([state, why]) => Object.assign({ source: 'phone', mirror: 'carplay', mirror_state: state, mirror_why: why }, COPY)))
    .concat(['carplay', 'test'].map((mode) => Object.assign({ source: 'mirror', mirror: mode, mirror_state: 'showing', mirror_why: '' }, COPY)));
const hudCtl = new WazeClusterControl({ renderPath: '/nonexistent/r', patchPath: '/nonexistent/p', pendingPath: '/nonexistent/x', uptime: () => 600 });
hudCtl.render.link = 'up';
hudCtl.patch.link = 'up';
hudCtl._onPatch({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', view: 'map', view_applied: 'map' });
/* the render's status with Show on both: why the HUD map is not shown (none: a render before hud_why) and how the cluster's part works */
const hudState = (why) => (why === '' || why === 'shared' ? 'showing' : 'idle');
const hudSays = (why, works, state) => {
    const said = why === null ? {} : { hud_why: why, hud_reason: '' };
    hudCtl._onRender(Object.assign({ ev: 'status', state: 'showing', target: 'sail', page: 'map', reason: '', cluster: 1, hud: 1,
        hud_state: state || hudState(why) }, said, works));
};
const tooWideHud = [], noHud = [];
let hudLines = 0;
[{ code: 'en', hmiLanguages: ['ENGLISCH__UK'] }].concat(all).forEach((l) => {
    i18n.setHmiLanguage(l.hmiLanguages[0]);
    const before = Math.max(...BEFORE.map((w) => width(i18n.t('Cluster map: {0}', Array.isArray(w) ? i18n.t(w[0], i18n.t(w[1])) : i18n.t(w)))));
    const most = Math.max(ROW_WIDTH, before);
    const rows = new Set();
    HUD_WHYS.forEach((why) => {
        hudSays(why, {});
        rows.add(hudCtl.hudText());
    });
    eq(rows.size, HUD_WHYS.length, `${l.code}: a HUD map line of its own for each hud_why`);
    rows.forEach((r) => {
        hudLines += 1;
        if (width(r) > ROW_WIDTH) tooWideHud.push(`${l.code}: ${width(r)} "${r}"`);
    });
    CLUSTER_WORKS.forEach((works) => {
        HUD_WHYS.forEach((why) => {
            hudSays(null, works, hudState(why));
            const asBefore = hudCtl.summary();
            hudSays(why, works);
            const line = hudCtl.summary();
            hudLines += 1;
            /* the copy's test keeps its own line */
            const named = why !== '' && why !== 'off' && works.mirror !== 'test';
            const at = named ? ROW_WIDTH : most;
            if (width(line) > at) tooWideHud.push(`${l.code} (at most ${at}): ${width(line)} "${line}"`);
            if (named === (line === asBefore)) noHud.push(`${l.code} ${why} ${JSON.stringify(works)}: "${line}"`);
        });
    });
});
i18n.setHmiLanguage('ENGLISCH__UK');
hudCtl.close();
eq(hudLines, (all.length + 1) * HUD_WHYS.length * (1 + CLUSTER_WORKS.length), `the HUD's lines (${hudLines})`);
eq(tooWideHud, [], 'every HUD map line and every main page\'s line with the HUD\'s reason fits a row');
eq(noHud, [], 'the main page\'s line names the HUD\'s reason for every code but \'\' and off, in every language');

/* ---- the phone's map lost, the HUD alone, the HUD's feed starting: the main page's line and HUD map fit a row ---- */
// the main page's line with the phone's map lost (the cluster idle, its reason the stream's), with Show on both and the
// cluster alone: at most 71, in short where the whole would not fit; with Show on the HUD alone, for each hud_why: at most 71,
// or the main page's widest line before the copy where it is one of those; HUD map while the HUD's feed starts: at most 71
const lostCtl = new WazeClusterControl({ renderPath: '/nonexistent/r', patchPath: '/nonexistent/p', pendingPath: '/nonexistent/x',
    uptime: () => 600 });
lostCtl.render.link = 'up';
lostCtl.patch.link = 'up';
lostCtl._onPatch({ ev: 'status', state: 'patched', panel: 'high', mode: 'avb', view: 'map', view_applied: 'map' });
const tooWideLost = [], notLost = [];
[{ code: 'en', hmiLanguages: ['ENGLISCH__UK'] }].concat(all).forEach((l) => {
    i18n.setHmiLanguage(l.hmiLanguages[0]);
    const before = BEFORE.map((w) => i18n.t('Cluster map: {0}', Array.isArray(w) ? i18n.t(w[0], i18n.t(w[1])) : i18n.t(w)));
    const lost = [i18n.t('Cluster map: {0}', i18n.t("Phone's map lost — reconnect the phone")),
        i18n.t('Cluster map: {0}', i18n.t('Reconnect the phone'))];
    [[1, 1], [1, 0]].forEach(([cluster, hudOn]) => [{}, { hosted: 1 }, { source: 'phone', mirror: 'carplay', mirror_state: 'waiting',
        mirror_why: 'other', mirror_screen: 'other' }].forEach((more) => {
        lostCtl._onRender(Object.assign({ ev: 'status', state: 'idle', target: 'sail', page: '', cluster, hud: hudOn,
            reason: 'Stream lost: the stream arrives with nothing decoded since 00:19:58', hud_state: hudOn ? 'idle' : 'off',
            hud_why: hudOn ? 'stream_lost' : 'off', hud_reason: '' }, more));
        const line = lostCtl.summary();
        if (lost.indexOf(line) < 0) notLost.push(`${l.code} ${cluster}${hudOn} ${JSON.stringify(more)}: "${line}"`);
        if (width(line) > ROW_WIDTH) tooWideLost.push(`${l.code}: ${width(line)} "${line}"`);
        if (line === lost[1] && width(lost[0]) <= ROW_WIDTH) notLost.push(`${l.code}: in short though the whole fits: "${line}"`);
    }));
    HUD_WHYS.concat(['something_new']).forEach((why) => ['idle', 'starting', 'showing', 'frozen', 'error'].forEach((hudState) => {
        lostCtl._onRender({ ev: 'status', state: 'off', target: 'sail', page: '', reason: '', cluster: 0, hud: 1, hud_state: hudState,
            hud_why: why, hud_reason: '' });
        const line = lostCtl.summary();
        if (width(line) > ROW_WIDTH && before.indexOf(line) < 0) tooWideLost.push(`${l.code} HUD alone ${why} ${hudState}: ${width(line)} "${line}"`);
    }));
    ['starting', 'error'].forEach((hudState) => {
        const early = new WazeClusterControl({ renderPath: '/nonexistent/r', patchPath: '/nonexistent/p', pendingPath: '/nonexistent/x',
            uptime: () => 30 });
        early.render.link = 'up';
        early._onRender({ ev: 'status', state: 'starting', target: 'sail', page: '', reason: 'waiting for the cluster renderer', cluster: 1,
            hud: 1, hud_state: hudState, hud_why: 'no_renderer', hud_reason: '' });
        const row = early.hudText();
        if (width(row) > ROW_WIDTH) tooWideLost.push(`${l.code} HUD map, starting: ${width(row)} "${row}"`);
        early.close();
    });
});
i18n.setHmiLanguage('ENGLISCH__UK');
lostCtl.close();
eq(notLost, [], 'the main page\'s line says the phone\'s map is lost, whole where it fits, in every language');
eq(tooWideLost, [], 'the lost map\'s line, the HUD alone\'s lines and HUD map while its feed starts fit a row');

/* the main page's Map settings line and More row fit a row; the line names Cat Clusters and its section as Cat Clusters
 * shows them: Карта in Russian, Map otherwise (Cat Clusters' page is English or Russian) */
const POINTER = 'Map settings: Cat Clusters \u203a Map', MORE_ROW = 'More: Android Auto, drivers, logs';
all.forEach((l) => {
    [POINTER, MORE_ROW].forEach((k) => ok(width(l.words[k]) <= ROW_WIDTH, `${l.code}: "${l.words[k]}" fits a row`));
    ok(l.words[POINTER].indexOf(l.code === 'ru' ? 'Cat Clusters \u203a Карта' : 'Cat Clusters \u203a Map') >= 0,
        `${l.code}: "${l.words[POINTER]}" names Cat Clusters' Map as it shows it`);
});

console.log(`i18n: ${all.length} locales, ${used.size} words, ${checks} checks pass`);
assert(!untranslated.length, `every locale needs a translation of every word:\n  ${untranslated.join('\n  ')}`);
console.log('i18n: every locale has every word');
