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

All of it stays GPL-3.0-or-later (the client parts of cluster-render MPL-2.0), as upstream.
