# Asset production contract

The active game target is Unreal. The Unity installation details below document the archived prototype pipeline. For new game deliveries follow the [Unreal development manual](development-manual.md) and verify the assets in the packaged Unreal client.

The bank is the sole authority for admitted source. Prepare proposals with the
same format inside an owned active temporary space. User agreement is scoped to
the reviewed revision/appearance in conversation; no acceptance registry substitutes
for it. See the [production skill](../.agents/skills/asset-production/SKILL.md).

## Vector source and generated delivery

The user clarified the 2D protocol on 2026-11-06: Illustrator documents are
temporary study/editing files, not admitted or versioned bank inputs. The bank
owns optimized editable SVG drawing source and lightweight JSON for identity,
palettes, frame/clip timing, pivots and equipment attachments. These vector paths
are the drawing recipe; no second opaque or approximate procedural description
is required. Common technical tools construct the delivery from these sources.

Keep the authored representation compact: share repeated paths/groups with explicit
SVG references/transforms where appropriate, use compact palette/geometry choices,
and retain only the control data needed to reproduce accepted drawings. Explicit
shared bank resources are possible when useful; their dependencies must be owned,
declared and hashed. Do not retain an expanded copy of every common shape in every
frame/character merely because it is SVG, or hide that duplication in dense JSON.
Preserve intentional frame-specific contours and manual edits without simplifying
away the accepted appearance. Measure source size and rebuilt pixels together.

The common build produces one lossless raster atlas package per asset, with multiple
pages only when necessary, and its generated JSON. Trim transparent frame margins,
pack the useful rectangles and retain antialiased edge pixels. The metadata must
preserve each frame's original dimensions, trim offset, page/rectangle, pivot,
timing and attachment coordinates. Cropping must not shift characters or equipment.
Use padding/edge extrusion to avoid sampling adjacent frames. Source geometry stays
editable; this raster delivery does not establish a pixel-art style. Atlases, PNG
intermediates, delivery JSON and regenerated study documents remain outside Git.

Reconstruction must work from versioned SVG/JSON/tools alone with temporary AI,
prior deliveries and legacy archives unavailable. Illustrator edits must be ingested
into optimized source before regeneration; preserve useful originals until that
round trip and the rebuilt appearance are verified. The common build owns atlas
packing; it is not a viewer GET operation or a per-character generator.

### Composed animation frames

A sprite frame may select a named pose in a local `.draw.json.gz` file. This is
an offline drawing source for articulated equipment and transparent effects.
Schema 1 stores a shared command table, local texture recipes, named canvases,
and optional per-frame attachment, motion or event tracks. Editable SVG
ingredients use the same named viewports and palette renderer as other sprites.
The bank hashes all referenced files. A pose may also store `rgbaSha256`
of its untrimmed RGBA bytes, checked before packing. A mismatch fails the build.

For soft optical effects, a pose can create a `linearGradient` or `radialGradient`
using Canvas coordinates. `gradientStop` addresses the gradient by its creation
index within that pose. `gradientStyle` selects it for a fill or a stroke.

The offline builder runs Node and Chrome Headless Shell when a composed sheet
needs rebuilding. Set `CHROME_HEADLESS_SHELL` to an installed executable outside
the default location. Some approved drawings distinguish software, accelerated
and SwiftShader compositing. Their stored backend and pixel references are part
of the drawing. The delivered content consists of lossless PNG pages and JSON,
including `frameTracks` when supplied. Durations are in seconds. Gameplay
chooses the clips, consumes events and positions the sprites and attached lights.

## Illustrated catalogue icons

The shop and wiki use original UI subjects with a separately editable vector frame. Preserve each approved raster subject at full resolution in the owning bank. A frame's optional `subject` selects that master and gives its placement in the delivered crop. The shared build produces the same sprite atlas contract used by the rest of the catalogue. The exact prompt, reference, material palette and size checks are recorded in the [catalogue icon style guide](catalogue-icon-style.md).

## Source and compact SVG frames

The accepted compact-cast migration covered 18 assets, 2,274 visually checked
drawings and 36 source files (5,724,048 bytes). Those are historical migration
figures; character-production.md and character-cast.md describe the later use
frames and accepted 120% scale/contour revision. AI originals remain in their
owned study spaces; bank source has no AI or generated raster dependency. A cold build from only
the compact SVG/JSON reproduces the prepared delivery hashes.

`compact-sprite-source.py --source ABSOLUTE_ASSET_DIRECTORY --space-id UUID`
ingests existing expanded source into a new candidate. `--staging` selects the
owned work directory. It refuses overwrite, factors exact paths/groups into local
SVG references, preserves coordinates without numeric simplification, and compares
all resolved frame/palette pixels before success. It does not admit automatically.

