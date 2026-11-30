# TODO

Open items, one line each, with a stable code (T1, T2, …) that is never reused. Finished items are removed, not ticked.

- T3 SPSM: generator filters have no tint for their own colours (rust weathering); find a native way to carry a colour with a scalar generator.
- T5 SPSM: run the fixture import and shaderball renders on Linux and Windows; only macOS (Metal) was run.
- T6 SPSM: the older verify-spsm-*.py proofs expect five or four specific fixture files that are not in spsm-local; they were not run.
- T7 SPSM: grunge balance is read as a level, measured from the native pattern's median (8c9aae3); Dirty Paint needs this direction and Dusted Metal now matches its preview with it. Left: the native patterns' spread and scale are our own, so contrast and feature size can differ from the source (Dusted Metal's dust is coarser than its preview).
- T9 SPSM: polygon-fill selections (DataActionDecal) pick mesh parts by screen hits; mPainter imports each as a Paint mask pre-filled over the whole surface for the user to paint out (14f4d92). Still open: picking the parts automatically (per-texel element ids, re-projecting the hits with the stored camera and a depth test, or the UV island in the 2D view), and selections in content stacks, which are skipped.
- T14 Viewport: largely fixed (4039be7). The cause was EEVEE's ray-trace radiance feedback and temporal denoise history, which survive sampling resets; SPSM renders now capture from a fresh viewport. Left: five fixed screen pixels on the shaderball ring ((232,288), (201,296), (207,278), (231,288), (232,287) at 714x819) sometimes differ by 1 to 3/255, in any material and between fresh viewports in one process, so it is not history. Cause not found; one mesh object, so not draw order between objects. Candidate, unverified: GPU-side ordering inside EEVEE (atomics). Batch: 28/29 bit-identical across processes.
- T15 SPSM: 3D-view strokes (none in the local files) and content strokes with a procedural colour source (jacket) are not replayed.
- T16 Textures: run the EXR color attribute fix (fix/exr-unknown-colorspace) on Linux and Windows; only macOS was run. Open: should a readable but unknown color space name also fall back instead of being rejected?
- T17 Dialogs: Units "Custom unit scale" still shows 12 decimals (left for precision); Save settings stays disabled on the Output templates tab; Reduce Motion is not honoured by the new fades and folds.
- T18 Dialogs: Critiquito P3 items not done in fix/new-project-dialog-size: P3-6 units, P3-7, P3-8, P3-9, P3-10, P3-11, C-P2-7 Save/Open dialogs, C-P2-10 Layers.
- T19 Dialogs: a property section folded at the bottom of a scrolled panel moves its heading down as the scroll range shrinks (Qt clamps the value); Esc within about 80 ms of opening New project on the first open after launch is sometimes missed.
- T20 Smart masks: Rust Mask and Drip Grime are approximations of the smartmasks.blend originals; compare side by side and tune.
