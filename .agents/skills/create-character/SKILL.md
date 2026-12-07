---
name: create-character
description: Create or revise ILS true-top-down cartoon characters in native Illustrator, export their authored animation frames and attachment sockets, and publish reviewable proposals in the existing 2D Viewer. Use for the ILS crew, alongside asset-production.
---

# ILS character production

Read the user's current brief, HANDOFF.md and
[the character contract](../../../documentation/character-production.md).
The current numbered briefs and source locations are in
[the cast document](../../../documentation/iron-live-shutout.md); read it when
revising these characters rather than inferring approval from their publication.
Use the active local asset-production skill for proposal preparation, publication,
revision, remarks and admission. The current character reference is the accepted
v15 ginger human and modular held-equipment composition. A reference is not proof
that another silhouette or motion is validated.

## Source ownership

The user clarified that .ai documents are temporary studies, not bank/Git source.
The durable drawing recipe is optimized SVG plus lightweight JSON for animation,
palette, pivots and sockets. Factor repeated vector data without losing unique
whole-body frame contours or manual corrections. Build a trimmed raster atlas
package and its delivery JSON from these sources; preserve original-frame offsets
and attachment alignment. No atlas/PNG or generated authoring document belongs in Git.

The shared exporter captures saved native paths into owned work, then factors
repeated geometry into drawings.svg and verifies every resolved frame's pixels.
Default export uses the bounded visual optimizer, preserving strokes and elbow
creases; --exact retains the exact compactor for unsupported SVG profiles or
pixel-identical ingestion. Visual checks and actual inspection are both required.
Admitted source lives at assets-bank/assets/characters/<id>.
Only optimized SVG/JSON becomes source. Its export-map receipt stays in owned work;
the AI stays in the study space. The bank builder and admission reject AI inputs.
For existing expanded SVG sources, use the common compact-sprite-source.py helper;
neither it nor the native exporter silently overwrites/adopts a candidate.

## Authoring

- Identify a numbered character, its silhouette, palette and required actions.
  Use `characters/soldier-01` and
  French display labels without personal names. Discovery tags belong in the
  organization index; they do not generate animations or gameplay behavior.
- Work in native Illustrator: one animation row, one artboard per frame. Keep
  a whole coherent body contour per drawing, internal elbow creases and native
  editable paths. Maintain the strict overhead view, thick material-colored
  contours and simple shapes. Preserve the user's saved/unsaved manual work.
- Start from the accepted reference for human proportions and motion. Change the
  actual silhouette when the brief requires it; do not treat a palette swap as a
  new character. Keep recolors as semantic palettes. Helmets, vests and backpacks
  need silhouette and occlusion review across the actual poses. For the initial
  soldier trial they belong to its authored frame art; runtime interchangeable
  clothing is not an established capability.
- Keep held weapons/cargo outside character frames. The pose owns a compatible
  socket; the equipment asset owns its pivot and useful points such as muzzle.
  Use the accepted above-character composition, checking face clearance and hands.

For authored vector sheets, `scripts/import-sheet.py --plan <sheet.json> --space-id
<UUID>` imports native paths, creates artboards/row layers, adds frame notes, and
saves/reopens a new PDF-compatible AI. It refuses an existing output. The plan
and SVG belong to the owned space; see the character contract for its fields.

## Export and inspect

The saved `.ai` is the temporary editable study master. `scripts/export-character.py` reads actual
native Illustrator paths and metadata, preserves the master, and emits SVG plus
the common asset descriptor. It does not create or repair drawings. Read the
contract for the native notes and supported path profile before using the helper.
The output is compact SVG/JSON; native export provenance stays outside the source.
For a new proposal, with absolute paths and the owned space id:

```text
python -B <skill>/scripts/export-character.py --ai <saved.ai> --asset characters/soldier-01 --name "Soldat 1" --space-id <UUID> --pixels-per-unit 160
```

`--accessories` imports the existing v15 box/pistol/rifle boards as separate props
once. It is a reference migration option, not a requirement to duplicate equipment
for every character. Existing source is not silently overwritten.
For a PDF-compatible saved master, `--pdf-vectors` exports the actual native PDF
artboards with PyMuPDF 1.28.2 while Illustrator supplies/checks the native metadata.
Use `--pymupdf-root <package-directory>` when that pinned package is outside the
Python path. Check the resulting SVG against native pages before publication.
Use `--staging` to prepare a revised saved master under the same owned space's
work/character-export/staging/<asset-id>. Compare it against current source before
deliberately replacing the candidate's files; preserve its palette/variant choices.

Prepare and register through the common pipeline. Inspect the proposal in the
maintained Production Board: every clip, held pose, loop seam, cadence, silhouette,
small game-sized view, attachment and both light/dark backgrounds. Compare motion
with the accepted reference; authored timing and spatial foot travel are separate
checks. Never infer constant frame rate from a count or force 24 fps on all clips.

Use frozen notes with exact revision, clip/frame and equipment context. Correct
the Illustrator master first; re-export before re-registering. Secure any useful
prior native source before revision and retain the current work-directory export receipt. A changed
master or SVG invalidates its old export relationship.

Report which characters/actions were actually inspected and which remain proposed.
Schema checks, browser inspection and user artistic approval are different. Do not
silently admit, install in Unity, implement gameplay or create another viewer.
