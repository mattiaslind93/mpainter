# TODO

Open items, one line each, with a stable code (T1, T2, …) that is never reused. Finished items are removed, not ticked.

- T3 SPSM: generator filters have no tint for their own colours (rust weathering); find a native way to carry a colour with a scalar generator.
- T5 SPSM: run the fixture import and shaderball renders on Linux and Windows; only macOS (Metal) was run.
- T6 SPSM: the older verify-spsm-*.py proofs expect five or four specific fixture files that are not in spsm-local; they were not run.
- T7 SPSM: the direction of a grunge texture's balance control is unknown; package previews disagree (Damaged Metal 1 and Dusted Metal suggest a threshold, Dirty Paint a level). Mask coverage of grunges is the largest remaining look difference.
- T8 Viewport: two offscreen renders of the same imported material differ by up to 28/255 on under 0.3 % of pixels although the texture stack is identical. Find where the presentation is not deterministic.
- T9 SPSM: polygon-fill selections (DataActionDecal) pick mesh parts by screen hits; mPainter fills the whole surface instead. Plan: per-texel element ids from the projection geometry, a mask effect that re-projects the hits with the stored camera and a depth test (3D view) or picks the UV island (2D view), GPU path and CPU reference, then import.
- T10 SPSM: content strokes (one in jacket) and 3D-view strokes are not replayed; procedural brush alphas are drawn round.
- T11 SPSM: true filters on the stack below a Passthrough layer (sharpen in PeelingPaint and worn_leather_chest) need a layer whose effects read the composite below.
- T12 SPSM: unmapped packages in the local fixtures: mask_outline, mg_uv_border_distance.
