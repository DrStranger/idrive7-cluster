# waze-on-cluster

The part of [Maps on cluster](../../apps/robertn_waze_cluster) that runs in
the background: it puts the CarPlay or Android Auto map on the instrument
cluster of a BMW with iDrive 7.

You don't install or use it on its own. The Store installs it with the
**Maps on cluster** app; you control it in Cat Clusters › **Map**, or in
Maps on cluster. Settings, what to do if the map doesn't show, and how to
send logs: [Maps on cluster](../../apps/robertn_waze_cluster/README.md).

## For developers

Shows the CarPlay instrument-cluster map (Waze, Apple Maps or Google Maps),
or Android Auto's (Google Maps), on the instrument cluster of a BMW with an
iDrive 7 head unit (MGU). It runs as root tools on the head unit and is
driven from the HMI by the companion app
[robertn_waze_cluster](../../apps/robertn_waze_cluster).

Both send the cluster map only as H.264 video, with no map data, so this is
a video pipeline:

1. **Ungate the second display.** A patch of carplay, applied in its
   memory at start while `/usr/bin/carplay` stays as it ships, makes `KI_KOMBI_VARIANT` 7 resolve to a supported
   cluster variant, makes CarPlay start the cluster stream itself, and
   advertises the size the map is shown at, and asks the phone for at most
   30 frames a second, the most the map is updated, to save the Wi-Fi it
   shares with the phone's audio
   ([patch/PATCH.md](patch/PATCH.md)). Another, applied in aapd's memory
   while `/usr/bin/aapd` and `/etc/aapd.conf` stay as they ship, does the
   same for Android Auto (PATCH.md "Android Auto"). Each is applied only where it is supported,
   and each on its own.
2. **Capture.** The phone sends the stream as RTP to the stock media-bus sink,
   AVB stream `media_transport.avb_streaming.15`; the render joins it as an
   extra receiver. It also listens on a local UDP port and a FIFO, which
   other sink patches can point at.
3. **Decode.** One decode thread depacketises RTP to H.264 Annex B
   (`src/rtp_h264.*`) and decodes it with the unit's Intel Media SDK / VAAPI
   on `/dev/dri/renderD128`, through any lost packets.
4. **Draw.** Each frame goes to the shared cluster renderer,
   [cluster-render](../cluster-render), as a video layer (`src/map_feed.*`)
   on its `map` target, and on `hud` when the map is shown there.

### Install and remove

The Store installs it with the app `robertn_waze_cluster`; it requires
`cluster-render` and `mgu-deploy` (`component.json`, `"requires"`).

**Install.** The deploy tool runs `patchd.js activate` as root. On a car
coded `KI_KOMBI_VARIANT` 7 (`high_4_1`, as the firmware's
`/run/variant/kombi` names it), or whose coding cannot be read (planned as
7),
with any carplay build whose edit sites the
patcher finds and verifies, it plans the patch in memory and arms
CarPlay's next start, on trial until it has run healthy on that car (see
Boot recovery), and never stops, kills or
restarts CarPlay: the Store shows a restart pending, the app `Status:
Patched after restart`, and one head-unit start runs CarPlay with the
patch. Over an earlier release's patch of `/usr/bin/carplay` it puts the
shipped file back in the same step; the earlier patch keeps running until
CarPlay next starts, which then applies the patch in memory, so no restart
is needed for it. It then does the same for Android Auto on any aapd build
it can plan: an earlier release's patch of `/usr/bin/aapd` and `/etc/aapd.conf`
goes back as they ship, and the patch is armed in aapd's memory. Where the
sites are not found or not recognised, or another tool's change is found
beside our own edits, it leaves everything as it is, and the app's Status
says why; bytes away from the sites do not count. On a car coded
otherwise it plans nothing, drops a patch planned for another coding and
puts an earlier release's patch back as it ships. On a cluster coded 9 or
10 CarPlay and Android Auto show the map themselves, and the app says
`Built in`; on 0 (no cluster display) or any other coding the map's
geometry is not known to fit, and it says `Not supported — no cluster
display` or `Not supported — this cluster`. A car software update that
replaces CarPlay or aapd leaves them running as they ship until the next
install or Patch. A patch you turned off with Remove patch stays off across
updates, car software updates and restarts, until you press Patch
(PATCH.md "Install-time activation", "In memory").

**Remove.** In the Store, remove the app, then the tool (refused while the
app is installed). `patchd.js deactivate` turns both patches in memory
off, reverts our edits to carplay, aapd and aapd.conf where an earlier
release wrote them and drops our backups; the deploy tool then removes this
tool's services and files. The next head-unit start runs the original
CarPlay and aapd.

### Using it

The app's **Patch** and **Remove patch** buttons, for CarPlay and for
Android Auto, apply and revert the patches through the root patch daemon
`patchd`. A change takes effect when CarPlay (or aapd) next starts: `patchd`
restarts CarPlay at once only where that cannot restart the head unit
(PATCH.md "Activation"); otherwise, and for Android Auto always (an aapd
started on its own gets no touch input), the app shows **Restart head
unit**.

**Never `systemctl stop` or `restart` carplay or aapd**: CarPlay dumps core
on SIGTERM, which restarts the head unit.

**Restarting CarPlay alone.** An app may ask `patchd` to restart CarPlay by
itself (`carplay-restart`), so a phone's map the render lost comes back
without a head-unit restart: only with the owner's confirmation (the car in
P; a call through CarPlay may drop), at most once every 2 minutes and 5
times a boot (the head unit only sleeps while the car is switched off, so
the count runs on until the head unit restarts), only while CarPlay runs
the patch, and only where `patchd` may restart CarPlay at all, as for an
apply (PATCH.md "Activation").

**Boot recovery.** If a patch keeps the head unit restarting, the boot step
stops arming CarPlay's patch in memory (and restores the original aapd)
before CarPlay (or aapd) starts: after three failed starts for a patch not
yet proven on that car, after five for a proven one, or, where the head unit
stays up, at CarPlay's first crash in one start for a patch not yet proven,
its second for a proven one. CarPlay comes back without
the map, its Status reads `Removed — head
unit kept restarting`, and its Patch button applies the patch again
(PATCH.md "Boot recovery"). A start in which CarPlay ran a healthy minute
counts as one that ended in order, with or without a shutdown record,
unless a crash restarted the head unit; so do the Store's restarts.
Android Auto's patch is removed at the first crash of the patched aapd,
and aapd is started again after every end, so Android Auto comes back
without the cluster map; the patch stays off until
its Patch button applies it, an update brings a newer patch, or a car
software update replaces aapd or aapd.conf (then it is tried again, on
trial).

To break a loop by hand: keep the phone from connecting (unplug it, or turn
off its Wi-Fi and Bluetooth), then over SSH run
`sh /var/opt/waze-on-cluster/current/woc-patch.sh off` (CarPlay: its next
start runs stock) or `... woc-patch.sh aa-revert` (Android Auto), and restart
the head unit.

**CarPlay's views (a test in the car).** With the patch, Google Maps puts
the centre screen into its 2D route overview while the cluster gets the
3D map; without it the centre screen is normal and the cluster has no map.
What our cluster description does differently from an Audi where Google
Maps kept both screens in step is most likely the safe area, then the URL
the phone is asked for. patchd's apply makes the patch one of three
views, each one plan (PATCH.md "Views"). Maps on cluster no longer offers
them (its **Test variant** went again: Google Maps' own 3D setting put the
centre screen right), so they are for a test by command; a view other than
`map` saved before stays saved until an apply with `"view":"map"`, which
the app's **Patch** sends while such a view is saved or running (its Status
then reads `Update needed`).

| View | The phone is asked for | Safe area at 1088x480 |
|---|---|---|
| `map` | the map alone (Edits 5 and 6: `maps:/car/instrumentcluster/map`) | 8x368 at (534, 72) |
| `wide` | the map alone, as `map` | 504x368 at (286, 72) |
| `classic` | its full cluster page (both URL edits stock, as cars ran before 0.9.11) | 504x368 at (286, 72) |

