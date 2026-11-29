# Importing Substance Painter smart materials (.spsm)

mPainter reads `.spsm` smart materials with its own reader and rebuilds them as
native mPainter layer stacks. It never runs, links or traces Adobe's Substance
engine or Substance Painter, and it does not interpret the `.sbsar` graphs a
material references. Generators and filters are matched by their package name
and typed parameters ("tweaks") to mPainter's own GPU generators and filters,
the nearest equivalent we have. The result is an approximation; pixel parity with
Substance Painter is not claimed.

## Pipeline

| Step | Code | What it does |
|---|---|---|
| Read | `native/spsm/SpsmReader.cc` | Opens the HDF5 archive, reads every `/preset*.bin` stream into a typed node arena. Image and package payloads are not read here. |
| Inspect | `native/spsm/semantic/` | Finds layers, folders, actions, sources, procedurals and resource bindings; records findings. `bts-spsm-inspect <file>` prints this as JSON. |
| Prepare | `native/host/spsm-import/SpsmMaterialImport.cc` | Builds detached native layers: hierarchy, visibility, per-channel blend and opacity, the initial uniform Fill, mask background. |
| Bitmaps, mesh maps | `SpsmBitmapLowering.cc`, `SpsmMeshMapLowering.cc`, `SpsmNativeBitmaps.hh` | Decodes embedded images (LZ4) into native fill and mask textures; binds mesh-map aliases (AO, curvature, position, world normal, thickness) to baked maps. |
| Lower actions | `SpsmNativeSemantics.hh` | Turns ordered Fill, Levels, Group and procedural filter actions into native content and mask effects. |
| Apply | `native/host/blender/SpsmSource.cc`, `SpsmImportUi.cc` | Runs on a worker, writes the import report, applies the stack as one undo step. |

## Preset encodings

`/preset.bin` starts with a magic number, header flags and a wire version.

- **Flags 0 (keyed).** Every object stores its class name and each field name.
  Tags 17/19 are arrays and 18/20 objects, all with absolute end offsets. Tag 9
  is a signed 64-bit value.
- **Flags 1 (class table).** Newer exports (for example `Cavity Dirt.spsm`,
  data version 92). The root is preceded by its tag and the number of classes.
  A class is described once, the first time it is used (name, field names and
  their tags); later objects name it by index and store values only. An object
  is `[end][class]`, and end 0 is null. Objects in a tag-17 array share one
  class reference and carry no end. Tag 9 is 32-bit, and tag 22 is a 128-bit
  channel mask whose low 64 bits keep the old channel bits (all ones means every
  channel). Bits above 64 are rejected until a file needs them.
- **Tag 15** is an 8-byte value with no payload in both encodings (an empty
  fill selection is 0; `DataReference.source` holds an index). Reading it as a
  length prefix made `PeelingPaint.spsm` unreadable.

Both readers are iterative, bound every value by its enclosing object, and
reject truncation, bad UTF-8, duplicate fields and unknown tags.

## What is supported

| Source | Native result |
|---|---|
| Layer hierarchy (`DataLayerGroup`, `DataLayerColor`) | Folders and Fill layers in source order, visibility kept |
| Per-channel blend and opacity (Base Color, Metallic, Roughness, Normal, Height, AO) | Native blend and opacity per channel (table below) |
| Uniform Fill sources | Fill values; Base Color through the host colour policy (Linear Rec.709 to ACEScg by default) |
| Embedded bitmap Fill sources | Native image fills, with UV scale/offset from `uvTransformation` |
| Mask stacks: uniform and bitmap fills, Levels, groups, generator and filter actions | Native mask effects in order, with blend and opacity. A mask fill source in the Base Color slot (older exports) is read as the mask value |
| Mesh-map aliases (`resourcealias:AmbientOcclusion` and friends) | Live native mesh-map generators fed by the baked maps |
| Levels actions | Native Levels, per channel |
| Procedural generators and filters | Native generator or filter by name (table below); parameters mapped from tweaks |
| Height | Bump channel; source signed height rebased to native neutral 0.5 |
| Normal | Hidden internal normal channel, combined with Normal Combine |

### Blend modes

The DataBlending ordinals are read as the named blend modes of Substance's
public shader API. That identity is an inference, reported in every import.

| Source | Native |
|---|---|
| 0 Disable, 1 Replace, 2 Normal | Disabled, Replace, Normal |
| 3 Darken, 4 Multiply, 7 Lighten, 8 Screen | same |
| 10 Linear Dodge (Add) | Linear Dodge; Signed Addition on Height |
| 11 Overlay, 12 Soft Light, 13 Hard Light, 14 Vivid Light, 15 Linear Light, 16 Pin Light | same |
| 17 Difference, 18 Exclusion | same |
| 19 Tint, 20 Saturation, 21 Color, 22 Value | same, Base Color only |
| 23 Divide, 24 Inverse Divide, 29 Subtract, 30 Inverse Subtract, 31 Signed Addition | same |
| 25 Passthrough | Passthrough, folders only |
| 27 Normal Map Combine | Normal Combine, Normal channel only |
| 25 Passthrough on a layer (not a folder) | Disabled for that channel when the layer has no filters (the stack below passes through); a filter layer becomes a native Passthrough paint layer without pixels, so its effects read the composite below |
| 5, 6, 9, 26, 28 | not mapped: no local file uses them, so their meaning cannot be read from data; the channel is switched off for that layer and reported |