Optional `--visual` shares translated/rotated paths, merges duplicate fill/outline
paths, shortens commands and limits coordinates to three decimals. It retains
stroke transforms, group opacity and intentional interior marks such as elbow
creases. Only the supported solid-color path/group/local-use profile is optimized;
unsupported shapes/paints must use the exact mode or an explicit tool extension.
All frame/palette selections are checked on black and white backgrounds: worst
mean channel error <= 0.04/255, at most max(4, 0.1% of canvas pixels) above 16/255,
and <= 0.2% alpha-silhouette changes. These are rejection limits, not proof of
artistic approval or exact pixels. Inspect actual art and loop/attachment behavior.
The current cast's worst measured mean error is 0.034981/255; the current source
is 66.7% smaller than the previous 17,192,906-byte representation.
The decrease from the initial 60,308,965-byte bank is 90.5%, not 99%.

assets-bank/assets/<family>/<asset>/ contains asset.json, consumed images/recordings,
optional variants/<id>/variant.json and colors/<id>/color.json.
Families: buildings, vehicles, characters, props, boats, planes, terrain, effects,
audio, ui. UI sprites use the same source/atlas pipeline; they are not world props.
Asset IDs are family/lower-kebab-name and match their source directory.
Level placement belongs to versioned level documents and is edited in Level Editor.

The accepted authoring direction for drawn assets is editable SVG, with a shared
rasterization step preparing the selected resolution for inspection and Unity.
SVG is intended to remain bank source; generated raster copies stay derived.
The common preparer accepts SVG, PNG and WebP. SVG is consumed, hashed and retained
by admission; only its PNG delivery goes to the viewer and Unity installation.
Do not admit only a flattened PNG and lose its editable drawing.

Schema 1 sprite example:
~~~json
{"schema":1,"id":"vehicles/example","name":"Example","kind":"sprite",
 "pixelsPerUnit":64,"palette":{"body":"#CC4433"},
 "frames":[{"id":"top","image":"drawings.svg","element":"top","pivot":[0.5,0.5]}]}
~~~
A frame consumes SVG, PNG or WebP and optionally a pixel rect [x,y,width,height]
in the prepared image. For SVG only, optional `element` selects a named nested
`<svg id="...">` viewport and its reachable local definitions. The selected
viewport's width/height define the original frame canvas. A compact drawings.svg
holds shared definitions and positioned viewports that remain editable vector art;
sheet positions do not change frame-local pivots or sockets. An SVG declares explicit positive integer pixel width/height
(with optional px suffix), at most 16384 per side; viewBox keeps drawing coordinates
independent of the chosen raster size. The static profile supports paths, shapes,
groups, local use/gradient/clip references and presentation attributes. Convert text
to paths; CSS, fonts, embedded raster, scripts, document types and external resource
references are not supported. resvg_py 0.5.0 / resvg 0.48.1 is pinned; its identity
participates in the build revision. Dimensions/rects/pivots use delivered pixels.
SVG semantic palettes replace exact #RRGGBB fill/stroke/stop-color attributes before
rasterization, so recoloring includes smooth edge pixels. PNG/WebP palettes retain
their existing exact-RGB pixel replacement limitation.

### Optional sprite emission

A sprite frame may identify a grayscale source with
`"emission":{"image":"drawings.svg","element":"status-mask"}`. The usual SVG,
PNG or WebP inputs are supported. Match the diffuse source canvas, including its
orientation and margins. The frame's optional `rect` applies to both inputs.
White is full strength, black is off, and alpha multiplies the grayscale value.
Keep the mask on visible sprite pixels. Prefer an SVG viewport that reuses the
physical lens geometry and follows its animation and occlusion.
An optional `emission.origin` locates a physical lamp on the original frame
after its source rect and before trimming, in normalized top-left coordinates.
The portable frame exposes it as `emissionOrigin` for attaching a local light.
Omit it for distributed emissive surfaces without a single lamp pivot.

The common build pairs each color page with an optional linear grayscale PNG
named by `configurations[].atlases[].emission` in `delivery.json`. Read its red
channel at the color sprite's UVs. Both pages use the same rectangles, offsets,
pivots and gutters. An emitting frame carries `emissive:true`. A frame without
a mask has zero coverage, and a selection without masks only delivers its color
atlas. The portable ZIP and Unity install include all declared pages. The
installer imports the mask as linear data. The game material supplies color and
intensity per robot. Light falling on nearby surfaces is a separate scene effect.

Iron Live uses the status lens for steady red in combat and green at time expiry
as surviving robots withdraw. Use separate artwork for weapon or ability lights
with independent timing. The intermission cleaner retains its two amber service
beams and red boost.

### Frame timing and attachments
Frames and pivots are explicit. Optional named animations describe ordered exposures
without imposing character directions, action names or a fixed frame rate:
~~~json
{"animations":[{"id":"walk","name":"Marche","mode":"loop",
 "steps":[{"frame":"walk-01","duration":0.041666666666666664}]}]}