`map` is the default and the way back. patchd's apply with `"view"` saves
it (`/var/opt/waze-on-cluster/carplay-view`), plans it and restarts
CarPlay as any apply does (on trial, under boot recovery); Patch without a
view, an install and boot recovery's re-plan keep the view saved. A view
that is none of the three, or a change within 10 s of the last, is
refused. The status says `view` (the one saved) and `view_applied` (the
one the running CarPlay was planned with), and a correct plan of the
chosen view reads as up to date.

**Android Auto.** **Zoom out** and **Zoom in** change the density the phone
is told (150-400 dpi, 180 by default; lower shows more map with smaller
text), and **Hide phone's turn card** crops Google Maps' turn card off the
top of the map. Each takes effect when aapd next starts.

**When the map shows.** The map comes up in the cluster's central map slot
at the stream's first non-blank picture and stays while the phone's
cluster stream is live. When the stream ends, stays blank for `blank_ms`
(10 s) or freezes for `freeze_ms` (10 s), the slot goes back to the
cluster's own content until the next picture. The render runs from boot and
decodes whether or not the map is shown, since the phone sends a keyframe
only when its stream starts: a render that missed the start shows nothing
until the phone reconnects. While cluster-render reports the map's target
parked, waiting or unavailable (the cluster shows other content in the slot,
the slot is locked, the HUD gives way to BMW's lists and pop-ups), or its host hides it,
one picture a second is made and none is sent; the newest goes the moment
the map is seen again, and is the first one the cluster writes (cluster-
render's `fresh_ms`) unless the cluster's target cannot wait for it (tiles
of the map a change uncovers there). With a cluster-render that does not
take `fresh_ms`, only a map its host hides counts as not seen.

**BMW's turn box.** While the map shows, BMW's CarPlay turn-by-turn box on
the cluster is hidden (cluster-render README, "Guide hold"). The app's
**Hide BMW's turn box** checkbox turns that off and on at once.

**Turn card.** The next manoeuvre (an arrow, the distance and the road),
the arrival time and the time left as an image layer over the cluster map
(`src/turn_card.h`): at the top of the map, on two lines (the default);
below the phone's position arrow and the street name it writes there,
compact (all on one line); or none. It shows and hides with the map, on
the map slot only (not while hosted: a theme that hosts the map draws its
own sign from the status line's turn fields, below). The app's **Turn
card** sets where, kept in `turn_card_state_file`. Where the carplay
build allows it, CarPlay's patch asks the phone for the map alone, so the phone draws no turn card or arrival
time of its own there, and centres its car arrow in a narrow safe area
down the middle of the map, where every navigation app then puts it
(PATCH.md, Edit 4 "Safe area" and Edit 6; the default view, `map`: the
test views `wide` and `classic` advertise a wider one, "Using it"). The arrows follow BMW's own: a
heavy white way to go, the roads not taken (a fork's other branch, the
motorway left, a roundabout's ring) grey. The text is antialiased Roboto drawn ahead of time
(`src/card_font.h`, `tools/card_font.py`; Apache License 2.0,
`LICENSES/Apache-2.0.txt`), with Latin, Greek and Cyrillic letters. A road
name in another script takes its letters from that script's pack in
`fonts/`, drawn ahead of time from Noto (`src/card_pack.h`; SIL Open Font
License 1.1, `LICENSES/OFL-1.1.txt`):

| Pack | Letters | Size |
|---|---|---|
| `card-ko.font` | Korean: KS X 1001's 2,350 Hangul syllables | 345 KB |
| `card-ja.font` | Japanese: kana and JIS X 0208's 6,355 kanji | 1.1 MB |
| `card-zh-hans.font` | Simplified Chinese: GB 2312's 6,763 hanzi | 1.1 MB |
| `card-zh-hant.font` | Traditional Chinese: Big5's 5,401 level 1 hanzi | 920 KB |
| `card-he.font` | Hebrew | 2 KB |
| `card-ar.font` | Arabic, Persian and Urdu letters | 19 KB |
| `card-th.font` | Thai | 5 KB |
| `card-ka.font`, `card-hy.font` | Georgian, Armenian | 4 KB, 6 KB |

A pack is mapped, read-only, the first time a road name has a letter of
its script, and only the parts of it drawn are read from the file; road
names in Latin, Greek and Cyrillic open none. A line's CJK letters come
from the Japanese pack where it has kana, otherwise from the first pack,
in the order of the region the last line that told one apart was in,
Simplified then Traditional Chinese then Japanese, that has them all.
Arabic letters are joined, a Hebrew or Arabic line is shown right to left
with its numbers left to right, and Thai tone marks over a vowel are
raised. Scripts that need a shaping engine (Devanagari and the other Indic
scripts, Khmer, Myanmar, Lao) are not drawn. A letter none of the fonts
has is a `?`, and a line that does not fit ends in an ellipsis.
`make build/host/turn_card_preview` writes every kind of card as one
picture, `scripts` the road names in each pack's script, `--hud` the HUD's
arrows, `--cam` the HUD's tall cards with a speed camera.

**The HUD's turn arrow.** With the map on the HUD, the same manoeuvre goes
over it as a small card of its own (`render_hud_card`): a white arrow about
64 px high, the distance's number in 34 px digits with its unit after it
(or below it where both do not fit), a roundabout's arrow with its exit,
a dot for a manoeuvre whose arrow is not known; no road, no arrival time.
Its plate is opaque black, which a HUD shows as clear glass: it only keeps
the map's lines from under the arrow. It has a fixed place in the HUD's
own pixels, whatever the HUD map's **Size** and **Position**: on the F
Series HUD (480x240 in slot 0x373, of which the windshield shows about x
22-446, y 54-199, BMW's speed limit, its bar and the speed always over the
left part) at 258,62, in the free right part (x 228-440, y 60-193); on the
800x480 HUD 4/3 as large at 496,108; on any other 8 % in from the HUD's
top right corner (`hud_card_place`, `src/turn_card.h`; the places are
within about 15 px until a photo of the car's HUD checks them). The arrow
takes the card's top 176x72 (235x96 at 4/3); the card itself is the tall
one, 176x128 (235x171), with room for a speed camera under the arrow (next
paragraph) and transparent there without one, so a camera that comes or
goes never makes the layer again; on a HUD where only the arrow's 176x72
fits, the arrow alone.
It is there only while the HUD map shows the phone's map, live, and a
manoeuvre is there: never the copy of the centre screen, which never goes
to the HUD, so it stays while the cluster shows the copy. Its layer never
asks for or holds the HUD's slot or keeps the HUD over BMW's pop-ups. Our
HUD map in 0x373 makes the cluster turn off BMW's own HUD arrow (slot
0x350), so this one stands in for it. On by default (`hud_turn_card = 1`);
the app's checkbox for it keeps its choice in
`turn_card_state_file` beside the card's (`{"cmd":"turn_card","hud":"0"|"1"}`).
The status line says the setting, `"hud_turn_card":0|1`, and where the
arrow is, `"hud_card"`: `on` (the arrow drawn), `off`, `no_route` (the HUD
map shown, no manoeuvre, a camera alone on the card or not) or `no_map` (no
HUD map shown and live for it).

**A speed camera under the arrow.** Cat Clusters (0.33 and later) keeps
`/dev/shm/cat-clusters/hud_extras.json` fresh while it has a speed camera
from its places database to show (`hud_extras_path`, `src/hud_extras.h`):
one flat JSON object of version 1, the camera's kind (a point, an
average-speed section ahead or inside it, a zone ahead or inside it), its
type, limit, distance, the section's average and how far over the limit
the car is. While the phone's map is on the HUD, the card draws it in its
bottom 176x52, under the arrow, or alone without a route (with
`hud_map_when` `route`, only while the map is there): the limit in a
red ring (without one, a traffic light for a red light, a stretch of road
for a zone, a camera otherwise; never a camera's sign in a zone, as in
France, where that is not allowed), then on the first line the distance
(`350 m`, `1.2 km`) or inside a section its average (`123 km/h`), white,
amber when the car is over the limit and red when over by more than the
driver's margin, and on the second, grey, what it is (`AVG`, with what is
left of the section, `ZONE`, `MOBILE` for a spot where mobile cameras are
often set up) and by how much the car is over (`+12`, in the same colour).
The file is read at most every 250 ms, and only while it is a regular file
of at most 1024 bytes, not a link, of version 1, its `t_mono` the same
monotonic clock (not more than a second ahead), each value from its list;
it is fresh while it is no older than its `ttl_ms` (1500, held to
500-5000), and Cat Clusters writes it again at least every second while it
has a camera: a file that stops being written goes stale and its camera
goes within a pass of the main loop (when the copy read would go stale
before the next read, it is read once more first, so a file written again
in the meantime keeps its camera); missing, stale or not one to read,
nothing is drawn and the HUD shows no words of its own. Each change of the
file's state is one log line, `hud extras: ok|stale|absent|bad (<why>)`,
never a value. Every status line has `"hud_cam"`: `no_room` (the HUD map
shown and the tall card does not fit this HUD, whatever the file says, so
Cat Clusters draws the camera in its own HUD layout instead), `no_map` (a
camera and no HUD map shown and live for it), `stale`, `absent` or `bad`
(the file's state), `on` (the camera drawn) or `none` (the file fresh, no
camera); no field from a version before 0.18. A row of lanes on the HUD,
if one is ever drawn, gives way to the camera while it is 300 m away or
nearer. The cluster's turn card never shows the camera (on the cluster, a
Cat Clusters theme shows it). With a camera on the HUD there can be two
speed limits on it: BMW's sign at the left, which the car read from the
road, and the ring at the right, from the database; the sign on the road
is the one that counts.

**The HUD map only with a route.** With `hud_map_when = route` (the app's
`{"cmd":"hud_map","when":"route"}`, kept in `hud_route_state_file`) the HUD
map is there only while a navigation guides: the Guidance service's
`guidanceState` calculating or active, or its `guidingProvider` naming a
phone (`src/guided_card.h`), as the turn card reads it. Without a route the
render has nothing on the HUD, no connection and no layer, so BMW's own HUD
content or another app's HUD theme has it, and `hud_why` says `no_route`.
Without a route there is no HUD card either, so no speed camera under it:
the app that writes hud_extras.json shows the camera in its own HUD layout
then; the camera never brings the map. A route's start is said first:
`route_soon` for 3 s, still with nothing on the HUD, then the map, so an app
that draws on the HUD without a route can step aside before the map comes;
`status.json` is written at once when this changes. The guiding's end keeps
the map 30 s (a stopover, a recalculation, CarPlay coming back after a
restart), and a route that ends within its 3 s never shows the map. Until
the guiding is known (`route_wait`, after the render starts or the Guidance
service goes) there is no map, for 60 s at most; not known by then, or with
`guidance = 0` or without vsomeip, the map shows as with `always`. While the
map shows, a guiding not known keeps it. `always`, the default, is the map
as before 0.19. Each status line carries the choice, `hud_map_when`
(`src/hud_route.h`).

**Turn fields.** Every status line (and `status.json`) has the
navigation's next manoeuvre, for an app that draws its own turn sign (a
Cat Clusters theme's map window): `"turn"` its kind as the control socket
names it (`none` without one), `"turn_exit_deg"` a roundabout's exit,
`"turn_dist"` the distance as shown (`"200 m"`, `""` without one),
`"turn_src"` whose it is (`carplay`, `aa`, `bmw` for the BMW navigation's
route box, `""`) and `"turn_age_ms"`, the time since it was last set or
confirmed (each pass of the render's loop confirms it while the navigation
link still holds it; `-1` without one) (`src/turn_status.h`). Never a
road name, never the app's example. The navigation is read once the turn
card, the HUD's arrow, a theme's window hosting the map or the copy of the
centre screen is first on. While a manoeuvre is there, `status.json` is
written every second whether or not the line changed, so a reader that
adds the file's own age to `turn_age_ms` (Cat Clusters takes a turn under
3 s old) keeps it.

