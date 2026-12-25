# DrStranger/idrive7-cluster

A fork of [robertnisipeanu/idrive-apps](https://github.com/robertnisipeanu/idrive-apps) (GPL-3.0-or-later): its
**cluster-render**, **waze-on-cluster** and **Maps on cluster** (robertn_waze_cluster), released from here as a
source of the mgu Store (channel: releases), beside [DrStranger/idrive7-apps](https://github.com/DrStranger/idrive7-apps)
(Cat Clusters: the cluster themes, the HUD, the CarPlay mirror) and the Store's own source.

- Same component ids and titles as upstream, so a car that installed them from upstream's source takes them over from
  this one once that source is removed (the Store's lead by title), with versions above upstream's at the time.
- Releases run as upstream's do (`.github/workflows/release.yml`, `release/README.md`): built twice from a clean
  export, published only when both builds match, the catalog in the release `catalog`.
- Upstream's changes come in by merging upstream's `main` (and its release tags) into this `main`; each merged change
  is released from here with the next version.
- Changes made here are listed in each component's CHANGELOG and, per GPLv3 section 5a, dated in the files they touch.
  First change (2026-12-13): the kits and the app package carry their licence texts and SOURCE.md.
  2026-12-13: cluster-render's HUD slot probe (native/cluster-render/PROTOCOL.md "Probing the HUD's slots"), on by
  default here (`hud_probe = 0` turns it off).
  2026-12-13: Maps on cluster's simpler page: the main page, the More page, Logs under More
  (apps/robertn_waze_cluster/package/CHANGELOG.md).
  2026-12-14: the HUD map up to 100 % of the F Series HUD's width (480x240; 85 % stays the widest on the
  others): waze-on-cluster and Maps on cluster (their CHANGELOGs).
  2026-12-14: the copy of the centre screen in a cluster theme's map window while CarPlay is on the centre
  screen (experimental, off by default): waze-on-cluster runs the head unit's screen grabber and decodes it
  beside the phone's map, Maps on cluster chooses it (their CHANGELOGs); the grabber's code follows
  JustAnotherPU's GPL-3.0-or-later screen_grab (native/waze-on-cluster/SOURCE.md).
  2026-12-15: CarPlay's patch in three views for a test in the car (Google Maps' route overview on the centre
  screen while the cluster has the map), a snapshot of the centre screen for Save logs and the CarPlay session's
  commands among patchd's DLT markers: waze-on-cluster and Maps on cluster (their CHANGELOGs).
  2026-12-15: the HUD's own turn arrow (BMW's is off while our HUD map holds its slot), the navigation's next turn
  in the render's status for a theme's turn sign, the copy of the centre screen cropped to the map alone by
  default (by whether CarPlay guides) with a fine-tune, the snapshot taken during the copy, and Maps on cluster's
  rows for them (the test variant of CarPlay's patch no longer offered): waze-on-cluster and Maps on cluster (their
  CHANGELOGs); cluster-render's HUD probe no longer takes the HUD's own leaving picture for BMW's
  (native/cluster-render/CHANGELOG.md).
  2026-12-19: waze-on-cluster's turn fields of format 2 in its status (the metres to the next manoeuvre and their
  age, its angle and the side traffic keeps to, the route's state, the manoeuvre after it):
  native/waze-on-cluster/CHANGELOG.md.
  2026-12-19: Maps on cluster's main page points to Cat Clusters › Map, and its main and Logs pages read the render's
  status.json instead of taking its control socket; the Store texts of waze-on-cluster and Maps on cluster name Cat
  Clusters › Map: Maps on cluster and waze-on-cluster (their CHANGELOGs).
  2026-12-25: a host's contour, the map on the cluster drawn only inside an outline with holes left clear and, in a band
  along it, under the cluster's own picture, after upstream's pull requests #179 (zhangyang) and #365 (sorinacio):
  cluster-render (native/cluster-render/PROTOCOL.md "A host's contour").

All of it stays GPL-3.0-or-later (the client parts of cluster-render MPL-2.0), as upstream.
