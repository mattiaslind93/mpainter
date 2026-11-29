# Journal

What shipped, newest first. One dated entry per session that changed something real. Each line: what changed for the user, then the commit hash.

## 2026-11-29 .spsm smart material import (feat/spsm-import)

- PeelingPaint.spsm opens: wire tag 15 is an 8-byte value, not a length prefix. 208042d
- Newer exports with header flag 1 (class table encoding, 128-bit channel masks) open, for example Cavity Dirt.spsm. 0e14372
- The import report names every generator or filter package with no native equivalent; invert, hbao, gradient, mg_position, marble, creases, wool, weave, fabric and fractal_sum map to native filters and generators. ee9302c, 32435c8, 39fc6fb
- A roughness finish no longer paints Base Color black; untinted generator filters leave Base Color to the authored fill. 6a2142e
- Normal Map Combine on Normal rows maps to native Normal Combine instead of switching the layer's normal off. 32435c8, eedc87e
- Mask fills from older exports (source in the Base Color slot) keep their masks. d82ff96
- Headless shaderball renders of any .spsm: BTS_SPSM_RENDER_PNG and scripts/host/render-spsm-fixtures.py. f00c807, ae909e1
- bts-spsm-fixture-import-tests imports every local fixture on the CPU and skips when there are none. 1f63774
- docs/spsm-import.md describes support, the mapping tables and what cannot be supported.
