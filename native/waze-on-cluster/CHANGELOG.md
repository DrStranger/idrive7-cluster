# Changelog

## Unreleased

## 0.20.0

The status line's turn fields, and `status.json`'s, are format 2: after
the five of before, which keep their meaning, `turn_v` 2; `turn_kind`, the
kind with a roundabout where traffic keeps left named as one (`turn` stays
`other` for it); `turn_m`, the metres to the next manoeuvre, CarPlay's own
(`turn_m_exact` 1) or read from the distance shown (0), with
`turn_m_age_ms`, how old they are; `turn_angle`, the angle of the road it
leads to for any kind CarPlay gives it for and for roundabouts; `turn_side`,
the side traffic keeps to; `route_state`, `guiding` or `rerouting`; and the
manoeuvre after it, `turn2`, with `turn2_gap_m`, the metres between them.
For an app that follows the route, such as Cat Clusters; the turn card and
the HUD's arrow are as before.

Its Store description, in every language, says you control it in Cat
Clusters' Map or in Maps on cluster.

## 0.19.0

The HUD map can show only while a navigation guides (`hud_map_when`
`route`, which the app sets with `{"cmd":"hud_map","when":"route"}` and the
render keeps): without a route nothing of the render is on the HUD, so BMW's
own HUD or an app's HUD theme has it, and the status says why (`hud_why`
`no_route`, `route_wait`, `route_soon`) and what was chosen
(`hud_map_when`). A route's start is said 3 s before the map comes, so an
app on the HUD steps aside first; its end keeps the map 30 s; a guiding not
known for 60 s, or no navigation link, shows the map as before. Without a
route there is no HUD card either, so no speed camera under the arrow: the
app that writes hud_extras.json shows the camera in its own HUD layout.
`always`, the map as before, stays the default.

## 0.18.0

The HUD card shows a speed camera from Cat Clusters under the turn arrow,
and alone without a route, while the phone's map is on the HUD: the
camera's limit in a red ring, the distance and, for average-speed sections
and zones, the average or the stretch left, coloured by how far over the
limit the car is. It reads /dev/shm/cat-clusters/hud_extras.json, a flat
file Cat Clusters 0.33 writes, no older than its ttl; a stale or missing
file draws nothing. The HUD card is now always 176x128 so the arrow never
blinks when a camera comes or goes; every status carries `hud_cam`.

## 0.17.0

patchd restarts CarPlay alone when an app asks (`carplay-restart`), so a
phone's map the render lost comes back without a head-unit restart, as when
waze-on-cluster restarted during a CarPlay session and the HUD reads
`stream_lost`. It is the restart an apply makes, taken only with the
owner's confirmation and refused where the app says the car is not in P,
is moving or is in a call (patchd cannot check any of these, and an app
that cannot tell says so), while CarPlay runs the patch and its next start
is armed, where patchd may restart CarPlay at all, at most once every 2
minutes and 5 times a boot (the head unit's sleep with the car switched
off does not start a new boot). Every status carries `carplay_restart`:
whether CarPlay can be restarted here, how the last restart ended, when the
next is taken and how many are left; `busy` reads `carplay-restart`
meanwhile.

`reboot` takes a change pending as the status says it, not only one with
its marker: a plan armed in memory that CarPlay does not run yet, as after
a CarPlay restart that came back without it, is activated by the head-unit
restart the status asks for.

## 0.16.10

The copy of the centre screen frames Google Maps' 3D view without a route:
`map_free` is 396,176,1280,544 now (264,118,854,362 of the 1280x480
stream), its car about 50 % across and 76 % down with the street's name
under it, clear of the Search bubble, Google's logo and the buttons; the
old 396,88,1280,544 was measured on the flat view and cut the 3D car off
at the bottom of Track's window. Its zoom goes around that car (1034,590),
as the route's goes around its own, so the car stays in the window up to
+5. A fine-tune kept with `map` or `map_free` was made for the old place,
so it is set back to 0 once, at the first start, with a log line and
`mirror_crop_rev = 3` written; a crop chosen before (`full` included) and
the fine-tune of another crop are kept. `mirror_crop_rev` is written with
the fine-tune too, so the reset never comes again.

