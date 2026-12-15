# Source

This kit is built from https://github.com/DrStranger/idrive7-cluster, a fork of
https://github.com/robertnisipeanu/idrive-apps, at the commit its release tag
`waze-on-cluster@<version>` names (native/waze-on-cluster). Licence: GPL-3.0-or-later (LICENSE); the cluster-render client built into it MPL-2.0 (LICENSE-MPL-2.0.txt), fonts Apache-2.0 and OFL-1.1, Rust crates MIT (THIRD_PARTY_NOTICES).

Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: the kit carries
its licence texts and this file. 2026-12-14, DrStranger: the HUD map up to 100 %
of the F Series HUD's width (the render, patchd). 2026-12-14, DrStranger: the
copy of the centre screen (the render: src/mirror.*, src/mirror_gate.h,
src/mirror_setting.*, src/screen_grab.*, and changes, each dated in its file,
to src/main.cpp, src/keys.*, src/control.h, src/video_producer.*,
src/h264_source.*, src/decoder_msdk.*, src/nal_reader.*, src/sps_info.*,
src/stream_health.*, src/source_crop.h, src/alt_screen.*, src/map_feed.*,
src/map_feeds.*, their tests and test/fake_msdk.*, the Makefile,
waze-on-cluster.conf, systemd/waze-on-cluster.service and
patch/test/units_test.js; new tests and data: test/mirror_*_test.cpp,
test/screen_grab_test.cpp, test/data/fake_grabber.sh,
test/data/mirror_1280x480.h264, tools/make_mirror_fixture.sh). 2026-12-15,
DrStranger: CarPlay's views, the variants of the patch for a test in the car
(patch/safe_area.js, patch/carplay_patch.js `plan --showui` and `--mapurl`,
patch/patchd.js and patch/PATCH.md "Views"), the snapshot of the centre
screen (the render: src/snapshot.*, src/jpeg_check.h, src/grabber_child.*
with the grabber's child helpers moved there from src/screen_grab.cpp, and
changes to src/main.cpp, src/control.h, src/mirror.*, src/screen_grab.*,
waze-on-cluster.conf and the Makefile; Save logs: patch/logs_extra.js, and
patchd's logs socket's screen, which reads the render's 0640 file for it), the
CarPlay session's commands among patchd's DLT markers and its follow ahead
of its own carplay restart, each dated in its file, with their tests
(test/snapshot_test.cpp, test/jpeg_check_test.cpp, test/mirror_test.cpp,
test/data/fake_grabber.sh, test/data/snapshot_64x32*.jpg,
patch/test/patchd_view_test.js, patch/test/locate_test.js,
patch/test/patchd_dlt_test.js, patch/test/collect_logs_test.js). 2026-12-15,
DrStranger: the HUD's turn arrow and the status line's turn fields
(src/turn_status.h new; changes to src/turn_card.*, src/turn_card_setting.*,
src/map_feed.*, src/map_feeds.*, src/guidance_link.*, src/keys.cpp,
src/main.cpp, src/control.h, waze-on-cluster.conf, the Makefile,
tools/turn_card_preview.cpp and their tests: test/turn_card_test.cpp,
test/map_feed_test.cpp, test/keys_test.cpp). 2026-12-15, DrStranger: the copy
of the centre screen's map crops (map, map_route, map_free, map_cards; map
the default, chosen by CarPlay's guiding), their fine-tune and the one-time
move of an earlier crop to map, and the snapshot taken during the copy
(changes to src/mirror_setting.*, src/mirror.*, src/snapshot.*,
src/main.cpp, src/control.h, src/keys.cpp, waze-on-cluster.conf and their
tests: test/mirror_setting_test.cpp, test/mirror_test.cpp,
test/snapshot_test.cpp), each dated in its file. Upstream's work is
otherwise unchanged.

src/screen_grab.h and src/screen_grab.cpp, which run the head unit's screen
grabber as the render's child, follow JustAnotherPU's screen_grab
(https://github.com/JustAnotherPU/waze-hud, native/jap-waze-on-cluster/src/
screen_grab.{h,cpp}, GPL-3.0-or-later, Copyright (C) 2026 JustAnotherPU),
which runs the same grabber from the same render on the car: posix_spawn
with an empty signal mask, a FIFO, SIGTERM then SIGKILL. The code is
written anew; the file headers say so. src/grabber_child.h and
src/grabber_child.cpp hold the part of it the snapshot of the centre screen
shares (the start, stderr and stop of the grabber), moved there as it was;
their headers say so too.
