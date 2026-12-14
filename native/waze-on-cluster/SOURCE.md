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
test/data/mirror_1280x480.h264, tools/make_mirror_fixture.sh). Upstream's
work is otherwise unchanged.

src/screen_grab.h and src/screen_grab.cpp, which run the head unit's screen
grabber as the render's child, follow JustAnotherPU's screen_grab
(https://github.com/JustAnotherPU/waze-hud, native/jap-waze-on-cluster/src/
screen_grab.{h,cpp}, GPL-3.0-or-later, Copyright (C) 2026 JustAnotherPU),
which runs the same grabber from the same render on the car: posix_spawn
with an empty signal mask, a FIFO, SIGTERM then SIGKILL. The code is
written anew; the file headers say so.