Why the HUD has no map, in the status line: `hud_why` (`""` while it
shows; `off`, `disabled`, `no_renderer`, `refused`, `no_phone_stream`,
`stream_lost`, `no_picture`, `blank`, `frozen`, `slot_stock`,
`slot_foreign`, `under_alert`, `waiting`, `stalled`, or `shared` while
another app's layers show on the HUD too, named in `hud_others`) and
`hud_reason`, which for a lost stream says whether the render missed the
stream's start (it comes back only when the phone reconnects, as after an
install during a CarPlay session) or the decoder gave up. Each change of
the HUD's state or code is logged, with a plain `hud: the map not shown:
<why> (<reason>)` or `hud: the map shown` line; the HUD layer's first
frame on its way (`no_picture` for a moment, at the phone's first picture
and at each step of the HUD's size) only if it takes over a second.

## 0.16.9

CarPlay's patch in three views, for a test in the car: with the patch,
Google Maps puts the centre screen into its 2D route overview while the
cluster gets the map (without it the centre screen is normal and the
cluster has none), and what our cluster description does differently from
an Audi where both screens stayed in step is most likely the safe area,
then the URL the phone is asked for. `map` is the patch as before and the
default; `wide` the same with the full page's safe area (504x368 at
286,72) in place of the narrow strip; `classic` the two URL edits left
stock (the phone asked for its full cluster page, as cars ran before
0.9.11) with that safe area. patchd's apply takes `"view"`, saves it
(Patch, an install and boot recovery's re-plan keep it), plans it and
restarts CarPlay as any apply does, on trial under boot recovery, and
refuses a view that is none of the three or a change within 10 s of the
last; its status says `view` and `view_applied`, and a correct plan of
the chosen view reads as up to date (PATCH.md "Views"). Once boot
recovery turns a `wide` or `classic` plan off after failed head-unit
starts, `map` is saved again, so Patch and the install do not plan the
failing view again; a view change that fails before its plan is armed
keeps the view before. Maps on cluster released with it does not offer
them (Google Maps' own 3D setting put the centre screen right); patchd
keeps the views for a test by command.

A snapshot of the centre screen, to fit a later copy of it to the HUD: on
the app's `{"cmd":"snapshot"}` the render takes one JPEG with the head
unit's screen grabber once CarPlay's main-screen connection has been up
for 2 s (2 minutes at most; 10 s on a render without the copy of the
centre screen), its grabber never at the same time as the copy's: during
the copy, once it is due, the copy's grabber is stopped as for a planned
restart (the copy keeps its last picture), the JPEG taken, and the copy's
grabber started again (`busy` only if it has not gone in 4 s, or while
another snapshot is held for or taken; `snapshot_detail` then ends with
what the copy showed, such as `; copy route 822,284,968,412`), into
`/run/waze-on-cluster/screen.jpg` (0640, the render's own, cut to its
EOI, at most 2 MB), which Save logs takes, through patchd, as
`run-waze-on-cluster-screen.jpg`. The status line's
`snapshot` and `snapshot_detail` and probe.txt's `snapshot:` line say how
it went.

patchd's DLT marker lines include the CarPlay session's commands and the
screens CarPlay describes to the phone (`modesChanged`, `requestUI`,
`suggestUI`, `changeModes`, `updateViewArea`, `altScreen`, `uiContext`,
`displayPanels`, `showsInstruments`, with `ShowUI` and `StopUI`), and the
DLT follow of CarPlay is opened before patchd restarts CarPlay itself, so
the lines of its start and of the phone's connection are kept.

The HUD's turn arrow: with the map on the HUD, the next manoeuvre (a white
arrow, the distance in large digits) on a small black plate (clear glass
on the HUD) at a fixed place of its own, on the F Series HUD at 258,62 in
the free right part clear of BMW's speed and limit, whatever the HUD map's
size and place, while the HUD shows the phone's map, also while the
cluster shows the copy of the centre screen. Our HUD map makes the cluster
turn BMW's own HUD arrow off, so this one stands in for it. On by default
(`hud_turn_card`); `{"cmd":"turn_card","hud":"0"|"1"}` keeps the app's
choice in the turn card's state file; the status line says
`hud_turn_card` and `hud_card` (on, off, no_route, no_map).
`tools/turn_card_preview --hud` draws them.

The status line and status.json carry the navigation's next manoeuvre for
a theme's own turn sign: `turn`, `turn_exit_deg`, `turn_dist`, `turn_src`
(carplay, aa, bmw) and `turn_age_ms`, never a road name; the navigation is
read once the turn card, the HUD's arrow, a theme's window hosting the map
or the copy of the centre screen is first on, and status.json is written
every second while a manoeuvre is there, so its reader keeps it fresh.

The copy of the centre screen shows only the map by default: `mirror_crop`
`map` (the new default) is `map_route` (822,284,968,412: Google Maps' 3D
view with a route, the car at 1348,582) while CarPlay guides, else
`map_free` (396,88,1280,544), both without the dock, Google's cards and
the buttons and made for the shape of Track's window (678x288); to the
route's crop at once, back 5 s after the guiding stops, at least 10 s
between two changes (each restarts the grabber); `map_free` while the
navigation cannot be read. `map_cards` (158,12,1638,696) keeps Google's
cards. The fine-tune, `{"cmd":"mirror","zoom":"+1"|"-1"|"0"}` (-5..5, 0.9
of the rect a step, around the car for the route's crop, else its centre)
and `{"cmd":"mirror","shift":"up"|"down"|"left"|"right"|"reset"}` (-10..10
steps of 32 and 24 px), applies to whichever rect it is, held inside the
screen, its shape kept, even, kept in mirror.state.conf; a step that would
not move the picture (the screen's edge) is not taken, so the numbers say
what is seen and the first step back moves it. A state file of
an earlier release with `dock_left` (the old default), `dock_right` or
`full` moves to `map` once (`mirror_crop_rev = 2`); a crop chosen after
that is kept. The status adds `mirror_crop_now` (route, free or ""),
`mirror_rect` and `mirror_zoom`, `mirror_dx`, `mirror_dy`; the shape
warning is measured against Track's window. The presets are from photos
(within about 8 px) until a snapshot measures them.

## 0.16.8

A copy of the centre screen on the cluster (experimental, off until Maps on
cluster turns it on): while CarPlay is on the centre screen, a cluster
theme's map window (Cat Clusters' Track, or any app hosting the map) shows
the centre screen itself, the phone's navigation app with its cards,
instead of the phone's cluster map. The render runs the head unit's screen
grabber for it only while the copy is wanted, and decodes its stream
beside the phone's, which keeps decoding, so the phone's map is back at
once when CarPlay leaves the screen or anything of the copy fails. The
stock cluster without a theme and the HUD keep the phone's map. CarPlay on
the screen is told by its main-screen connection (6030), which is logged
whenever it changes; that it ends when the iDrive takes the screen back is
not verified on the F40 yet, so a 15-minute test copies the screen without
it. The crop (CarPlay's dock on
the left or right, or the whole screen) and 5, 10 or 15 frames a second
can be chosen. A render that stops during a copy keeps the copy off until
it is chosen again. The status line has the copy's fields (`source`,
`mirror`, `mirror_state`, `mirror_why` and the others in `src/control.h`),
probe.txt a `--- mirror` section. The render's service may use 384 MB and
192 tasks (256 MB and 128 before). Each decoder keeps its own fallback when
the GPU copy fails, and every log line of a decoder, its FIFO and its stream
says whose it is.

A still screen is no failure of the grabber, nor is its first change, and
a session that worked breaks the count of failures in a row. Nothing of
the copy ever reaches the HUD or stands in for the phone's map, also when
the copy ends with no picture of the phone's at hand; with
`hosted_vpp_scale` the phone's VPP-made part is kept for its return. A
theme's rebuild does not take the copy off the cluster (it waits up to 8 s
for the window, still `showing`). A new crop or rate keeps the copy in the
window with its last picture until the new one. A window of another shape
than the copy's (more than 5 % off) gets it at its own shape, centred.
probe.txt's copy lines start with `mirror ` (the phone's `rtp:` and
`counters:` stay the phone's for the log sampler), with the grabber's and
the render's share of a core; the copy's minute line is written only when
there is something to say.

## 0.16.7

On the F Series HUD (cluster-render's 480x240 in slot 0x373) the HUD map
can be up to 100 % of the HUD's width, 480x212, its roads and labels 18 %
larger than at 85 %; its edges can then go past what the windshield shows.
Every other HUD, the 800x480 one included, keeps 85 % as the widest: a
larger size is saved as asked and shown as 85 % there, and the status line's
`hud_max_pct` says which. At 100 % there is no room sideways: the map stays
centred across, the place asked is kept for a narrower size. The status line
also says the size and place as asked (`hud_width_asked`, `hud_x_asked`,
`hud_y_asked`), which the HUD may hold the map to less of. Maps on cluster
released with it offers the larger sizes.

## 0.16.6

The kit carries the MPL-2.0 text of the cluster-render client built into it and SOURCE.md, where its source is: this fork, DrStranger/idrive7-cluster.

## 0.16.5

Save logs shows whether CarPlay's or Android Auto's audio glitches come with
the cluster map's stream, the car's Wi-Fi or the head unit's CPU:

- `samples.log`: once a second, for the last hour or so, the cluster
  stream's bytes, packets, frames, largest frame, queue wait and losses,
  the map's pictures and cluster-render's upload, each P2P interface's and
  wlan1's traffic and errors, and the CPU time and run-queue wait of
  carplay's, aapd's, the AVB stream handler's, the ALSA routing adapter's
  and the tool's own threads, with which interface CarPlay and Android Auto
  use, the Wi-Fi band, the map's state and every process restart. It is
  kept in RAM only, never on the eMMC.
- `patchd-logs.json` (`audio`): CarPlay's and Android Auto's own lines
  about audio glitches, underruns, lost and late packets and
  retransmissions, with their times.

The head unit's log daemon (DLT) takes a reader only while its tracing is
on, so while a wireless CarPlay or Android Auto session runs the patch
service keeps tracing on and raises only that app's Cinemo log contexts to
INFO; every other app logs as it does. Both go back 25 s after the session
ends. **Start capture** works as it does, also during a session.

## 0.16.4

On iDrive 7, Android Auto's connection to the phone lets its receive
buffer grow with the traffic, so the main and cluster map video and the
audio keep up while the map pans. It takes effect the next time Android
Auto starts.

## 0.16.3

The shutdown checks for CarPlay and Android Auto run together and wait up to half a second for service status. A slow check leaves the other service’s recovery record intact.

## 0.16.2

CarPlay and Android Auto ask the phone to send the cluster map at most 30
frames a second, the most the cluster shows, instead of up to 60, to save
Wi-Fi the phone's audio goes over. Like any change of the patch, it takes
effect when CarPlay or Android Auto next starts. A build where it does not
apply gets the rest of the patch without it.

For the Store's anonymous usage statistics, the tool keeps the patch state
of the CarPlay and Android Auto builds it reads in memory (not on the
eMMC): each build's version, a short fingerprint, whether it can be
patched, and which edits it takes, with why for each one it does not;
for Android Auto also what the patch does to its aapd.conf. It is read
shortly after each head-unit start, so every start reports, whether or
not the app is opened.

## 0.16.1

Reading CarPlay's guidance for the turn card cannot crash CarPlay. On a
CarPlay build where it does not find what it expects, CarPlay runs as it
ships and the turn card shows the navigation's route box.

## 0.16.0

The turn card shows the phone's own next manoeuvre, from CarPlay's and
Android Auto's guidance as carplay and aapd receive it, whatever the
cluster's central display area is set to (Off and Assisted Driving View
included). The patch in memory passes it on to the tool. While the
navigation names no phone as guiding, or that phone's guidance doesn't
come, the card falls back to the navigation's route box, and only then does
the status line name the setting that keeps the card empty.

## 0.15.3

While the turn card is on, its map shows on the cluster and the navigation
guides, the status line names the cluster setting that keeps the card
without manoeuvres: the central display area set to Off or Assisted Driving
View (`"turn_card_blocked":"off"` or `"assisted_driving_view"`).

## 0.15.2

The turn card writes road names in Korean, Japanese, Chinese (Simplified and Traditional), Hebrew, Arabic, Persian, Thai, Georgian and Armenian where it showed question marks: Arabic joined, Hebrew and Arabic right to left. Each script's letters are read from its own file the first time a road name needs them. Their fonts' licence (SIL Open Font License 1.1) is installed with the tool.

## 0.15.1

With the map on both the cluster and the HUD, the moving HUD map goes as packed blocks while the upload to the cluster is short, so the cluster map keeps more of its frame rate: at 2500 KB/s about 7 frames a second instead of about 5, with the HUD at its 10. The HUD alone still goes exact.

## 0.15.0

A turn card shows the next manoeuvre, the arrival time and the time left
over the cluster map while the BMW navigation guides, CarPlay's guidance
included: a turn, a fork, a roundabout's exit or the destination, with the
distance and the road. It is at the top of the map unless the app's Turn
card says Below the arrow or Off; until a place is chosen there, Android
Auto's map, which draws its own turn card, gets none. The card never keeps
the cluster's map slot by itself: it shows only while the map's video does.
The arrival time shows only where it agrees with the car's clock plus the
time left, or as that sum where the phone's is a time zone off; otherwise
the card has none. Its font's licence (Apache-2.0) is installed with the
tool.

Apple Maps, Google Maps, Waze and Yandex Maps put the car's arrow in the
middle of the cluster map: CarPlay's patch gives the phone a narrow safe
area down the middle of the map (8x368 at 534,72) and asks it for the map
alone, without its own turn card or arrival time. On a carplay build where
the patch cannot ask for the map alone, the safe area is 504x368 at 286,72.
An update plans the patch with the safe area for its build; one set with
`--safe` is kept.

## 0.14.33

`kombi-net.txt` is collected when you press Save logs; like the rest of the archive it is gathered in RAM and reaches the head unit's flash only inside the saved archive.
The log file on the head unit's flash takes at most 512 bytes a second (64 KB in reserve), so no run of repeated lines can wear it; the journal still gets every line.

## 0.14.32

Save logs adds `kombi-net.txt`: the head unit's link to the cluster as it was when the Logs page opened (a ping of the cluster, the IPsec associations and counters, the sockets to it and vsomeipd's lines about its services), so a report of the map going with "display service not available" shows whether the cluster still answers.

## 0.14.31

On the F Series HUD (480x240, seen on a Z4 G29 and a 1 Series F40), the HUD map's Standard size is 57 % of the HUD's width, centred with room around it: not cut off at the edges, Position moves it in every direction and Size makes it larger and smaller.

## 0.14.30

Boot recovery's watcher and the journal keeper, which run all the time, are native (Rust): each needs a few MB of memory where it needed about 50, less CPU, and keeps the same files. So are the boot checks that run before CarPlay and Android Auto start, which take milliseconds instead of starting Node.

## 0.14.29

The cluster coding is read as the head unit's own software publishes it, not from a fixed place in the coding data, so cars whose coding data is laid out differently (older software, other coding versions) are recognised as the cluster they are coded with. Save logs names the cluster the same way.

On head-unit software without vsomeip 3 (2019 software), Maps on cluster says Not supported on this head unit and patches nothing.

## 0.14.28

Android Auto started again after a crash keeps touch and iDrive controller input.

## 0.14.27

A patch stays on through normal drives and the Store's restarts: a start in which CarPlay or Android Auto ran its patch healthy for a minute counts as a good start, with or without a shutdown record and whatever the head unit's clock read, unless a crash restarted the head unit, and a restart the Store asks for never counts. Boot recovery turns a patch off after five failed starts (three for a patch not yet proven on the car), and at CarPlay's second crash it sees in one start (the first for a patch not yet proven). Restart loops are caught: crashes, restart records, and starts that reset before the patch ran a healthy minute.

## 0.14.26

The HUD map fits the F Series HUD (480x240) once the cluster renderer finds it: the map is placed again for the HUD size the renderer reports when it reconnects.

## 0.14.25

When the car's clock is behind the time the deploy tool last wrote the head unit's restart list (the clock was set back, or reset by a battery disconnect), CarPlay starts again after something other than the tool killed it (such as running out of memory), and Android Auto after it ends, instead of staying off until the next start.

## 0.14.24

On cold starts where the head unit's wall clock is set a few seconds into boot, boot recovery waits briefly for the clock before counting the previous start and arming the patch, so normal parked stops with no shutdown record stay recognised and do not remove a working CarPlay or Android Auto patch.

## 0.14.23

The cluster and HUD map flush late paced frames and idle frames on time on iDrive 7 instead of waiting for the next packet to arrive.

## 0.14.22

Maps on the cluster and HUD use less CPU, memory, and flash wear while streaming and idling, with faster HUD and hosted-map scaling, smaller installed binaries, and fixes for mismatched-size frames, hosted-map scaling warnings, and Save logs memory spikes.

## 0.14.21

The cluster and HUD map update with lower latency and less CPU and flash wear, and installing or updating patches runs faster and handles clock jumps more reliably.

## 0.14.20

Android Auto reads the copy of aapd.conf with the cluster geometry in
place of `/etc/aapd.conf` without a change to aapd's code, so an aapd
build whose path to that file looks different is no longer refused.
Android Auto is refused only where a part the map needs is not found;
an aapd build whose place to ask for the map again on reconnect is in a
form the patch does not know is patched without it. A downgrade to an
earlier release leaves Android Auto as it ships until that release plans
its own patch.

## 0.14.19

A car whose cluster coding cannot be read is patched as a car coded 7,
on trial. A car coded otherwise is not patched and its Status says why:
on a cluster coded 9 or 10 CarPlay and Android Auto show the map
themselves (`Built in`; an earlier patch of ours goes back so theirs
takes over), a car coded 0 has no cluster display, and on any other
cluster the map's slot, made for the one coded 7, does not fit. A patch
made for another coding than the car now reads is planned again at the
next head-unit start, and on such a car it goes. After a car software
update replaces CarPlay or aapd, they run as they ship until the next
install or Patch, which drops an earlier release's backup of the
replaced build and patches the new one.

Android Auto is patched on aapd builds without the place where the map
is asked for as the phone sets the cluster display up. There, the map
does not come back after the phone reconnects until a route starts it.

## 0.14.18

On a car not coded for the CarPlay cluster map, a map patch that CarPlay's
Patch button applied with a release before 0.11.0 stays on after updating;
it showed `Not supported on this car` until Patch was pressed again.

A patch stays on when the head unit goes off with no shutdown record (a
power cut, or a switch-off whose record was lost) and stays off 3 minutes
or more, also after a short drive; a patch that keeps the head unit
restarting is still removed. Save logs includes a log of how
each head-unit start was counted, kept across restarts.

## 0.14.17

While the map is not seen (the cluster showing other content in its
slot or the slot locked, the HUD giving way to BMW's lists, or the app
hosting it hiding it, also a cluster theme on a page without the map),
the head unit makes one map picture a second instead of one for every
frame and sends none, and the HUD map is not scaled. The phone's stream is
still decoded, so the map is back with its newest picture the moment it
is seen again; with the cluster-render released with it, that picture is
the first one the cluster draws.

## 0.14.16

A map setting the app saves for one driver profile goes into that
profile's settings only; one made for another driver than the one in use
is not saved. While any driver has own settings, a map setting from an
earlier Maps on cluster is not saved either: update the app. Settings
saved by earlier versions stay as they are.

## 0.14.15

The map service runs in the head unit's slice for standard services, level
with the HMI.

## 0.14.14

Android Auto: Patch, Remove patch, Zoom and the turn card take effect at
the next head-unit start (**Restart head unit**), so Android Auto's
touchscreen and iDrive controller keep working after them. Several can be
changed before that restart; changing one back to what already runs leaves
nothing waiting.

## 0.14.13

The patch and recovery services run in the head unit's slice for standard
services, and the journal keeper in its slice for background work, so none
of them takes CPU time ahead of the HMI.

## 0.14.12

The tests build with the cluster renderer's iDrive 7 log-level handling
left out, as the map feed test does not use it. Nothing changes on the car.

## 0.14.11

The map's frames go to the cluster renderer through shared memory where
the renderer takes them, which takes less CPU for each frame. The receive
and decode threads wait without waking while no stream comes.

## 0.14.10

The tests run at once: `make test` takes about a minute and a half instead
of about 18, with the same checks. Nothing changes on the car.

## 0.14.9

Building from source retries a failed package download and shows its
error.

## 0.14.8

The tests remove their temporary files and stop the processes they start
however a run ends, also when it fails or is interrupted.

## 0.14.7

CarPlay's cluster map works on cars where removing or updating
another CarPlay safe-area tool left `Changed by another tool`; restart the
head unit after updating.

## 0.14.6

Uses about 10 MB less of the head unit's memory: the diagnostic DLT
capture now runs inside the patch service instead of a service of its own.
Boot recovery and the journal keeper stay separate.

## 0.14.5

A cluster theme app that draws with layers only can show the map inside its
theme, under its frame and readouts, with a cluster-render release after 0.8.1. The
map goes back to its own place when the theme hides, ends it or exits.
The map's layer says it is the hosted map, so the theme's frame stays over
it. A host whose place the map cannot be drawn in leaves the map in its
own place. Nothing else changes.

## 0.14.4

The rollback and Android Auto tests pass when run side by side or on a busy
machine, and the rollback test also checks this version as the release it
becomes.

## 0.14.3

The patch checks the places it edits, not the whole file: a carplay or
aapd of a known version whose file differs only elsewhere, as on another
firmware image, gets the cluster map like any other. Save logs shows which
part of such a file differs.
A patch you removed with Remove patch stays removed after a car software
update too, until you press Patch. A version whose patch fails its own
check is not tried again at each head-unit start.

## 0.14.2

Installing or updating turns the CarPlay and Android Auto map patches on
by itself for every car software version it can check, with no Patch press
and no more `Untested version`; a version new to your car is removed again
by itself if the head unit then fails to start. A patch you removed stays
removed.

## 0.14.1

The Wi-Fi band test waits for each sample to finish, so it passes on a
busy machine too.

## 0.14.0

Android Auto: the cluster map starts at every connection, also after you
leave the car and get back in, without a route planned.

## 0.13.0

Android Auto's cluster map patch is applied in aapd's memory each time it
starts, as CarPlay's is: `/usr/bin/aapd` and `/etc/aapd.conf` stay as they
ship. Updating from an earlier version puts the original files back and
keeps the map, your zoom and turn-card settings included.

## 0.12.1

The rollback tests treat 0.11.0 and later as releases that patch CarPlay in
memory.
A map shown inside another app's scene on the cluster appears as soon as
its picture is ready, including when that app shows it again while the map
is still.

## 0.12.0

While another app's content on the cluster asks for upload bandwidth
(cluster-render's `others_fps`), the map runs at the lower frame rate it
asks for and makes no more pictures than that, and goes back to its own
rate when that app hides its content or exits.

## 0.11.0

CarPlay's cluster map patch is applied in CarPlay's memory each time it
starts, and `/usr/bin/carplay` stays as it ships: no write of the system
partition to patch, remove or recover it. Updating from an earlier version
puts the original file back and keeps the map, with at most one head-unit
restart; where CarPlay already runs the earlier patch, none.

## 0.10.12

The diagnostic journal is kept in memory and written to storage only around
failures and at shutdown, which greatly reduces writes to the head unit's
storage.

