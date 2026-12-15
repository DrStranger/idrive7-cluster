// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: CarPlay's views (VIEWS, viewArgs, viewOf,
// withView, viewsOf), the variants of the patch to test in the car.
/* safe_area.js — the safe areas CarPlay's patch advertises by default
 * (PATCH.md "Safe area"): carplay_patch.js plans them, patchd reports a
 * patch holding its build's default as such. No dependencies, so patchd
 * reads it without loading the patcher.
 *
 * In the 1088x480 frame, y from below the native model badge. Where the
 * ShowUI URL edit asks the phone for the map alone, MAP_ALONE: 8 px wide,
 * centred on x 538, the middle of the map the cluster shows. Apple Maps,
 * Google Maps and Waze centre their car arrow in the safe area; Yandex Maps
 * puts it (width - 452) / 2 px right of the safe area's left edge, at the
 * edge in a narrower one, so a safe area this narrow puts every one's arrow
 * in the middle. On a build without that edit, or with it left stock
 * (--showui stock), the phone draws its full cluster page, with which
 * Apple Maps showed a black cluster map or its turn card alone in a safe
 * area smaller than FULL_PAGE, 504x368 at (286,72), the part of the map
 * the gauges and native readouts leave visible. Other advertised sizes
 * scale them, at least 2 px wide.
 *
 * CarPlay's views (PATCH.md "Views") are here too, for the same reason:
 * the variants of the patch the app offers for a test in the car, each
 * the URL edits (Edits 5 and 6) written or left stock and a safe area.
 *
 * Node 8.16.2 on the unit. */
'use strict';

var FRAME = { w: 1088, h: 480 };
var MAP_ALONE = { x: 534, y: 72, w: 8, h: 368 };
var FULL_PAGE = { x: 286, y: 72, w: 504, h: 368 };

/* The default safe area of a w x h advertised size: MAP_ALONE where the
 * phone is asked for the map alone (mapAlone), else FULL_PAGE, scaled from
 * the frame. { safew, safeh, safex, safey }. */
function defaultSafe(w, h, mapAlone) {
    var d = mapAlone ? MAP_ALONE : FULL_PAGE;
    var x0 = Math.round(d.x * w / FRAME.w), x1 = Math.max(Math.round((d.x + d.w) * w / FRAME.w), x0 + 2);
    var y0 = Math.round(d.y * h / FRAME.h), y1 = Math.round((d.y + d.h) * h / FRAME.h);
    return { safew: x1 - x0, safeh: y1 - y0, safex: x0, safey: y0 };
}

/* The default safe area, as "WxH+X+Y", of the advertised size res ("WxH"),
 * or null for a res that is not one. */
function defaultSafeKey(res, mapAlone) {
    var m = /^([0-9]+)x([0-9]+)$/.exec(res || '');
    if (!m) return null;
    var g = defaultSafe(parseInt(m[1], 10), parseInt(m[2], 10), mapAlone);
    return g.safew + 'x' + g.safeh + '+' + g.safex + '+' + g.safey;
}

/* ---- CarPlay's views ----
 *
 *   map      the URL edits written (the phone asked for the map alone,
 *            from its connection) and the default safe area: the plan as
 *            it is, and the view of a car that never chose one
 *   wide     the URL edits written, FULL_PAGE
 *   classic  the URL edits left as the build ships them (ShowUI's
 *            maps:/car/instrumentcluster, the empty initial URL: the bytes
 *            cars ran before 0.9.11) and FULL_PAGE, the default where the
 *            phone draws its full cluster page
 *
 * The high panel's advertised size is the frame (patchd passes no --res).
 * The mid panel keeps the build's stock geometry, so there wide plans as
 * map. */
var VIEWS = ['map', 'wide', 'classic'];
var DEFAULT_VIEW = 'map';
/* The patcher's arguments a view sets, which withView replaces. */
var VIEW_FLAGS = ['--showui', '--mapurl', '--safe'];

/* The patcher's arguments (carplay_patch.js plan) for view on panel,
 * after the panel's and the sink's; null for a view that is none of
 * VIEWS. */
function viewArgs(panel, view) {
    if (VIEWS.indexOf(view) < 0) return null;
    if (view === 'classic') return ['--showui', 'stock', '--mapurl', 'stock'];
    if (view === 'wide' && panel === 'high') return ['--safe', defaultSafeKey(FRAME.w + 'x' + FRAME.h, false)];
    return [];
}

/* The view flags of a patcher's arguments, with what leaving one out
 * means: { panel, res, showui, mapurl, safe }. */
function flagsOf(args) {
    var o = { panel: null, res: null, showui: 'map', mapurl: 'map', safe: null };
    for (var i = 0; i < args.length; i++) {
        var k = /^--(panel|res|showui|mapurl|safe)$/.exec(args[i]);
        if (k) o[k[1]] = i + 1 < args.length ? args[++i] : undefined;
    }
    return o;
}

/* The view a plan's arguments (inmem.js's record: args) plan, or null
 * for arguments no view gives (--res, another safe area, one URL edit
 * stock). The mid panel's wide reads as map, the plan it is. */
function viewOf(args) {
    if (!Array.isArray(args)) return null;
    var o = flagsOf(args);
    if (o.res !== null) return null;
    for (var v = 0; v < VIEWS.length; v++) {
        var e = flagsOf(viewArgs(o.panel, VIEWS[v]));
        if (e.showui === o.showui && e.mapurl === o.mapurl && e.safe === o.safe) return VIEWS[v];
    }
    return null;
}

/* args with the view flags they hold replaced by view's (the other
 * arguments kept, in their order); null for a view that is none. */
function withView(args, view) {
    var out = [];
    for (var i = 0; i < args.length; i++) {
        if (VIEW_FLAGS.indexOf(args[i]) >= 0) { i++; continue; }
        out.push(args[i]);
    }
    var extra = viewArgs(flagsOf(args).panel, view);
    return extra ? out.concat(extra) : null;
}

/* The views whose plan a patch is, as its edits read: mapurl and showui,
 * the URL edits' states ('original', 'patched', 'eta', or null where the
 * build lacks the edit), res and safe, the advertised size ("WxH") and
 * safe area ("WxH+X+Y"), showuiFound, whether the build has the ShowUI
 * URL edit. [] for a patch no view plans. */
function viewsOf(mapurl, showui, res, safe, showuiFound) {
    return VIEWS.filter(function (v) {
        var want = v === 'classic' ? 'original' : 'patched', key = defaultSafeKey(res, v === 'map' && showuiFound);
        return key !== null && safe === key && (mapurl === null || mapurl === want) && (showui === null || showui === want);
    });
}

module.exports = { defaultSafe: defaultSafe, defaultSafeKey: defaultSafeKey, VIEWS: VIEWS, DEFAULT_VIEW: DEFAULT_VIEW, viewArgs: viewArgs,
    viewOf: viewOf, withView: withView, viewsOf: viewsOf };
