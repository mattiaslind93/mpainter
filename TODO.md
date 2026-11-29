# TODO

Open items, one line each, with a stable code (T1, T2, …) that is never reused. Finished items are removed, not ticked.

- T2 SPSM: Paint, Anchor and Decal actions are skipped on import (26, 10 and 9 in the local fixtures). Decide which to support.
- T3 SPSM: generator filters have no tint for their own colours (rust weathering); find a native way to carry a colour with a scalar generator.
- T4 SPSM: unmapped packages in the local fixtures: mask_outline, mg_uv_border_distance, camo_ucp (no native multi-colour pattern).
- T5 SPSM: run the fixture import and shaderball renders on Linux and Windows; only macOS (Metal) was run.
- T6 SPSM: the older verify-spsm-*.py proofs expect five or four specific fixture files that are not in spsm-local; they were not run.
- T7 SPSM: the direction of a grunge texture's balance control is unknown; package previews disagree (Damaged Metal 1 and Dusted Metal suggest a threshold, Dirty Paint a level). Mask coverage of grunges is the largest remaining look difference.
- T8 Viewport: two offscreen renders of the same imported material differ by up to 28/255 on under 0.3 % of pixels although the texture stack is identical. Find where the presentation is not deterministic.
