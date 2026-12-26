# Source

This kit is built from https://github.com/DrStranger/idrive7-cluster, a fork of
https://github.com/robertnisipeanu/idrive-apps, at the commit its release tag
`cluster-render@<version>` names (native/cluster-render). Licence: GPL-3.0-or-later (LICENSE); the client parts (include/, client/, kit/, js/) MPL-2.0 (MPL-2.0.txt).

Changes in the fork (GPLv3 section 5a): 2026-12-13, DrStranger: the kit carries
its licence texts and this file. 2026-12-13, DrStranger: the HUD slot probe
(PROTOCOL.md "Probing the HUD's slots"; src/hud_probe.h and .cpp new, the
files it changed say so at their top). 2026-12-15, DrStranger: the probe of
another scene id in hud's own slot waits while that slot still lists hud's
own scene, leaving (src/slots.*, test/slots_test.cpp, PROTOCOL.md).
2026-12-25, DrStranger: a host's contour (PROTOCOL.md "A host's contour";
src/contour.h and .cpp, test/contour_*.cpp, test/contour_ref.h and
test/gl_host.h new, the files it changed say so at their top). It follows two
upstream pull requests of the same licence: #179 by zhangyang (a shader's
masked variant made from its own source) and #365 by sorinacio (the shape as
fields of the host, the quads made again when it comes or goes, a masked
video covering nothing). The same day, DrStranger: a band inside the outline
where the picture lies under what is below it (`contour_under`; the same
files, src/server.cpp, js/cluster_render_client.js). 2026-12-26, DrStranger:
a hosted picture enlarged smoothly inside its contour, off by itself after a
loss of the display (`contour_filter`, PROTOCOL.md "A smooth picture";
src/video_filter.h and .cpp, src/host_filter.h and .cpp,
test/host_filter_test.cpp new, the files it changed say so at their top). The
two shaders read the kit's buffers (kit/yuv_atlas.h, kit/block_pack.h) and
are written for this renderer.
Upstream's work is otherwise unchanged.