### Generators and filters

A package is matched on its name; the first rule that matches wins. Tweaks such
as level, contrast, invert, scale, seed, triplanar and the AO, curvature,
position, world-normal and thickness weights map to the generator's own
controls. Tweaks with no native control are reported per parameter.

| Package name contains | Native | Notes |
|---|---|---|
| `invert` (exact package) | Invert filter | exact |
| `mask_outline` (exact package) | Outline filter | spread of the mask within width UV units; mask_position, blur and curve unused |
| `hsl_perceptive` | Hue/Saturation/Value filter | hue, saturation, lightness |
| `sharpen` | Sharpen filter | radius, intensity |
| `fx_warp`, `warp` | Native Warp filter | intensity, scale, angle |
| `blur_slope` | Native Slope Blur filter | intensity, radius |
| `blur` | Blur filter | radius |
| `mg_dirt`, `rust`, `fiberglass` | Native Cavity Dirt generator | |
| `mask_builder`, `mask_editor`, `edge_wear`, `peeling` | Native Edge Wear generator; Cavity Dirt when the tweaks select concave curvature or inverted AO | |
| `curvature`, `edge_blur` | Curvature generator | |
| `ambient_occlusion`, `hbao` | Ambient Occlusion generator | |
| `gradient`, `mg_position` | World Height generator | a UV gradient becomes a height gradient |
| `grunge`, `noise`, `spots`, `cloud`, `perlin`, `cells`, `scratch`, `fiber`, `matfinish_rough`, `microscope_view`, `concrete`, `alpha_dirt`, `leak`, `drip`, `stain`, `marble`, `crease`, `wool`, `weave`, `fabric`, `fractal_sum` | Native Grunge generator | pattern family from the name (leaks, scratches, spots, noise) |
| `fabric_square_sharp` (exact package) | Squares generator | tile = tile count per UV unit, Size = tile half-size (0.5 closes the joints); the weave detail is not reproduced |
| `mg_uv_border_distance` (exact package) | UV Border Distance generator | distance from the UV island edge (baked Position coverage), scaled by distance |
| `circles` (exact package) | Circles generator | tile = dot count per UV unit, balance = dot size, contrast = edge hardness, rotate = fraction of a turn |
| `camo_ucp` (exact package) | Digital Camo generator | one tone per colour control, 16 cells per UV unit per default_size step; as Base Color a black fill plus one tinted tone band per colour (Linear Dodge), as a mask the tone index |
| anything else | skipped | reported as `native-procedural-unmapped` with the package name |

A procedural filter writes only the channels its action selects **and** its
`DataProcedural.outputs` declare (a roughness finish leaves Base Color alone).
A generator filter mixed into Base Color with Normal or Replace blend has no tint
for the source's own colours, so Base Color keeps the authored content and the
report says `native-generator-color-untinted`. Recognised Color tweaks on a Fill
source tint the native generator.

Fill projection 2 is read as tri-planar (projection 6 carries the deformation
grid of a warp projection, and 2 is what the procedural grunges of smart masks
use). A procedural fill with projection 2 samples the native grunge tri-planar;
other non-UV projections keep native UV coordinates and are reported. The
ordinal meaning is an inference.

Grunge `balance` is read as a level: raising it grows the mask. It is measured
from the native pattern's own median (`native_grunge_median`), so at balance
0.5 and no contrast half the mask is above 0.5. The noise and streak patterns
have a median of 0.5, the spot pattern 0.30 and the leak pattern 0.12; measured
from 0.5 grey, a leak mask at balance 0.52 covered under 2 % of the surface,
which turned Dusted Metal's dust layer into sparse specks. Dirty Paint's preview
(green paint over a grunge at balance 0.97) still needs the level reading.

Circles (10), Digital Camo (11), Squares (12) and UV Border Distance (13) are mPainter's own generators with a GPU
implementation and an exact CPU reference (`assets/NativePatterns.hh`). Digital
Camo picks each cell's tone in integer arithmetic, so GPU and CPU agree on every
cell; its tone bands are disjoint, so tinted bands sum to exactly one colour per
cell. The cell layout and the dot parameters are mPainter's own reading of the
names and tweaks, not the source graph.

No package in the 29 local test files is unmapped.

### Recorded strokes

