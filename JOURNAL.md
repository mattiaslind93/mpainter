# Journal

What shipped, newest first. One dated entry per session that changed something real. Each line: what changed for the user, then the commit hash.

## 2026-11-30 Dialog sizing, popovers, smart masks, EEVEE samples (fix/new-project-dialog-size)

- New project is a normal titled window (application modal, like Export) instead of a sheet, sized to its whole form so nothing is cut at 1x with Physical size open, even beside a 1000x712 main window. The file path elides in the middle, the scroll bar no longer shifts the columns, and it fades in over 150 ms and out over 120 ms (Esc reverses from where the fade is). 8afff1c
- Shared dialog sizing (DialogSizing) fits scrolling dialogs to their content and the screen; used by New project, Project settings, Channel configuration, resource import and the ribbon panel. 8afff1c
- Bake mesh maps opens at least 840 px wide with sentence-case labels; Texture Sets list height follows its rows and the settings wrap; Output templates elide long names; Reassign Texture Sets, Recover snapshot (local time, middle elide) and the Python console background are tidied. 8afff1c
- Property sections fold over 220 ms on a critically damped curve with the heading held still; open sections keep their natural height. The color picker opens beside the swatch that was clicked; the toolbar overflow is a rounded popover with a short fade. 8afff1c
- Escape pressed right after Cmd+N now cancels New project even before its window has appeared; a section folded at the end of a scrolled panel keeps its heading still (the spare room goes away as you scroll up); with macOS Reduce motion on, New project, section folds and the toolbar overflow switch at once. (this commit)
- Two built-in smart masks, Rust Mask and Drip Grime, approximated from mPainter generators and bundled CC0 grunges. New projects use 32 EEVEE viewport samples instead of 12; existing projects keep theirs. 8afff1c

## 2026-11-30 EXR color space attributes with a length prefix (fix/exr-unknown-colorspace)

- EXR textures whose `colorInteropID`/`colorSpace` value is stored as an int32 length followed by the characters (the `string` layout in the OpenEXR File Layout document, here "\x06\0\0\0acescg") import in their tagged space (ACEScg) instead of failing with "Unknown input color space/interop ID". The decoder's metadata copy stopped at the first NUL; mPainter now reads the attribute from the EXR header itself, and recognizes `acescg` as well as `lin_ap1_scene`. Primaries and the Linear Rec.709/sRGB default remain only for empty or unreadable tags, with a log line. 86d6ce7, 776c278

## 2026-11-29 .spsm: grunge balance centring and editable selections (feat/spsm-import)

- A grunge's balance is measured from the native pattern's own median, so leak and spot masks cover what their balance says; Dusted Metal's dust layer now shows (brown, as in its preview) instead of its green detail layer. 8c9aae3
- Polygon-fill selections import as Paint masks pre-filled with the selection's value and named after it, so the user can paint out what should not be covered. 14f4d92

## 2026-11-29 .spsm: render determinism and Outline GPU check (feat/spsm-import)

- SPSM renders are drawn from a viewport without EEVEE frame history, so repeated renders match (28 of 29 bit-identical, the last within 1/255 on two pixels). 4039be7
- The GPU neighborhood filter test covers Outline; its ring offsets round the same way on every GPU. 7ef4d3d

## 2026-11-29 .spsm: passthrough filters, border/outline, strokes, determinism (feat/spsm-import)

- Filter layers in Passthrough read the composite below (native Passthrough paint layer); sharpen now acts on the stack. 3c20b27
- New UV Border Distance generator and Outline filter; mg_uv_border_distance and mask_outline map to them, so no local package is unmapped. 4711f2c, 93db628
- Content strokes with uniform colours replay; procedural brush tips are mPainter's own. f0850ff
- SPSM renders wait for EEVEE to finish sampling, so repeated renders match. a49709c

## 2026-11-29 .spsm: new generators, strokes, anchors, selections, passthrough (feat/spsm-import)

- New native generators Circles, Digital Camo and Squares (GPU with an exact CPU reference, in the generator menu); circles, camo_ucp (multi-colour) and fabric_square_sharp drive them. f187d8c, 0a3bd71, 5a48281, 6a45648
- Recorded mask strokes are replayed with mPainter's own round brush. 177a5a8
- Anchors and anchor references import as native anchors. 64ebfdd
- Passthrough on plain layers maps (Disabled without filters); Disabled channels stay off. f17848f
- Polygon-fill selections in masks fill the whole surface, so materials such as Worn Damaged Paint are no longer invisible. c2a7380

## 2026-11-29 .spsm follow-up: look, mappings, GPU determinism (feat/spsm-import)

- Imported smart materials composite the same way every run: a GPU layer stack with generators is redone when its projection geometry arrives. GPU and CPU reference now agree on all 19 local materials that have a reference (up to 17 failed before). 0e45622
- Shaderball renders use mPainter's own default studio light; the old script's dimmer light made dark metals look like black chrome. bbded58
- Procedural mask fills with projection 2 sample their grunge tri-planar instead of following UV islands. 79d37d7 (balance part reverted in a9a7bfa)
- circles maps to the native spot grunge; camo_ucp stays reported. 90607f3
- The SPSM render run re-checks the oracle after settling and can export the flattened maps. da6aa22, a4e0d01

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