~~~
Modes are loop, once (stop on the last drawing), and hold. A hold contains one step
without duration; loop/once steps require positive finite seconds. References and
animation ids are validated. These capabilities apply to any sprite family.
Optional frame `socket` has type, normalized top-left position, rotation in radians
and layer=above. Optional equipment `attachment` has matching type, frame id and
normalized named points; its frame pivot is its attachment origin. The viewer
composes independently published compatible assets with their explicit scales.
The character source owns no dependency on the selected equipment or its drawing.
See [character production](character-production.md) for the concrete convention.

Temporary legacy proposals may declare `authoring:{master,exportMap}`. Preparation
validates masterHash and every export hash before ingestion; a stale master is
refused. Bank builds and admission reject AI inputs. The native character exporter
now emits optimized SVG/JSON directly, with its provenance receipt in the owned
work directory and the saved AI left in the study space. Manual edits require a
fresh capture and verified compaction; hashes alone do not prove native fidelity.

Delivery is lossless RGBA PNG. Inputs remain source even when produced by an agent;
a prompt or seed cannot replace nonreconstructible pixels. Preserve useful editable
source separately when it is genuinely needed, not as unconsumed output history.

Schema 1 audio uses kind=audio and sounds=[{"id":"idle","file":"sounds/idle.wav"}].
Preparation supports nonempty PCM WAV. Original consumed recordings are
versionable; generated deliveries are not. Recipe-backed engine banks use the
exclusive `engine` alternative to `sounds`, with the retained common offline
recorder, explicit shared inputs and original reference PCM fingerprints. This
bounded extension does not introduce per-asset constructors or runtime synthesis.
See [engine audio production](engine-audio-production.md).

One common constructor handles all supported families. No generator per asset,
full copied asset per color, hidden archive input or source dependency on a build.
Reconstruction is self-contained within the bank and its explicit shared inputs.
Shared SVG resources are a target extension where needed; the current resolver
still accepts only each asset's local consumed files.

Build identity includes builder version, exact consumed source hashes and all
resolved selections. A build writes immutable revision directories and inventories.
Preparation reuses an existing delivery only after revalidating the current source
(including native provenance on legacy temporary inputs), deriving its expected metadata/inventory and
checking every delivered file's SHA-256. An intact match does not rasterize or
rewrite files. A changed input/builder uses its new revision; a missing, corrupt or
mismatched delivery is rebuilt for that asset. There is no separate cache registry.
Admission copies only consumed inputs and the checked prepared delivery, verifies
the copied hashes, rebases delivery paths and retains the exact revision. It refuses to
overwrite existing source; revisions to an existing admitted asset are deliberate
in-place edits after securing useful old source. No artistic agreement is implied
by a passing schema/export check.
`admit-asset.py --asset FAMILY/ID [FAMILY/ID ...] --space-id UUID` also accepts an
explicit selected batch. It checks every destination and prepares every source
before copying, then publishes the complete bank catalogue once. Prepared exports
are transferred without another rasterization; an unprepared source is generated
once. Publication verifies/reuses unchanged bank deliveries and leaves an identical
catalogue untouched. An unexpected copy/build failure preserves partial authored
files for inspection; it does not
erase sources or promise a filesystem transaction.

Publication runs externally; GETs never repair missing source/deliveries.
Only the inventory's PNG/WAV/atlas ZIP files are served; manifests, source, logs and private
state are not public resources. The frontend finite inventory excludes all of them.

## Generated atlas package

Each asset revision contains `delivery.json` plus configuration-local PNG pages
(`base/default/atlas-0.png`, etc.). Its configuration preserves scale, animation
steps and equipment metadata. Each frame retains `width`, `height`, `pivot` and
optional `socket`, with `path`, `rect:[x,y,width,height]` and `offset:[x,y]` locating
its cropped pixels in the page and original frame respectively. Coordinates use
top-left pixels; rotations are not used. Paths in delivery.json are relative to
that file, with no temporary source or workstation dependency.

The deterministic packer retains all nonzero alpha, deduplicates identical trimmed
pixels, adds two pixels of edge extrusion and uses pages at most 4096 x 4096.
Completely transparent frames use a 1 x 1 transparent cell. Oversized single frames
are refused; additional pages handle capacity overflow. Actual page dimensions
fit the used rectangles (rounded to four pixels), without forced power-of-two size.
The private asset-manifest.json additionally hashes source and output inventories.
The viewer API exposes frame metadata and PNG/WAV/atlas ZIP, not the private manifest
or source. Existing standalone-image proposals remain readable.

Each sprite revision also builds a deterministic `atlas.zip`, containing only
`delivery.json` and all configuration-local PNG pages at their relative paths.
No SVG, AI, private manifest or workstation path is included. The existing viewer
download action offers the displayed PNG or the whole asset's atlas + JSON ZIP.
ZIP GETs stream a published file; they never build/archive/rasterize on demand.
Generated ZIPs participate in checked delivery reuse but are not copied into Unity.

Unity installation accepts admitted bank source only and copies atlas textures
without resizing plus the generated JSON. It does not create a runtime animation
adapter, validate editor import, build a scene or claim console support.