Paint actions in a mask store 2D (UV view) strokes: one UV position per key,
a brush diameter in UV units, the stamp spacing as a fraction of the diameter,
flow, a colour source and a brush alpha. Positions above 1 belong to the next
UDIM tile, and the stored view matrix maps [-1, 1] to [0, 1] without a flip, so
the paths are used as UV. The importer places dabs along each path at the
recorded spacing and stamps them with mPainter's round brush into a native
Paint mask effect at 2048 square; masks resample to the document size.

Content strokes with uniform colour sources become a native Paint content
effect carrying each source's value in its channels.

Approximated: no pressure is recorded, so every dab has the same size and flow;
the plain `shape` alpha gives the hardness. Other brush alphas are procedural
graphs: mPainter draws its own tip from their stored controls (a round dab with
the stored hardness, broken up by the native spot grunge, scaled by shape,
inverted by invert). Not replayed: strokes recorded in the 3D view (none in the
local files) and content strokes whose colour source is a procedural graph (the
stitch roller in jacket).

### Anchors

A `DataActionAnchor` becomes a native Anchor effect at the same place in the
content or mask stack, under its label. References name an anchor by its uid
(`DataReference.source`). A mask Fill whose source is a reference reads that
anchor through a native anchor reference, followed by the reference's Levels
when they are not the identity. References to anchors outside the material
(uid 0 with a label such as a layer of the authoring project) are reported and
skipped; references used as mask-generator inputs stay reported as unused
inputs.

## Status on the local test set

29 local third-party fixtures in `spsm-local/` and its subfolders all import and
render on the shaderball. Every one is a partial import: at least one source
feature from the list below is skipped and reported. Per-material results are
kept outside git with the renders.

The GPU stack of every imported material matches the CPU reference where one
exists (19 of 29; the other 10 contain neighborhood filters, which the CPU
reference does not evaluate). The result is the same from run to run.

The render script captures each material from a fresh viewport once everything
has loaded. EEVEE keeps ray-trace radiance feedback and temporal denoise
history across sampling resets, so without that the frame depends on the
frames drawn before it. `--check-determinism` renders twice in separate
processes; `--repeats N` also redraws N times in the same process. 28 of 29
local fixtures are bit-identical between processes. A handful of fixed pixels
on the shaderball ring can still differ by up to 3/255 (TODO T14).

Renders use mPainter's default studio light (`default-studio.hdr`), the light a
new project gets. An earlier render script used a dimmer Blender studio light,
which made dark metals look like black chrome.

## What is not supported, and why

| Source feature | Why |
|---|---|
| Executing `.sbsar` graphs | Not allowed: we never run or reimplement the Substance engine. Names and tweaks select native approximations instead. |
| 3D-view strokes and content strokes with procedural colour | Not replayed (see Recorded strokes). Reported. |
| Polygon-fill selections (`DataActionDecal`) | Not image decals: each hit stores a screen position and the authoring camera, and selects a mesh part (or a UV island in the 2D view) to fill. mPainter cannot yet select mesh parts under a point, and the hits refer to the authoring mesh. In a mask each selection becomes a Paint mask effect pre-filled over the whole tile with the selection's value, in stack order, named after the selection ("Selection: label (3 mesh parts)"); the user paints out the parts it should not cover (reported). Each one holds a 1024 square paint plane (the user paints it out at that size); a fully covered plane makes the CPU composite resample every texel, so Worn Damaged Paint's five selections cost about 4 s of background compositing (0.4 s as plain fills). In a content stack it is skipped. |
| Normal-producing procedurals | The graph's normal output cannot be derived without running it; a scalar generator is not a substitute. Reported. |
| Non-UV projections with culling, geometry and UV-tile selections | No verified translation of the coverage. Reported. |
| Multi-output colours of a procedural (rust colour, paint colour) | Native generators are scalar; they need a tint the file only stores inside the graph. |
| Alternate preset streams (`/preset_N.bin`) | Kept in the source, not merged. |

Every skipped item stays in the retained source, so a later version can lower
it without reimporting.

## Testing

| What | Command |
|---|---|
| Reader, schema encoding, tag 15 | `bts-spsm-tests` in the standalone `native/spsm` project |
| Native lowering, name mapping, unmapped report | `bts-spsm-native-lowering-tests` |
| Every local fixture end to end on the CPU | `bts-spsm-fixture-import-tests` (skips when `native/tests/fixtures/spsm-local/` is empty) |
| Shaderball renders, headless | `python3 scripts/host/render-spsm-fixtures.py --binary <mPainter> --runtime <Blender 5.2 resources> --output <dir> <fixtures...>`; `--export-maps` also writes the flattened channel maps, `--check-determinism` and `--repeats N` check repeatability |

The fixtures in `native/tests/fixtures/spsm-local/` are third-party materials.
They are gitignored and must never be committed, nor anything extracted or
rendered from them.