The turn fields are format 2 (`"turn_v":2`), which adds, after those five
(they keep their meaning and values), what the navigation says beyond the
card. `"turn_kind"`: the kind as `"turn"` names it, except a roundabout
where traffic keeps left, which the card draws with the plain mark and
`"turn"` names `other`: here it is `roundabout`. `"turn_m"`: the metres to
the manoeuvre, `-1` not known; `"turn_m_exact"` `1` when they are the
phone's own count (CarPlay's distance to the next manoeuvre, kept until
the phone sends another, gone with its list of manoeuvres), `0` when read
from the distance shown (the route box's and Android Auto's: its number
times its unit, metres or kilometres, rounded); `"turn_m_age_ms"` the time
since the render got those metres (the phone's datagram or the route box's
notification that brought them, `-1` without), so a reader can tell how
far the car has gone since. `"turn_angle"`: the road the manoeuvre leads
to, in degrees clockwise from straight ahead (-179 to 180), for any kind
CarPlay gives it for (its junction's exit angle) and for a roundabout from
any source (its exit, `turn_exit_deg` where that is set; a U-turn round it
180); `null` otherwise. `"turn_side"`: the side traffic keeps to there,
`right` or `left` (CarPlay's driving side, the route box's roundabouts),
`""` not known. `"route_state"`: `guiding`, or `rerouting` while the route
is being found again (CarPlay's route guidance state rerouting, loading or
locating; the BMW navigation's guidanceState calculating), `""` not known;
the route box's is `guiding` while guidanceState is active, or while a
phone's guidance shows in it (guidingProvider); Android Auto's (`"turn_src"`
`aa`) is `guiding` while it has a list of events, and never `rerouting`.
`"turn2"`: the manoeuvre
after it, named as `"turn_kind"` (`none` without one), and `"turn2_gap_m"`
the metres from the next manoeuvre to it (CarPlay's distance between the
two; the route box's and Android Auto's distances' difference; `-1` not
known). Without a manoeuvre each of them has its value for none. A later
format only adds fields after these and raises `"turn_v"`. None of it
changes the card or the HUD's arrow.

What it shows is the phone's own next manoeuvre, whatever the cluster's
central display area is set to, while the patch's hooks report it
(`guidance_socket`, `src/guidance_hook.h`): with CarPlay or Android Auto
patched in memory, `libwocpatch.so` passes on, in carplay, the iAP2 route
guidance as the phone sends it (the current list of manoeuvres, each with
its type, road, distance, side of the road and a roundabout's exit angle)
and, in aapd, the list of events it sends the navigation (ProjectedModeGuiding
0xFB35), each as one datagram to that socket, carplay's only once its
values check (PATCH.md "The phone's guidance"). The card shows the first manoeuvre: CarPlay's with the distance
to it as the phone shows it, Android Auto's with its event's distance; the
whole list is kept. CarPlay's manoeuvre types are drawn as carplay converts
them for the navigation: turns, slight and sharp turns, U-turns over the
side traffic keeps to, keep left or right, an off-ramp as an exit to its
side, a roundabout by its exit angle where traffic keeps right, the
destination ahead or on a side; a ferry, a motorway entry or a change of
motorway get the plain mark. The card follows the hook of the phone whose
guidance the navigation shows (guidingProvider names CarPlay or Android
Auto), and only then. A hook reports until its program ends or its
phone says no route is set (CarPlay's routeGuidanceState no route or
arrived, Android Auto's guidance state inactive); the log has each change of
where the card's manoeuvre comes from.

Otherwise (no hook reporting, among them a carplay whose session or route
guidance the hook does not recognise, the car's own navigation, a
navigation app that sends CarPlay no route guidance) the card shows the BMW navigation's
next manoeuvre as the cluster's route
box has it, CarPlay's guidance included (`guidance = 1`): the tool reads
GuidanceEventList (SOME/IP 0xFB1B, event 0x8002) as uid 5000, the way the
HMI does, and only reads (`src/guidance_link.h`, `src/route_box.h`). Each
of its events is a kind (a turn, a fork, a roundabout, the destination, an
empty slot) and a direction: a turn's straight on, left, slight, sharp,
right or U-turn, a fork's keep left or right, a roundabout's exit (its angle
and number), the destination's side. Distances come in metres or
kilometres. A kind not seen on a drive yet (a ferry, a motorway entry) gets
a plain mark, with the distance and road still shown, and the log names its
number once, never the road. The box empties now and then while the
navigation guides (a route's start, a recalculation); the tool also reads
whether it guides (Guidance 0xFB1A: guidanceState, event 0x8002, for BMW's
own route, and guidingProvider, event 0x8015, for CarPlay's or Android
Auto's), and while it does the card keeps an instruction with no distance
(the way out) through those spells and one with a distance for 2.5 s
(`src/guided_card.h`). The arrival time, `HH:MM` in bold, over the time
left (`12 min`, `1 h 05`) in a segment of its own after a thin divider at
the card's right end (on the compact card the time left only where the
road still fits), is the destination's as the navigation has it
(Guidance's finalDestinationInfo, event 0x8005, `src/arrival.h`). Nothing
in it says whether its hour is the car's (CarPlay's is UTC until the phone
sends its time zone), so the card checks each payload, as it comes, against
the car's own clock (KombiIF's statusShowTimeDate) plus the time left, and
keeps the outcome until the next one: within 2 min, it shows
it; off by a time zone's whole quarter hours, it shows the car's clock plus
the time left; otherwise, or while the car's clock is not known, no
segment. The log has the event's length and the 26 bytes the card reads, in
hex (not the destination's position after them), and each change of the
check's outcome. The tool loads the unit's libvsomeip3 at run time, once
the card is on, so it starts on head-unit software without vsomeip 3 too.
The cluster's central display area (CAR › Settings › Displays › Instrument
cluster) decides whether there is a route box to read: set to Off or
Assisted Driving View, the navigation gives the card no manoeuvres. The
tool reads that setting (KombiIF's statusConfigurationKombi5, event 0x8037,
`src/cluster_nav_view.h`; the log has the first payload and each change),
and while the card is on, its map shows on the cluster, the navigation
guides and the card follows the route box (no hook reports), the status
line names it:
`"turn_card_blocked":"off"` or `"assisted_driving_view"`. The view the
cluster switches to by itself while driver assistance is active is not part
of that setting, and the status line does not name it.
Without a saved choice the card is at the top over CarPlay's map and off
over Android Auto's, which draws a turn card of its own: the map is the
phone's whose guidance the navigation shows (guidingProvider), or while
none does, Android Auto's while its stream is 1280x720 and CarPlay's
alternate screen is not connected. While the app sends a
manoeuvre (its **Show an example**), the card shows the app's until the
app sends `none`, or for 12 s at most (`src/card_choice.h`): the app's own
end does not come while its page is in the background.

**Where the map shows.** The app's **Show on** sets the cluster, the HUD,
both or neither (**Off**), at once. On the HUD the frames are scaled on the
head unit to the size shown (**Size**, 30 % to 100 % of the HUD's width, or
Standard, about 57 %; 100 %, the whole width, only on the F Series HUD,
cluster-render's 480x240 in slot 0x373, and at most 85 % on the others, the
800x480 one included, where wider is cut off at its edges: a larger size
shows as 85 % there, and the status line's `hud_max_pct` says which; at
100 % BMW's own gear, speed limit sign and speed sit over the map's left
part), moved by **Position** (the status line says the size and place as
asked too: `hud_width_asked`, `hud_x_asked`, `hud_y_asked`), the corners
rounded and a
night map's background made black, which the HUD shows as nothing. With
both, the HUD gets up to half the upload budget, only what it uses. The
HUD map steps aside while BMW's HUD lists and pop-ups show (never for route guidance),
unless **Keep HUD map over BMW's pop-ups** is ticked. **Own settings for
this driver** gives the driver profile in use its own copy of these
settings.

**Why the HUD has no map.** The status line says it in `hud_why`, a short
code, `""` while the HUD map shows: `off` (Show on, or the driver's
settings, without the HUD), `disabled` (cluster-render disabled the hud
target), `no_renderer`, `refused` (cluster-render refused the layer or
has it in error), `no_phone_stream` (CarPlay's cluster stream is not
live: no alternate-screen connection, no frames), `stream_lost` (it
arrives, nothing is decoded: the render missed the stream's start, as
when an install restarts it during a CarPlay session, or the decoder gave
up), `no_picture` (nothing decoded yet, or for a moment the layer's first
frame on its way: at the phone's first picture, at each step of the HUD's
size), `blank`, `frozen`, `slot_stock`
and `slot_foreign` (BMW's own content or another app holds the HUD's
slot), `under_alert` (under an exclusive layer, as Cat Clusters' HUD
probe's), `waiting`, `stalled` (no frames for `idle_ms`), `no_route`,
`route_wait` and `route_soon` (`hud_map_when` `route`: no route, the
guiding not known yet, a route started and the map comes in 3 s; "The HUD
map only with a route"), or `shared`: the map shows, and another app's
layers show on the HUD too (`hud_others`
names them, from cluster-render's status text; a Cat Clusters HUD theme's
dark pixels are clear glass over the map). `hud_reason` has the reason in
English; for `stream_lost` it says which: `Stream lost: the stream arrives
with nothing decoded since HH:MM:SS` (a start missed: it comes back when
the phone reconnects, nothing on the head unit can ask the phone for a
keyframe) or `Stream lost: the decoder gave up its sequence at ...`. Each
change of the HUD's state or code is logged as a status line with a
plain one: `hud: the map not shown: <why> (<reason>)` or `hud: the map
shown`; the layer's first frame on its way only if it takes over a second.

**Inside another app's scene.** An app that shows a scene file on a target
with `layers` 1 can host the map there (cluster-render PROTOCOL.md
"Hosting another target"), and so can an app that draws a target with
layers only, a cluster theme on the panel for example, with no scene file
(PROTOCOL.md "Hosting from layers", cluster-render releases after 0.8.1): the map
is then drawn only in the rect it names, scaled on the head unit to that
part of the picture, under the theme's layers (the map's layer is marked
as the hosted map, so cluster-render knows it). With
`hosted_vpp_scale = 1` the GPU does that scaling instead ("Experimental:
hosted_vpp_scale and always_packed" below). The app hiding its layers,
ending the host or exiting puts the map back on its own slot, and so does
any host whose place the map cannot be drawn in (its part misses the map,
or lands smaller than 64x32), a scene's host included. An app that
shows the map nowhere on one of its pages sends its host with `shown` 0
and `hide` (PROTOCOL.md "Hosting from layers"): the map is then hidden,
nothing of it sent, while the app's layers are drawn on that target and
no other app shows the map; without `hide`, `shown` 0 puts it back on its
own slot.

### Settings

Settings are in `waze-on-cluster.conf` (documented inline), which each
install writes anew. Besides it and the command line (the Android Auto
crop, PATCH.md), the service reads only the app's saved choices
(`/var/opt/waze-on-cluster/map.state.conf`, the turn-box setting, the turn
card's, the copy of the centre screen's and the HUD map's `hud_map_when`)
and the opt-in settings in `/var/opt/waze-on-cluster/features.conf`. On the
cluster the map goes on its map slot, or into a hosting app's scene or
theme.

`/var/opt/waze-on-cluster/waze-on-cluster.local.conf`, which versions up to
0.10.9 read, is not read; it stays on the unit for a downgrade, and the log
names it at each start.

### Map size and upload

cluster-render writes only the 64x64 tiles of a frame that changed. The
upload budget is cluster-render's: set it with `upload_kb_per_s` in
`/var/opt/cluster-render/cluster-render.local.conf` (cluster-render README,
"Upload budget").

The map covers the cluster's central map area, 1088x480 on the 1920x720
panel. The patch advertises exactly that, so `tex_size` must equal it.
`src_crop` takes part of a picture of one size and scales it to `tex_size`
(Android Auto's 1280x720 stream has its map in the top 1280x564).
`map_rect` draws the map stretched into a rect of the map slot.
`target_fps` (30) caps the frame rate; `picture_fps` (0: every frame) makes
at most that many pictures a second, which saves CPU when the phone sends
more than the cluster takes (set it to `target_fps` then). While another
app's layer on the cluster asks for upload bandwidth (cluster-render's
`others_fps`), the renderer writes the map at most at the rate it asks, 15
a second at the least, and the pictures follow; when that app hides its
content or exits, both go back to these settings. Nothing is written to
disk for it.
`always_packed = 1` sends fewer bytes for the same map ("Experimental:
hosted_vpp_scale and always_packed" below).

### Experimental: hosted_vpp_scale and always_packed

Two settings for a head unit that is short of CPU or of upload to the
cluster, for example while an app hosts the map in its own scene. Both are
0 (off) by default, and with 0 nothing changes.

| Key | What it does | When it helps | Cost |
|---|---|---|---|
| `hosted_vpp_scale` | While an app hosts the map and the HUD map is off, the decoder's VPP crops the host's part of each picture and scales it to the size shown, on the GPU. The CPU then copies and packs only that part and scales nothing. | A hosted map: the CPU neither copies the whole 1088x480 frame nor scales it. | VPP's scaling looks a little different from the CPU's. |
| `always_packed` | Every update of the cluster's map, in its own slot or hosted, goes as packed 4x4 colour blocks, never the exact picture. Only the blocks that changed are sent, at most 64 rects an update. The whole packed picture goes once when the map's layer starts (a new stream, a new size, a host moving it). A still map sends nothing. The HUD map is not affected. | Little upload to spare: about a third of the exact bytes, or less, for the same change. | A slightly softer picture: thin lines and small text show the 4x4 blocks. |

They can be used alone or together; with both, the GPU-made part is packed.

**Turning them on.** Add the lines to `/var/opt/waze-on-cluster/features.conf`,
which updates keep and earlier versions do not read:

```
hosted_vpp_scale = 1
always_packed = 1
```

They take effect when waze-on-cluster next starts (the next head-unit
start). A restart of the service applies them at once, but the map stays
blank until the phone connects again.

patchd moves any it finds in `waze-on-cluster.local.conf` to
`features.conf`, so a downgrade never meets them there.

**What they need.**
- Both: a waze-on-cluster whose `waze-on-cluster.conf` has the key. An older
  one does not read `features.conf` and sends the map as with 0.
- `hosted_vpp_scale`: only acts while an app hosts the map (cluster-render
  PROTOCOL.md "Hosting another target") and the HUD map is off. Otherwise
  the map goes as with 0.
- `always_packed`: a cluster-render whose hello has `always_packed`
  (PROTOCOL.md), `pan_blocks = 1`, and a map (or host's part) whose width
  and height are multiples of 4. waze-on-cluster reads the hello at every
  connection, so a cluster-render updated later is picked up when it
  reconnects.

**Checking they work.** In the log ("Logs" below):
- `decoder: VPP makes the output's WxH at X,Y as WxH (hosted_vpp_scale)`:
  the GPU makes the host's part.
- `render: map layer on ... every update packed (always_packed)`: the map is
  packed.

If one cannot be used, the log says why once, and the map goes as with 0:
- `decoder: VPP cannot make ...`: the part is an odd size, outside the
  frame, more than 8 times smaller than its rect, or VPP failed. That
  stream's pictures are scaled on the CPU.
- `render: always_packed: the map's WxH not packed, ...`: the size is not
  a multiple of 4, or cluster-render does not take it.

**Side effects of `hosted_vpp_scale`.**
- The freeze watch and the minute's tally judge a blank or frozen picture
  by the part shown, not the whole frame.
- A host moving the map, the map going back to its own slot when the host
  drops it, and the HUD map turning on all show the map from the phone's
  next frame.

**Apps that host the map** can turn these on for their users by writing the
lines into `features.conf`, never over a value the owner set. Remove the
lines when the app is removed.

Not yet measured on a car: the unit's VPP with a part, the packed picture
and the CPU and GPU cost. `waze-on-cluster.conf` has the details for each
key.

### Copy of the centre screen

Experimental, and off until the app turns it on (**On the cluster** →
**Copy of the CarPlay screen** under **More** in Maps on cluster). While
CarPlay is on the
centre screen, a cluster theme's map window (Cat Clusters' Track layout, or any
app that hosts the map: "Inside another app's scene" above) shows a copy
of the centre screen instead of the phone's cluster map: the phone's
navigation app as the driver sees it, with its cards, whatever app it is.
No CarPlay patch is needed for it. In every other case the window shows
the phone's map, as without the copy: CarPlay not on the centre screen, the
screen not known, any failure of the grabber or its decoder, the copy off.
The stock cluster without a theme and the HUD always show the phone's map:
the stock cluster shows only the middle 504x368 of the map's slot
(patch/safe_area.js), where a copy of the 1920x720 screen would be too
small to read.

**How it works.** The render (`hmi_5000`) runs the head unit's own screen
grabber as its child, only while the copy is wanted and for 10 s after
(`mirror_hold_ms`), so it costs nothing while CarPlay is not on the screen:

```
/usr/bin/winston-grabber --screen=center --geometry=1280x480 --fps=10 --num-frames=0
    --pipeline=h264_msdk(gop=10,gop_ref_dist=1,cbr=2M),file /run/waze-on-cluster/screen.h264
```

It writes H.264 into a FIFO that a second producer reads and decodes
beside the phone's stream, with an MSDK session of its own (`mirror:`,
`mirror decoder:`, `mirror h264:` in the log). The phone's stream is
decoded throughout, one picture a second while the copy is shown (the HUD's
rate with the HUD on), so the phone's map is back in the same pass when the
copy ends. The copy's crop (below) is cut from the 1280x480 stream by the
decoder's VPP and scaled to the map's 1088x480 (the default's map without a
route, 264,118,854,362 of the stream; with one, 548,190,646,274), and the
whole of it into the window (678x288 in Track, whose shape the map crops
are made for). A window whose shape differs from it by
more than 5 % gets it at its own shape, centred, with the theme's window
showing above and below it or at its sides (the log's `render: hosted
on ...` line says which, and by how much).

**CarPlay on the centre screen** is told by carplay's established
connection on local port 6030 (`mirror_screen_port`), the phone's
main-screen stream, which the phone tears down when the iDrive takes the
screen back. It is read from `/proc/net/tcp6` and `tcp` every 250 ms while
it decides, and its changes are logged whenever the copy is there, even
off (`mirror: CarPlay's main-screen connection (6030): ...`). A table that
cannot be read counts as not CarPlay: the screen is never copied blind.
The copy goes on with a picture taken a second after CarPlay came back
(`mirror_settle_ms`; the capture lags and the HMI animates), stays while the
grabber runs (a still screen is no failure), and goes off at once when
CarPlay leaves, the grabber or the decoder fails, or the picture stays black
for a second. A theme that drops its layers and makes them again (Cat
Clusters' layouts whose window opens and closes with a rebuild) takes the
window away for a moment: the copy stays on the cluster for up to 8 s with
nothing drawn, the status still `showing`, so the theme keeps its window
open, and is back in it as soon as the window is; still gone after 8 s,
the phone's map. NOT VERIFIED on the F40: that the connection ends with
MENU and with the reversing camera; between MENU and its end BMW's menu
may show in the window for a moment.

**Choices** (the app's **More**, **Screen copy (experimental)**, kept by
the render in `/var/opt/waze-on-cluster/state/mirror.state.conf`, as the
turn card's): the crop, its fine-tune and 5, 10 or 15 frames a second.
The crops are rects of the 1920x720 screen (`src/mirror_setting.h`), the
map crops made for the shape of Track's window (678x288, within 0.3 %):

- `map` (the default; the app's **Map only (auto)**): only the map, no
  CarPlay dock, Google Maps card or button. `map_route` while CarPlay
  guides (the BMW navigation's guidingProvider is CarPlay), `map_free`
  otherwise, also while the navigation cannot be read (`guidance = 0`,
  vsomeip not reachable). It goes to the route's crop at once and back 5 s
  after the guiding stops, and at least 10 s pass between two such changes
  (each restarts the grabber), so a route that flickers on and off does
  not restart it again and again. The status's `mirror_crop_now` says
  which (`route` or `free`).
- `map_route` 822,284,968,412: Google Maps' 3D view with a route, its car
  at 1348,582 (54 % across, 72 % down).
- `map_free` 396,176,1280,544: the same without a route in Google's 3D
  view, its car at 1034,590 (50 % across, 76 % down) with the street's name
  under it, clear of the Search bubble, Google's logo and the buttons; on
  the flat view the car is 34 % down. Up to 0.16.9 it was
  396,88,1280,544, measured on the flat view, which cut the 3D view's car
  at the window's bottom edge.
- `map_cards` 158,12,1638,696 (**Map with Google's cards**): all but the
  dock and the buttons, Google's turn and arrival cards kept.
- `full` 0,0,1920,720 (**Whole screen**, squeezed across by 11.7 % in
  Track's window, to check); `dock_left` 128,0,1632,720 (CarPlay's dock on
  the left cut off) and `dock_right` 160,0,1632,720, no longer offered by
  the app; X,Y,W,H of one's own (even, inside the screen) by command only.

The presets' edges and the car are from photos (within about 8 px); the
snapshot of the centre screen (Logs) is there to measure them. The
**fine-tune** (the app's **Larger**, **Smaller**, **Higher**, **Lower** and
**Reset**, shown while the copy is chosen) applies to whichever rect the
crop comes to: `mirror_zoom` -5..5, each step up 0.9 of the rect (the map
larger in the window), each step down 1/0.9, around the car for the
route's crop (1348,582) and for the free map's (1034,590), around the
rect's centre otherwise; `mirror_dx` and
`mirror_dy` -10..10 steps of 32 and 24 px (up: `mirror_dy` below 0, the
part copied higher on the screen); the result held inside the screen, its
shape kept, every number even (`{"cmd":"mirror","zoom":"+1"|"-1"|"0"}`,
`{"cmd":"mirror","shift":"up"|"down"|"left"|"right"|"reset"}`; reset
clears the shift, not the zoom). A step that would not move the picture
(at the screen's edge, or the end of the scale) is not taken and logged
so: the numbers stay where the picture stopped, and the first step back
moves it (for `map`, a step counts when it moves the route's or the free
map's rect). The status says the rect in use,
`mirror_rect` (`"X,Y,W,H"`), and `mirror_zoom`, `mirror_dx`, `mirror_dy`.
A state file of a release before 0.16.9 (its crop `dock_left`, the old
default, `dock_right` or `full`, and no `mirror_crop_rev`) is moved to
`map` once, with `mirror_crop_rev` written and a log line; a crop chosen
after that is kept, whatever it is. A fine-tune of `map` or `map_free`
from before `mirror_crop_rev = 3` was made for the free map's old place,
so it is set back to 0 once, with `mirror_crop_rev = 3` written and a log
line (`mirror: ...: the free map's part is 396,176,1280,544 now ...: zoom
Z, shift DX,DY set back to 0, once`); a fine-tune of another crop is kept.
`mirror_crop_rev` is written with the crop and with the fine-tune, so
neither happens again. A new crop, zoom, shift or rate restarts the
grabber (a new rect also the copy's producer, once the old grabber is
gone): the copy stays in the window with its last picture until the new
one's first.
**Test without CarPlay (15 min)** copies
the screen whatever it shows, still only in a theme's window, to check the
grabber, the decoder and the crop where the CarPlay check does not work;
it is never kept and ends after 15 minutes or at a restart. Commands and
status fields: `src/control.h`; every key: `waze-on-cluster.conf`,
"centre-screen copy".

**What the app shows** (the status's `mirror_state` and `mirror_why`):

| What happens | In the window | `mirror_state` (`mirror_why`) |
|---|---|---|
| CarPlay not on the centre screen | the phone's map | `waiting` (`other`) |
| the connection tables do not read | the phone's map | `waiting` (`unknown`) |
| no theme's window, or it is hidden | the phone's map, on its own slot | `waiting` (`not_hosted`) |
| the map on the cluster off | no map on the cluster | `waiting` (`cluster_off`) |
| the grabber starting, no picture yet | the phone's map | `starting` |
| the copy shown | the copy | `showing` |
| the picture black for a second | the phone's map | `waiting` (`blank`) |
| the grabber exits, sends nothing in 5 s, or bytes come but none of them is decoded in 3 s | the phone's map | `retrying` (`exited`, `no_frames`, `decoder`), again after 2 s, doubling up to 60 s; back to 2 s once a grabber's picture is decoded |
| no Wayland socket yet | the phone's map | `retrying` (`no_wayland`), not counted as a failure |
| no grabber, no access to the screen | the phone's map | `failed` (`no_grabber`, `no_access`) |
| 5 failures in a row (a grabber whose picture was decoded breaks the row), or 30 starts in 10 minutes | the phone's map | `failed` (`too_many`), 10 minutes or until chosen again |
| the render stopped during a copy in this boot | the phone's map | `failed` (`crash`) until chosen again |
| a thread, the FIFO or a pipe cannot be had | the phone's map | `failed` or `retrying` (`resources`) |

**Kept from harm.** The grabber runs with `oom_score_adj` 1000 in the
render's cgroup (MemoryLimit 384M, TasksMax 192): at the limit it goes,
not the render. It is stopped with SIGTERM to its process group and
SIGKILL a second later, and only its own pid is ever waited for. Each
decoder keeps its own GPU-copy fallback, so a failure in the copy's never
changes the phone's. While a grabber runs, `state/mirror.running` holds
the boot's id: found at start from the same boot, the render stopped during
a copy, and the copy stays `failed` (`crash`) until the app chooses it
again, so a crash cannot repeat in a loop. A grabber crash does not restart
the head unit (it is not a recovery-manager service, and `LimitCORE=1`).

Not verified on a car (the design's own list): anything on the F40;
`hmi_5000`'s access to `/run/wayland` (group `mgu_wayland`; probe.txt's
`access:` line says); h264_msdk at 1280x480 and 2M, and how often it sends
a frame of a still screen; two MSDK decode sessions and the encoder at
once; the memory and tasks in the cgroup; the load on the HMI; the crop;
VPP's crop of each picture on the unit's hardware.

### Logs

For a report, use the app's **Logs** page (Maps on cluster README, "Logs
and reporting a problem"), or run as root on the unit
`sh /var/opt/waze-on-cluster/current/collect-logs.sh [-o <folder>]`: it
writes `woc-logs-<UTC date and time>.tar.gz` into the folder (`/tmp` by
default) and prints its path. The archive holds both tools' logs, the kept
journal, the samples of each second (`samples.log`), patchd's CarPlay, DLT
and audio lines and the DLT capture's own log (`patchd-logs.json`), the
status files, the patchers' state and the head unit's restart records.
`kombi-net.txt` shows the head unit's link to the cluster (KOMBI), whose
display service the map needs, as it is when you press Save logs:
strongSwan's IPsec associations (`ipsec statusall`) and journal, the
kernel's IPsec counters, the head unit's sockets to the cluster, vsomeipd's
lines about services coming and going, and a ping of the cluster. Each
command only reads and is stopped after 5 s; SPIs, long hex runs and hex
dumps are left out. The cluster's fault codes are not read.
`incidents.txt` lists the tools' `INCIDENT` lines (each time the map was
lost), the boots and the time of the export, oldest first. Every file is
scrubbed before it goes in: VINs, MAC addresses, IP addresses outside the
car's own networks, Wi-Fi network names, phone and device names, keys and
tokens are replaced by tags (one address keeps one tag within an archive).
The coding image, core dumps and the deploy tool's tokens, credentials and
sources are left out.

- The render's log: `/var/opt/waze-on-cluster/log/waze-on-cluster.log`
  (and `.log.1`), in UTC.
- Its status, once a second: `/run/waze-on-cluster/status.json` (what the
  app shows) and `probe.txt` (the sources, the decoder, losses, timing).
  With the copy of the centre screen, probe.txt ends with a `--- mirror`
  section: the mode, state and why, CarPlay's main-screen connection and
  carplay's ports, the gate, the grabber (its command, state, starts and
  failures, memory, threads, CPU and its share of a core over the last
  10 s or so, its last stderr line and failure), the copy's producer (its
  own lines with `mirror ` before each, `mirror rtp:`, `mirror fifo:` and
  so on, so the phone's `rtp:` and `counters:` stay the phone's; its
  FIFO's pipe size, decoder, crop, corrupted pictures held back), the
  render's memory, threads and share of a core, the cgroup's memory and
  tasks against their limits, and what `hmi_5000` may do (its groups,
  access to the Wayland socket, the grabber's mode). The log's `mirror:`
  lines say when the copy goes on and off the cluster and why, the
  connection's changes, each grabber's start and end, and a line a minute
  while there is something to say (pictures decoded, a grabber up, the copy
  on the cluster, a start or a failure; with the grabber's share of a core
  over the minute).
- **Snapshot of the centre screen.** On the app's `{"cmd":"snapshot"}`
  (Maps on cluster's **Snapshot of the centre screen**, under More) the
  render takes one JPEG of the centre screen with the head unit's screen
  grabber (`winston-grabber --screen=center --num-frames=1
  --pipeline=jpeg_msdk(num_frames=1),file …`), once CarPlay's main-screen
  connection (6030, as the copy of the centre screen reads it) has been up
  for 2 s, waiting 120 s at most; a render without the copy, which reads
  that connection, waits 10 s instead. A second command while it waits
  starts the wait again. The grabber runs as the copy's does (its own
  process group, `oom_score_adj` 1000, never waited for in the main loop)
  and is killed after 5 s; it never runs at the same time as the copy's.
  During the copy, once the snapshot is due, the render stops the copy's
  grabber as for a planned restart (the copy keeps its last picture in the
  window, still `showing`), takes the JPEG once that grabber is gone, then
  starts the copy's again; `busy` only if the copy's grabber has not gone
  within 4 s, or while another snapshot is held for or taken (then the
  command is refused and the state stays as it is). With the copy's mode
  on, `snapshot_detail` ends with what the copy showed, such as `; copy
  route 822,284,968,412` (`route`, `free`, the preset's name or `own`, and
  the rect), so the picture can be matched to the crop. A whole
  JPEG (SOI, a frame header with its size, EOI; zero padding after the EOI
  cut) of at most 2 MB (a bigger one fails, `too big for Save logs`) goes
  to `/run/waze-on-cluster/screen.jpg`, 0640: the render's own, no other
  user reads it. Save logs, which runs as its own user in no group of the
  render's, has patchd (root) read it on its logs socket with the same
  checks, and puts it in the archive as it is, as
  `run-waze-on-cluster-screen.jpg` (a file that is not a JPEG of at most
  2 MB is left out with why in `run-waze-on-cluster-screen.txt`). It holds everything on the
  screen; it is in RAM and gone at the next head-unit start, and the next
  snapshot replaces it. The status line's `snapshot` (`none`, `waiting`,
  `taking`, `ok`, `failed` or `busy`) and `snapshot_detail` (at most 160
  bytes: the picture's size, bytes, time taken and time of day, or why it
  failed) and probe.txt's `snapshot:` line, with the counts and the last
  good one, say how it went. It is there to fit a later copy of the centre
  screen to the HUD.
- The journal service keeps in RAM, in `/run/waze-on-cluster-journal/`
  (10 files of 384 KiB), the tools' journal, the lines of carplay, aapd,
  recmgr and the crash handler, systemd's lines about any unit that starts,
  stops, is killed or fails, and the kernel's, without the high-volume
  lines that explain nothing (the firewall's blocked packets, Wi-Fi scans,
  audit records) and with a short summary of each boot's kernel log. Every
  30 s it adds a load line: the load averages, MemAvailable, the processes
  in D state and the 5 processes that used the most CPU.
- It writes the newest of those lines to `/var/opt/waze-on-cluster/journal/`
  only when they are worth keeping across a restart: shortly after a
  failure (an `INCIDENT` line, a crash or failure of carplay, aapd or one
  of the tools, a segfault or out-of-memory kill, a boot recovery step, a
  patch removed) and a minute later, and at each head-unit shutdown. Each
  write is one file `journal-<UTC>-<reason>.log` of at most 256 KiB: the
  last 10 minutes not written yet, lines that repeat with other numbers
  kept only 3 times. It keeps 16 files, 2 MiB at most, and removes the
  oldest of a shutdown before the oldest of a failure.
- The journal keeper samples once a second, in RAM only
  (`/run/waze-on-cluster-journal/samples.log` and its rotations: 6 files
  of 512 KiB, 3 MiB: the last hour or so), never
  on the eMMC. Each line has the second's counts: the cluster stream's RTP
  bytes, packets and frames, its largest frame, the oldest packet's wait
  in the render's queue and its lost, unparseable and dropped packets
  (`rtp=bytes/packets/frames max= wait= lost= bad= drop=`) and the
  pictures given to the cluster's and the HUD's layers (`pic=`), then
  cluster-render's upload (`up=bytes/frames holds=`), each group with the
  ms its writer's counts span (`over=`: two of its seconds read in one show
  as about 2000); each P2P interface's and wlan1's
  received and sent bytes, and errors (`e`) and drops (`d`) when there are
  any (`net=`); and the CPU time and run-queue wait in ms of carplay, aapd,
  the AVB stream handler, the ALSA routing adapter and the tool's own
  processes, by name and PID, then of each of their threads that ran or
  waited 0.1 ms or more (`cpu=name/pid:cpu/wait[tid:cpu/wait …]`, from
  `schedstat`; `?` when its threads cannot be read). Lines with
  `#` say what changed: a process found or gone (a new PID is a restart),
  a thread's name and scheduling policy and priority, an interface that
  appears or goes and its carrier changes, the interface CarPlay's and
  Android Auto's connections use, the CarPlay Wi-Fi band and frequency
  patchd reads, the map's state, host and HUD, and each source that cannot
  be read, with why. Processes are looked for every 10 s.
- While a wireless CarPlay or Android Auto session runs, patchd keeps the
  DLT daemon's tracing on, which the daemon needs to take a reader, and
  raises to INFO only the Cinemo contexts of the app in session (CarPlay's
  `ACP` or Android Auto's `AAPD`, checked by the app's description, the
  contexts by theirs); the default log level and every other context stay
  as they are. A session runs while carplay or aapd holds an established
  connection to another device whose address is on a P2P interface that is
  up, or on the bridge the P2P groups are in while one of its P2P ports is
  up and receives 128 B/s or more (as the Wi-Fi band keeps a session). A
  restart of carplay or aapd is a new session: its contexts are raised
  again. 25 s after the session ends, or when patchd stops, the
  contexts and then the tracing mode go back as they were; one the daemon
  will not take back is tried again, and the mode goes back regardless.
  The follow is refused, with its reason in patchd's log, while another
  DLT reader is open or the daemon's record of this lifecycle holds 400
  lines, keeping room for **Start capture**; it is tried again at the next
  session. Of the DLT lines of those two apps, Cinemo's CarPlay receiver's
  and its audio output's lines about glitches, underruns, lost, late and
  concealed packets and retransmissions, which Android Auto's player
  shares, are kept in RAM (the newest 600) and go to Save logs as `audio`
  in `patchd-logs.json`, with the daemon's time and the message's
  timestamp. Tracing on writes nothing to the eMMC: the head unit's
  `dlt.conf` sets no offline trace or log storage. patchd's CarPlay lines
  in `patchd-logs.json` mark, besides the sink and stream lines, the
  session's commands and the screens CarPlay describes to the phone
  (`modesChanged`, `requestUI`, `suggestUI`, `changeModes`,
  `updateViewArea`, `altScreen`, `uiContext`, `displayPanels`,
  `showsInstruments`, `ShowUI`, `StopUI`). Before patchd restarts CarPlay
  itself it asks for CarPlay's follow first (2 s at most), and again once
  the new CarPlay is up, keeping it 90 s without a session, so the lines
  of its start and of the phone's connection are kept (PATCH.md "Views").
- **Save logs** keeps at most 5 archives in `/var/opt/waze-on-cluster/saved`.
  The Logs page serves them to a phone on the car's Wi-Fi hotspot, at the
  address it shows, while the page is open and for 15 minutes after a save.

### Processes

Each Node process costs the head unit tens of MB of RAM, so the tool runs
as few as it safely can, and native code where it can:

| Service | Runs | As |
|---|---|---|
| `waze-on-cluster` | the render (C++) | `hmi_5000` |
| `waze-on-cluster-patchd` | the patches and settings (`patchd.js`) and the DLT capture (`dlt_capture.js`) | root |
| `waze-on-cluster-recovery` | boot recovery's watcher (`woc-recovery`, Rust; `recovery.js` for each start's boot decision) | root |
| `waze-on-cluster-journal` | the journal keeper and the samples (`woc-journal`, Rust), from 10 s after boot | dynamic user |
| `waze-on-cluster-logs`, `-logs-fw` | Save logs, only while the Logs page needs them | dynamic user, root |

The render also runs the head unit's screen grabber
(`/usr/bin/winston-grabber`) as its own child for the copy of the centre
screen, only while the copy is wanted: as `hmi_5000`, in the render's cgroup,
with `oom_score_adj` 1000 ("Copy of the centre screen" above). It is no
service of its own: a service would start only at the next head-unit start
(the recovery manager reads its list at boot), and patchd (root, Node 8)
cannot give a child both the GPU's and the Wayland socket's groups.

The DLT capture runs inside patchd: both run as root, and a failure of the
capture restarts the capture, not patchd. Boot recovery stays a process of
its own, so a hang, crash or out-of-memory in any other part can never
delay or stop it from recording a crash and turning a patch off. The journal
keeper stays unprivileged, so it never runs as root. A downgrade lays a
`waze-on-cluster-capture.service` that runs the capture on its own; while
that unit is installed or runs, it serves the capture and patchd doesn't.
The capture's own log is in Save logs' `patchd-logs.json` (`capture`).

### The patches

`patch/carplay_patch.js` and `patch/aapd_patch.js` (Node 8, no
dependencies) find their edit sites in the build and check them.
Their edits go into a plan that `preload/wocpatch.c` (`libwocpatch.so`,
preloaded into carplay or aapd) applies in memory; aapd's reads of
`/etc/aapd.conf` open a copy of it with the cluster geometry, in `/run`,
which needs no site in aapd. Android Auto needs the four sites that turn
the cluster display on, size it and start the map; a build where the
place the map is asked for again as the phone reconnects is missing or in
a form the patch does not know is patched without it. Neither file on `/` is
written but to put back a patch an earlier release wrote, from verified
backups, by atomic rename. The install patches any build whose sites are
all found and verify, on trial until it has run healthy on that car; no
list of builds decides it. Edits and sites:
[patch/PATCH.md](patch/PATCH.md).

`woc-patch.sh` (in `/var/opt/waze-on-cluster/current/`) is the shell path,
for reading the patches' state and undoing them without the app:

| Command | |
|---|---|
| `status`, `aa-status` | what is on disk |
| `probe` | where the edit sites are in a carplay binary and whether it is patchable, without writing |
| `aa-probe [<file>]` | the same for aapd (`/usr/bin/aapd` by default) |
| `verify` | whether carplay's patch is complete |
| `off`, `aa-off` | turns carplay's or Android Auto's patch in memory off: the next start runs stock |
| `revert [--force]` | restores the original carplay where an earlier release patched the file; `--force` over another build (a firmware update) |
| `aa-revert [--force]` | restores the original aapd and aapd.conf where an earlier release patched them |

It remounts `/` read-write only for the write.

### Building and testing

```sh
make test                         # host tests
make test-preload                 # libwocpatch.so against a test program, with the unit's toolchain in Docker
make test-x86                     # the C++ tests with the unit's toolchain in Docker (SSE2 paths)
make target                       # build/target/waze-on-cluster and woc-aa-relays in Docker, imports checked
make test-firmware ROOTFS=<dir>   # DLT capture against the unit's own dlt-daemon in Docker
```

`CR` names cluster-render's tree, `../cluster-render` by default; it also
gives the log, the config, the unit's ABI tools and the build image. The
target builds in Ubuntu 18.04 (gcc 7.5, glibc 2.27) against link-only stubs
of the unit's libmfx, libva, libva-drm and IAS AVB bridge
(`abi/*.symbols`).

The repository carries no BMW binary. The patch tests take copies of the
unit's files: `CARPLAY_BIN` (carplay 22.28.3), `CARPLAY_BINS` (other
carplay builds, separated by `:`), `AAPD_BIN` (aapd 22.39.3),
`AAPD_CONF` and `AAPD_BINS` (other aapd builds, separated by `:`); tests
that need one are skipped without it. `test-firmware` takes `ROOTFS`, an
extracted root file system of the unit.

### License

GPL-3.0-or-later (`LICENSE`). `abi/include/mfx/` is a subset of the Intel
Media SDK headers under the MIT license (`abi/include/mfx/LICENSE`).
Third-party files keep their own licenses.

Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the HUD
map up to 100 % of the F Series HUD's width (Size, above), as `CHANGELOG.md`
lists it. 2026-12-14, DrStranger: the copy of the centre screen ("Copy of
the centre screen", above); its grabber's code follows JustAnotherPU's
screen_grab (`SOURCE.md`). 2026-12-15, DrStranger: CarPlay's views ("Using
it") and the snapshot of the centre screen and patchd's DLT markers
("Logs"); the app's Test variant gone again ("Using it"). 2026-12-15, DrStranger: the HUD's turn arrow and the status line's
turn fields ("The HUD's turn arrow", "Turn fields"). 2026-12-15, DrStranger:
the copy's map crops, their choice by CarPlay's guiding and their fine-tune
("Choices" under "Copy of the centre screen"), the snapshot taken during the
copy ("Logs"). 2026-12-16, DrStranger: the free map's crop on Google's 3D
view and its one-time reset ("Choices"); why the HUD has no map ("Why the
HUD has no map"). 2026-12-16, DrStranger: CarPlay restarted alone at an
app's confirmed request ("Using it"). 2026-12-18, DrStranger: a speed
camera of Cat Clusters under the HUD's turn arrow, the HUD card always the
tall one where it fits ("A speed camera under the arrow"). 2026-12-18,
DrStranger: the HUD map only while a navigation guides ("The HUD map only
with a route"). 2026-12-19, DrStranger: the status line's turn fields of
format 2 ("Turn fields"); Cat Clusters' Map controls it too (the opening
lines), the copy's choice under More ("Copy of the centre screen").
