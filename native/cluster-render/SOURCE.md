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
Upstream's work is otherwise unchanged.
