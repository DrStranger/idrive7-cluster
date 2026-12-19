# Maps on cluster

Shows your phone's navigation map on the instrument cluster of a BMW with
iDrive 7. It can also show it on the head-up display (experimental).

- **CarPlay:** Waze, Apple Maps, Google Maps or Yandex Maps.
- **Android Auto:** Google Maps.

Whether your car and its software are supported can differ for CarPlay and
Android Auto. The first line of the app's page says how the map is doing;
**More** has a **Status** for each.

The map's settings are in **Cat Clusters** › **Map** (Cat Clusters, the
cluster themes and HUD app, from the `DrStranger/idrive7-apps` source).
This app's page says how the map is doing and points there; **More** has
Android Auto, each driver's own settings, the logs, and the same map
settings for a car without Cat Clusters.

![The map on the cluster](../../docs/hud/cluster-map.jpg)

## Install

1. In the [mgu Store](https://github.com/robertnisipeanu/mgu-store), install
   **Maps on cluster** from the `robertnisipeanu/idrive-apps` source (add the
   source if your Store doesn't list it). The Store installs everything it
   needs with it.
2. Restart the head unit when the Store asks.
3. In the car's settings, set **Instrument cluster > Central display area**
   to **Map view**.
4. Connect your phone and start navigation.

## What happens automatically

- Installing the app turns the map on for CarPlay and for Android Auto,
  each where your car supports it. You don't need to press anything.
- If the page's first line isn't `Cluster map: Working` while your phone
  shows a route, see [If the map doesn't show](#if-the-map-doesnt-show).
- Updates keep it on.
- The map shows whenever your phone sends it. The app doesn't need to be
  open.

### Do I need to press Patch or Remove patch?

No. Leave them alone unless something is wrong.

- **Patch** shows on the main page only when CarPlay needs it (`Cluster
  map: Not connected to CarPlay — press Patch`): its Status is `Not
  patched`, `Removed`, `Update needed`, `Removed — head unit kept
  restarting` or `Failed — press Patch to try again`. Android Auto's is
  under **More** › **Android Auto: show**, for the same Statuses and
  `Removed — Android Auto crashed`. For any other Status, see
  [If the map doesn't show](#if-the-map-doesnt-show).
- **Remove patch** (under **More**) turns the map off for that phone type.
  Use it only if you want the map off, or to troubleshoot. It takes a
  second press within 5 seconds: the first only changes it to `Press
  again — the map turns off`. It stays off, also after updates, until you
  press **Patch**.
- CarPlay and Android Auto are separate. If you only use CarPlay, leave
  Android Auto's buttons alone, and the other way round. Neither one
  affects the other.

![CarPlay's section: Status: Patched](docs/main-carplay.png)

## Settings

The app is in the head unit's display language.

**The main page**

It only shows how the map is doing and where its settings are, and does not
hold the map service's control connection, which takes one app at a time:
Cat Clusters' **Map** controls the map while this page is open. Only when
the driver changes to one whose map settings differ does the app take the
connection for about a second, to move the map to them, as it does while
the app is closed.

- **Cluster map:** how the map is doing, in a few words: `Working`,
  `Working on the HUD`, `Working inside the Cat Clusters theme`, `Not
  connected to CarPlay — press Patch`, `Restart iDrive to finish`,
  `Turned off in Show on` and the others in
  [If the map doesn't show](#if-the-map-doesnt-show); with the copy of the
  centre screen, `Copy of the centre screen` or why the phone's map shows
  instead (see [Copy of the centre screen](#copy-of-the-centre-screen-experimental)).
  With **Show on** set to **Cluster and HUD (experimental)**, while the
  cluster map works and the HUD map doesn't show, the line ends with why, in
  short: `Cluster map: Working inside the Cat Clusters theme · HUD: Taken by
  BMW` (where the whole line would not fit, `Working` takes the cluster's
  words' place; not during the copy's test, whose line keeps its minutes).
  With **Show on** set to **HUD (experimental)** alone, the line says why the
  HUD map doesn't show where that says more, as `HUD map` under **More**
  does: `Cluster map: HUD taken by BMW`. With a waze-on-cluster that says it.
- **Map settings: Cat Clusters › Map:** where to set where the map shows,
  the HUD map, the copy of the centre screen and the rest.
- **Patch:** only when CarPlay needs it (see
  [above](#do-i-need-to-press-patch-or-remove-patch)).
- **Restart head unit:** only when a change needs a restart (see below).
- **More: Android Auto, drivers, logs:** everything else.

**More**

The More page takes the map service's control connection while it is
open, and after you go back until a change made just before is saved (a
few seconds): Cat Clusters' **Map** can't control the map meanwhile.

- **Show on:** where the map shows: **Cluster** (the default), **HUD
  (experimental)**, **Cluster and HUD (experimental)** or **Off**. The
  change is immediate. **Off** shows BMW's own content on both.
- **On the cluster:** **Phone's map** (the default) or **Copy of the CarPlay
  screen** (see [Copy of the centre screen](#copy-of-the-centre-screen-experimental)).
  Shown while **Show on** includes the cluster, with a waze-on-cluster that
  has the copy.
- **Hide BMW's turn box:** ticked (the default), BMW's turn-by-turn box on
  the cluster is hidden while the map shows.
- **Own settings for this driver:** ticked, the current driver profile
  keeps its own Show on, HUD size and HUD position.
  Show on and the HUD settings are greyed for a moment while the page loads
  the current driver's settings. Once any driver has own settings, they are
  also greyed for a moment after a driver change and while this checkbox's
  change is saved, and if the driver profile can't be read, they stay
  greyed and the page says `Driver profile can't be read`.
- **Turn card:** the next manoeuvre (arrow, distance, road), the arrival
  time and the time left drawn over the cluster map during a route: **At the top** (the
  default), **Below the arrow** or **Off**. With CarPlay, your phone draws no
  turn card or arrival time of its own on the cluster map. Android Auto draws
  its own, so ours shows over it only once you choose a place.
- **Show an example:** an example turn card on the cluster for 10 seconds,
  to see where it sits.
- While the turn card is on and the navigation guides with the map on the
  cluster, the cluster's central display area set to Off or Assisted
  Driving View leaves the card without manoeuvres; a line under these then
  says what to set: `Instrument cluster › Central display area: Map view or
  Route preview`. While a Cat Clusters theme shows the map, there is no
  turn card: these rows are greyed and the line says so.

**Screen copy (experimental)**, shown with a waze-on-cluster that has the
copy (see [Copy of the centre screen](#copy-of-the-centre-screen-experimental))

- **Screen copy:** what the copy is doing, and why not.
- **Crop:** what of the centre screen the copy shows: **Map only (auto)**
  (the default: the map alone, without CarPlay's dock or Google Maps' cards
  and buttons; while CarPlay guides, the route ahead of the car, otherwise
  the map around it, and the row says which: `with a route` or `without a
  route`), **Map with Google's cards** (the map with the turn and arrival
  cards, without the dock and buttons) or **Whole screen**; **Custom** for a
  crop set another way (a press takes it back to the first). Each press
  takes the next one; the copy's picture stands still for a second or two
  meanwhile. A copy that showed the whole screen or cut CarPlay's dock off
  before moves to **Map only (auto)** once. With a waze-on-cluster released
  before this the choices are **CarPlay, panel on the left** (CarPlay's dock
  on the left and Google Maps' buttons on the right cut off), **CarPlay,
  panel on the right** and **Whole screen**.
- **Scale: N, shift: …** and **Larger / Smaller / Higher / Lower / Reset**
  (while the copy is chosen, with a waze-on-cluster that has them): fine-tune
  what the crop shows, a step a press: **Larger** shows the map bigger (less
  of it; around the car with a route), **Smaller** shows more of it,
  **Higher** and **Lower** move it; a button greys at its end (5 steps of
  scale, 10 of shift each way). **Reset** takes both back. The map service
  keeps them for every crop; the copy's picture stands still for a second
  or two at each press.
- **Frame rate:** 5, 10 (the default) or 15 frames/s, each press the next.
  Lower it if iDrive's menus stutter while the copy runs.
- **Test without CarPlay (15 min):** the copy whatever the centre screen
  shows, for 15 minutes; to check the copy and its crop when it does not
  start with CarPlay. While it runs the button reads `Stop the test (N min
  left)` and **On the cluster** is greyed. It is never saved, and ends
  when the map service restarts.

**HUD (experimental)**, shown only while **Show on** includes the HUD

- **HUD map:** what the HUD map is doing, and why it doesn't show (see
  [If the map doesn't show](#if-the-map-doesnt-show)), with a waze-on-cluster
  that says it.
- **Keep HUD map over BMW's pop-ups:** unticked (the default), the map steps
  aside while BMW's pop-ups and lists show on the HUD (calls, Traffic
  Camera Information, the media source list). Ticked, it
  stays.
- **Turn arrow on the HUD:** ticked (the default), the next turn (an arrow,
  the roundabout exit, the distance) shows at the top right of the HUD map,
  clear of BMW's speed and speed limit sign, while the HUD shows the phone's
  map and the route has a turn ahead: BMW's own HUD arrow is off while the
  map holds the HUD. The row under it says `HUD arrow: Shown`, `Turned
  off`, `No route` or `No map on the HUD`. With a waze-on-cluster that has
  it.
- **Size:** how wide the map is on the HUD, 30 % to 100 % of its width on
  the F Series HUD (480x240; at 100 % the map's edges go past what the
  windshield shows, BMW's own gear, speed limit sign and speed sit over its
  left part, and it cannot move sideways: Move left and Move right are greyed,
  the side place set at a narrower size is kept for it). On the 800x480 HUD 85 % is the widest (wider
  is cut off at its edges): the slider goes back to it and the line reads
  `Size: 85 % (widest)`. With a waze-on-cluster released before this it
  stops at 85 % on every HUD.
- **Move left / Move right / Move up / Move down** and **Centre:** where the
  map sits on the HUD.

**CarPlay** and **Android Auto** (Android Auto's rows under **Android Auto:
show**; none where Android Auto is not supported or built in, unless a
patch from before is left for **Remove patch**)

- **Status:** whether the map is on for that phone type.
- **Patch** and **Remove patch**, each shown only when it can act: see
  [above](#do-i-need-to-press-patch-or-remove-patch).
- **CarPlay Wi-Fi** (CarPlay only): the Wi-Fi band your iPhone uses.
- **Zoom out / Zoom in** (Android Auto only): out shows more map, in shows
  bigger text.
- **Hide phone's turn card** (Android Auto only): hides Google Maps' own
  turn card at the top of the map.

**For checks**

- **Details:** what the map service says, word for word (frame rate and
  all), for a report.
- **Copy:** what the map service says about the copy of the centre screen,
  word for word (CarPlay's screen connection, the screen grabber), over up
  to three rows so that all of it fits in a photo; with a waze-on-cluster
  that has the copy.
- **Snapshot of the centre screen:** one picture of the centre screen,
  taken once CarPlay has been on it for 2 seconds (open CarPlay there within
  2 minutes); **Save logs** takes it into the file. It holds everything on
  the screen. The line under it says how it went: `Snapshot: Ready, goes
  into the logs`, `Not taken: …` with the map service's words, or `Busy, try
  again later` while another one is taken. While the copy of the centre
  screen runs it is taken too: the copy pauses for a moment, and the line
  ends with what the copy shows (`route` or `free`). With a waze-on-cluster
  that has it.
- **Logs:** opens the Logs page (see below).

**Restart head unit** shows, on the main page and under CarPlay in More,
when a change needs a restart. Press it to apply the change. Android
Auto's changes all wait for it: set what you want first, then restart
once.

## If the map doesn't show

On the main page:

| If you see | Do this |
|---|---|
| `Cluster map: Not connected to CarPlay — press Patch` | Press **Patch**. |
| `Cluster map: Restart iDrive to finish` | Press **Restart head unit**, or restart the head unit yourself. |
| `Cluster map: Connects after a restart` | Restart the head unit. |
| `Cluster map: Turned off in Show on` | Set **Show on** to **Cluster**: in Cat Clusters › **Map**, or under **More**. |
| `Cluster map: Waiting for the map — open it in CarPlay` | Connect your phone and start navigation. |
| `Cluster map: Picture frozen — reconnect the phone` | Unplug your phone, or turn its Wi-Fi off and on. |
| `Cluster map: Phone's map lost — reconnect the phone` (or `Reconnect the phone` where that would not fit) | Unplug your phone, or switch the car off and on. The map service restarted while CarPlay was on (an update does that): the phone sends the start of its map only when it connects. While this app is on the centre screen, the cluster shows the phone's map even with the copy chosen, so this line shows then too. |
| `Cluster map: Waiting for iDrive to start` | Wait a minute after the head unit starts. |
| `Cluster map: No link to Cluster renderer — update it in the Store` | Update **Cluster renderer** and **Maps on cluster** in the Store. |
| `Cluster map: Not supported in this car` or `Built into this car` | See the Status under **More** below. |
| `Cluster map: Something is wrong — see More › Logs` | Check the Status under **More** below, then [report it](#logs-and-reporting-a-problem). With **Show on** set to **HUD (experimental)** alone, the app can't tell a missing link to Cluster renderer from other HUD errors: update **Cluster renderer** and **Maps on cluster** in the Store first. |
| `Cluster map: … · HUD: …` | The cluster map works, the HUD map doesn't: see `HUD map` under **More** below. |

Under **More**:

| If you see | Do this |
|---|---|
| `Status: Not patched` | Press **Patch**. |
| `Status: Update needed` | Press **Patch**. It also reads so after a test build's CarPlay view (wide, or as in older versions) was chosen: Patch puts the map's view back. |
| `Status: Patched after restart` or `Removed after restart` | Restart the head unit. If **Restart head unit** shows on the app's page, press it. |
| `Status: Removed — head unit kept restarting` | The patch was removed because the head unit kept restarting. Press **Patch** to try again. If it happens again, [report it](#logs-and-reporting-a-problem). |
| `Status: Removed — Android Auto crashed` | The patch was removed because Android Auto crashed with it. Press **Patch** to try again. If it happens again, [report it](#logs-and-reporting-a-problem). |
| `Status: Removed` | You removed the patch. Press **Patch** to apply it again. |
| `Status: Not supported on this head unit` | Your head unit doesn't support the map. |
| `Status: Not supported — no cluster display` | Your car is coded without a cluster display. |
| `Status: Built in` | Your car's cluster shows the CarPlay or Android Auto map by itself. Nothing to patch. |
| `Status: Not supported — this cluster` | The map is made for another cluster than your car's. |
| `Status: Not supported — this CarPlay version` or `this Android Auto version` | The map can't be added to your car's version of CarPlay or Android Auto. A car software update may change that. [Report it](#logs-and-reporting-a-problem) with your logs. |
| `Status: Unavailable` | If it stays once the head unit has fully started, [report it](#logs-and-reporting-a-problem). |
| `Status: Failed — press Patch to try again` | Press **Patch**. If it fails again, [report it](#logs-and-reporting-a-problem). |
| `Status: Failed`, `Partly patched` or `Changed by another tool` | [Report it](#logs-and-reporting-a-problem). |
| `Details: Off` | Check **Show on**: **Off** and **HUD (experimental)** keep the map off the cluster. Check that CarPlay's or Android Auto's Status is `Patched`. |
| `Details: Waiting for the phone` | Connect your phone. |
| `Details: Waiting for the phone's map` | Start navigation on your phone. |
| `Details: Frozen` or `Stream lost` | Reconnect your phone: unplug it, or turn its Wi-Fi off and on. This can happen after you change the cluster's Central display area. |
| The map never shows on the cluster | Set **Instrument cluster > Central display area** to **Map view**. With Route preview or Assisted Driving View the cluster's own content takes the centre. |
| `Details: Error` or `Unavailable` | [Report it](#logs-and-reporting-a-problem). |
| `HUD map: Disabled after errors` | Update **Cluster renderer** in the Store. The cluster map keeps working. |
| `HUD map: Phone's map lost — reconnect the phone` | Unplug your phone, or switch the car off and on. The map service restarted while CarPlay was on (an update does that): the phone sends the start of its map only when it connects. |
| `HUD map: The phone sends no cluster map` | Check that the phone is connected and CarPlay's Status is `Patched`. |
| `HUD map: Waiting for the first frame` | Wait a few seconds. |
| `HUD map: The phone sends a blank map` or `The phone stopped sending frames` | Open the map in CarPlay. If it stays, reconnect the phone. |
| `HUD map: HUD taken by BMW` | BMW's own picture (its route, a list) holds the HUD. The map comes back when it goes. |
| `HUD map: HUD taken by another app` | Close the other app that shows on the HUD. |
| `HUD map: A HUD test runs over it` | Cat Clusters' HUD experiment runs: stop it. |
| `HUD map: A Cat Clusters HUD theme draws over it` | The map shows, and a Cat Clusters HUD theme or calibration draws on the HUD too: its dark parts are clear on the glass. Turn Cat Clusters' HUD off for the map alone. |
| `HUD map: No link to Cluster renderer`, `Refused by Cluster renderer` or `Waiting for its turn` | Update **Cluster renderer** and **Maps on cluster** in the Store. If it stays, [report it](#logs-and-reporting-a-problem). |
| CarPlay audio cuts out and `CarPlay Wi-Fi: 2.4 GHz` | On your iPhone, turn Wi-Fi off and on. |

## Copy of the centre screen (experimental)

Instead of the phone's map, the cluster can show a copy of the head unit's
centre screen while CarPlay is on it: the map as your navigation app draws
it there, with its own cards, whatever the app. It is off until you choose
it: in Cat Clusters › **Map**, or under **More** here, **On the cluster** ›
**Copy of the CarPlay screen**; the map service keeps the choice.

- The copy shows only in the map window of a Cat Clusters theme. On the
  standard cluster and on the HUD the phone's map shows, as before.
- When CarPlay leaves the centre screen (MENU, BMW's own screens), the
  phone's map is back on the cluster at once; when it comes back, so does
  the copy, after about a second. BMW's menu may flash in the window for a
  moment after MENU.
- The copy is what **Crop** takes of the centre screen while CarPlay is on
  it: pop-ups, calls and CarPlay screens other than the map too. **Map only
  (auto)**, the default, leaves out CarPlay's dock and Google Maps' cards
  and buttons where they sit in Google Maps' 3D view.
- Needs a waze-on-cluster that has the copy; with an older one none of its
  rows show.

On the main page, while the copy is chosen (while the phone's map is
frozen, missing or wrong, or a Cat Clusters theme hides its map window, the
line is the one it would be without the copy: see
[If the map doesn't show](#if-the-map-doesnt-show)):

| If you see | It means |
|---|---|
| `Cluster map: Copy of the centre screen` | The copy is on the cluster. |
| `Cluster map: Copy of the centre screen (test, N min left)` | The test (**More**) is on. |
| `Cluster map: Phone's map — CarPlay is not on the screen` | CarPlay is not on the centre screen. Open CarPlay. |
| `Cluster map: Phone's map — can't tell what is on the screen` | The map service can't see what the centre screen shows, so it keeps the phone's map. [Report it](#logs-and-reporting-a-problem) with a photo of **More**. |
| `Cluster map: Phone's map — the copy is starting…` | Wait a few seconds. |
| `Cluster map: Phone's map — the copy shows only in Cat Clusters` | Show the map in a Cat Clusters theme. |
| `Cluster map: Phone's map — the copy is not working, see More` | See **Screen copy** under **More**. |

Under **More**, **Screen copy:**

| If you see | Do this |
|---|---|
| `Off` | Choose **Copy of the CarPlay screen** under **On the cluster**. |
| `Waiting for CarPlay on the screen` | Open CarPlay. If CarPlay is on the centre screen and it stays, press **Test without CarPlay (15 min)**: if the copy then shows, the map service does not see CarPlay on the screen; [report it](#logs-and-reporting-a-problem) with a photo of the **Copy** line. |
| `Can't tell what is on the screen` | As above. |
| `Only in the Cat Clusters map window` | Show the map in a Cat Clusters theme. |
| `Cluster map turned off` | Set **Show on** to include the cluster. |
| `Starting…`, `Running, N fps` | The copy starts, or runs. |
| `Stopped: … — retry in N s` | The copy stopped and starts again by itself. |
| `Not working: too many failures` | It stopped too often; it tries again after 10 minutes or when you choose the copy again. |
| `Not working: map service restarted — choose the copy again` | The map service restarted while the copy ran. Choose **Copy of the CarPlay screen** again (under **More**, or in Cat Clusters › **Map**). If it happens again, choose **Phone's map** and [report it](#logs-and-reporting-a-problem). |
| `Not working: no screen grabber`, `no access to the screen` | The copy does not work on this head unit. [Report it](#logs-and-reporting-a-problem). |
| Any other `Stopped:` or `Not working:` | [Report it](#logs-and-reporting-a-problem) with a photo of **Screen copy** and **Copy**, then **Save logs**. |

## Logs and reporting a problem

1. Open **More**, then **Logs**, on the app's page.
2. Press **Save logs**.
3. Turn on the car's Wi-Fi hotspot and connect your phone to it.
4. Scan the QR code on the Logs page, or open the **Address** it shows, and
   download the newest file.
5. Open an issue at
   [github.com/robertnisipeanu/idrive-apps/issues](https://github.com/robertnisipeanu/idrive-apps/issues):
   say what you saw, what you expected, your car model, and attach the file.

The file holds the map's logs and the head unit's recent messages. Your
car's VIN, network and device names and addresses are removed from it.

If you are asked for a capture: press **Start capture**, reconnect your
phone, wait until the problem shows, then press **Save logs**. The capture
stops by itself after 5 minutes.

![The Logs page](docs/logs-page.png)

## Remove

In the Store, remove the **Maps on cluster** app, then the **Maps on
cluster** tool. The original CarPlay and Android Auto come back at the next
head-unit restart.

## For developers

The map service and the patches are in
[waze-on-cluster](../../native/waze-on-cluster).

### Languages

The app is in the head unit's display language, every one the iDrive 7 HMI
offers: English (UK, US), German, Dutch (also Flemish), Danish, Swedish,
Norwegian, Finnish, Polish, Czech, Slovak, Slovenian, Hungarian, Romanian,
French (France, Canada), Italian, Turkish, Spanish (Spain, Latin America),
Portuguese (Portugal, Brazil), Greek, Russian, Ukrainian, Indonesian,
Vietnamese, Japanese, Korean, Simplified Chinese (also Cantonese
simplified), Traditional Chinese (also Cantonese traditional), Arabic,
Hebrew and Thai. A word a language has no translation for is English.

A language is one file, `locales/<code>.json`: the HMI's languages it is
for (`CommonTypes.Language`), its RHMI text files (named as the oap-sdk
names those languages) and its words, each keyed by the English (`{0}`,
`{1}` stand for the values):

```json
{ "hmiLanguages": ["DEUTSCH"], "rhmiTexts": ["de_DE"],
  "words": { "Status: {0}": "Status: {0}", "Save logs": "Logs speichern" } }
```

`node tools/build.js` writes them into the app (`src/locales.js`) and into
the RHMI text files, which hold the tile's name and the More and Logs pages'
titles.
`node tools/test_i18n.js` checks that every language has every word with
the same `{n}`, and every HMI language its text file.

### Screenshots

These show the page before its simpler layout (2026-12-13): one list in
four sections, Logs on the main page. Since 2026-12-19 the main page has
the map's line, **Map settings: Cat Clusters › Map**, **Patch** and
**Restart head unit** while needed, the Wi-Fi line and **More**; **Show on**,
**On the cluster** and **Hide BMW's turn box** are at the top of **More**.

| | |
|---|---|
| The top of the page: General | ![](docs/main-general.png) |
| Show on: Cluster (the default) | ![](docs/main-show-on-cluster.png) |
| Own settings for this driver, ticked | ![](docs/main-profile-own.png) |
| Show on, open | ![](docs/main-show-on-open.png) |
| Show on: HUD (experimental) | ![](docs/main-show-on-hud.png) |
| Show on: Cluster and HUD (experimental) | ![](docs/main-show-on-both.png) |
| The HUD map's size, the slider turned | ![](docs/main-hud-size.png) |
| Keep HUD map over BMW's pop-ups: unticked (the default) and ticked | ![](docs/main-hud-keep-off.png) ![](docs/main-hud-keep-on.png) |
| HUD disabled after errors | ![](docs/main-hud-disabled.png) |
| CarPlay | ![](docs/main-carplay.png) |
| Android Auto | ![](docs/main-aa-on.png) |
| Android Auto alone patched, the cluster map showing | ![](docs/main-aa-only.png) ![](docs/main-aa-only-map.png) |
| Android Auto not supported | ![](docs/main-aa-unsupported.png) |
| A change waiting for a restart | ![](docs/main-restart-pending-aa.png) ![](docs/main-restart-pending.png) |
| The Logs page | ![](docs/logs-page.png) |

### Build and test

```sh
node tools/test_control.js           # the socket client against fake sockets
node tools/test_page.js              # the page against a fake SDK and HMI
node tools/test_profiles.js          # the driver profiles against fake sockets and SessionManager
node tools/test_i18n.js              # every language: its words, placeholders, RHMI text files
node tools/build.js                  # robertn_waze_cluster@<version>.src.tgz
node tools/build.js --sdk <donor>    # also robertn_waze_cluster@<version>.tgz
```

The app ships as a source package (`mgu-app.json`; `"build": "unit"` in the
catalog). The repository carries no oap-sdk, which is BMW's: the head unit's
deploy tool links the app against the unit's own oap-sdk. To build the OAP
tgz locally, pass a donor bundle with `--sdk` (or `MGU_SDK_DONOR`), for
example the one `mgu-deploy.sh sdk-donor` takes from the unit. The tests
need no donor.

`node tools/fakes.js <render.sock> <patch.sock>` runs both fakes by hand;
Enter starts or stops a fake CarPlay stream.

| Path | |
|---|---|
| `src/robertn_waze_cluster.js` | the app |
| `src/i18n.js`, `src/locales.js` | the words in the display language; the languages, written from `locales/` |
| `locales/<code>.json` | a language's words (Languages) |
| `src/waze_cluster_control.js` | the render and patch socket clients and the status logic |
| `src/logs_control.js` | the logs socket client |
| `src/profile_sync.js` | the driver profile in use and its own map settings |
| `src/qr.js`, `src/qrcodegen.js` | the QR code PNG; Project Nayuki's generator (MIT, `LICENSE-qrcodegen.txt`) |
| `tools/` | build, fakes, tests, icon |
| `package/` | the package tree (manifest, RHMI UI, config, CHANGELOG) |

### License

GPL-3.0-or-later (`LICENSE`). Third-party files keep their own licenses.

Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: the simpler
page (the main page, the More page, Logs under More), as `package/CHANGELOG.md`
lists them. 2026-12-14, DrStranger: the HUD map's Size up to 100 % on the F
Series HUD. 2026-12-14, DrStranger: the copy of the centre screen (On the
cluster, Screen copy (experimental), Copy). 2026-12-15, DrStranger: CarPlay's
Test variant and the snapshot of the centre screen. 2026-12-15, DrStranger:
Test variant gone again (a test view chosen reads Update needed, Patch puts
map back); the copy's crops (Map only (auto), Map with Google's cards) and
fine-tune, the Turn arrow on the HUD, a snapshot during the copy. 2026-12-16,
DrStranger: why the HUD map doesn't show, on HUD map and at the end of the
main page's line. 2026-12-19, DrStranger: the main page points to Cat
Clusters › Map (Map settings), Show on, On the cluster and Hide BMW's turn box
at the top of More; the main and Logs pages read the map service's status file
instead of taking its control connection.
