# TODO

Open items, one line each, with a stable code (T1, T2, …) that is never reused. Finished items are removed, not ticked.

- T1 SPSM: on Metal the GPU stack and the CPU oracle disagree on 11 of the 29 local imported materials in the final run (Base Color, for example Worn Paint 0.205 against 0.097); the set changes between runs and grew when mask generators started to import. Find out whether the oracle or the GPU path is wrong.
- T2 SPSM: Paint, Anchor and Decal actions are skipped on import (26, 10 and 9 in the local fixtures). Decide which to support.
- T3 SPSM: generator filters have no tint for their own colours (rust weathering); find a native way to carry a colour with a scalar generator.
- T4 SPSM: unmapped packages in the local fixtures: mask_outline, mg_uv_border_distance, camo_ucp, circles.
- T5 SPSM: run the fixture import and shaderball renders on Linux and Windows; only macOS (Metal) was run.
- T6 SPSM: the older verify-spsm-*.py proofs expect five or four specific fixture files that are not in spsm-local; they were not run.
