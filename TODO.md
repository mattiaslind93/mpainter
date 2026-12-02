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
- T17 Dialogs: Save settings stays disabled on the Output templates tab; Reduce motion is read from the system only on macOS (Linux and Windows animate unless MPAINTER_REDUCE_MOTION=1).
- T20 Smart masks: Rust Mask and Drip Grime are approximations of the smartmasks.blend originals; compare side by side and tune.
- T21 UI round 2: button hover is still an instant colour change, not the 100 ms ease-out clean-design asks for; doing it cheaply needs a painted button class instead of the stylesheet.
- T22 UI round 2: only checked on macOS offscreen (UI tour). Look at the rounded translucent menus and tooltips on Linux (X11/Wayland compositors) and Windows, and at a real Retina screen.
- T23 UI round 2: dock titles and the Properties subject label are drawn in sentence case by SentenceCaseLabel while the code still compares the upper-case text; move those comparisons to state and drop the label class.
