# TODO

Open items, one line each, with a stable code (T1, T2, …) that is never reused. Finished items are removed, not ticked.

- T3 SPSM: generator filters have no tint for their own colours (rust weathering); find a native way to carry a colour with a scalar generator.
- T5 SPSM: run the fixture import and shaderball renders on Linux and Windows; only macOS (Metal) was run.
- T6 SPSM: the older verify-spsm-*.py proofs expect five or four specific fixture files that are not in spsm-local; they were not run.
- T7 SPSM: the direction of a grunge texture's balance control is unknown; package previews disagree (Damaged Metal 1 and Dusted Metal suggest a threshold, Dirty Paint a level). Mask coverage of grunges is the largest remaining look difference.
- T9 SPSM: polygon-fill selections (DataActionDecal) pick mesh parts by screen hits; mPainter fills the whole surface instead. Plan: per-texel element ids from the projection geometry, a mask effect that re-projects the hits with the stored camera and a depth test (3D view) or picks the UV island (2D view), GPU path and CPU reference, then import.
- T13 SPSM: polygon-fill selections need a decision (re-project on the target mesh, keep whole surface, or user selection after import); see RESULT4.
- T14 Viewport: largely fixed (4039be7). The cause was EEVEE's ray-trace radiance feedback and temporal denoise history, which survive sampling resets; SPSM renders now capture from a fresh viewport. Left: five fixed screen pixels on the shaderball ring ((232,288), (201,296), (207,278), (231,288), (232,287) at 714x819) sometimes differ by 1 to 3/255, in any material and between fresh viewports in one process, so it is not history. Cause not found; one mesh object, so not draw order between objects. Candidate, unverified: GPU-side ordering inside EEVEE (atomics). Batch: 28/29 bit-identical across processes.
- T15 SPSM: 3D-view strokes (none in the local files) and content strokes with a procedural colour source (jacket) are not replayed.
