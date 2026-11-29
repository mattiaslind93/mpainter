# TODO

Open items, one line each, with a stable code (T1, T2, …) that is never reused. Finished items are removed, not ticked.

- T3 SPSM: generator filters have no tint for their own colours (rust weathering); find a native way to carry a colour with a scalar generator.
- T5 SPSM: run the fixture import and shaderball renders on Linux and Windows; only macOS (Metal) was run.
- T6 SPSM: the older verify-spsm-*.py proofs expect five or four specific fixture files that are not in spsm-local; they were not run.
- T7 SPSM: the direction of a grunge texture's balance control is unknown; package previews disagree (Damaged Metal 1 and Dusted Metal suggest a threshold, Dirty Paint a level). Mask coverage of grunges is the largest remaining look difference.
- T9 SPSM: polygon-fill selections (DataActionDecal) pick mesh parts by screen hits; mPainter fills the whole surface instead. Plan: per-texel element ids from the projection geometry, a mask effect that re-projects the hits with the stored camera and a depth test (3D view) or picks the UV island (2D view), GPU path and CPU reference, then import.
- T13 SPSM: polygon-fill selections need a decision (re-project on the target mesh, keep whole surface, or user selection after import); see RESULT4.
- T14 Viewport: repeated offscreen renders of the same material land in one of two stable viewport states that differ by up to 28/255 on about 0.15 % of pixels (Machinery Paint 3, Damaged Metal 1, Wall Paint). Not the texture stack (identical GPU probe grid), not EEVEE sampling completion or wait time (waiting for completion did not remove it; queued shader optimizations never reach 0 offscreen). Next suspects: asynchronous shadow-map or light-probe updates. render-spsm-fixtures.py --check-determinism reproduces it.
- T15 SPSM: 3D-view strokes (none in the local files) and content strokes with a procedural colour source (jacket) are not replayed.
