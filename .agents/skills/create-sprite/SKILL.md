---
name: create-sprite
description: Create or revise Skirmball 2D arena art, characters, equipment or effects as inspectable sprite source. Use for visible art, alongside asset-production.
---

# Create a sprite

Read documentation/contracts/art-direction.md and the user's current visual brief.
For characters in the accepted native Illustrator style, also use the active
create-character skill and documentation/contracts/character-production.md. Its animation
and equipment metadata uses this same common sprite pipeline.
Editable vector drawing is the accepted production direction: exaggerated shapes,
smooth curves and strong contrasts. Representative artwork remains exploratory;
do not invent a final style from the tools' frame format.
Use a concrete intended action and smallest cooperative screen size to guide
silhouette, detail and scale.

Retain SVG as the editable source of vector-authored assets. The common constructor
currently supports SVG/PNG/WebP. AI belongs only to temporary studies. Optimize SVG
source and lightweight JSON instead of repeating expanded shapes for every frame
or palette. The common build produces compact trimmed raster atlases per asset,
with original-frame offsets/pivots preserved in delivery.json. For multi-frame SVG,
use one drawings.svg with shared definitions and named nested SVG viewports selected
by each frame's `element`. The common compact-sprite-source.py helper converts
expanded drawings and checks exact pixel equivalence. Its optional --visual mode
optimizes the supported solid-path profile with bounded per-frame/palette checks;
inspect the actual result before source replacement. Apply the static SVG profile:
explicit raster dimensions, paths/shapes, presentation attributes and local refs;
outline lettering and avoid CSS/fonts/external resources. Verify raster edges at
the selected resolution. Admission consumes/preserves native SVG; never replace it
with a PNG-only derivative. SVG paint palettes resolve before rasterization.

Use explicit named frames, normalized top-left pivots and pixelsPerUnit. A sheet
may use per-frame pixel rects. Vector authoring does not establish a particular
piece assembly, six directions, animation rig or meshed character. Preserve useful
nonreconstructible references without confusing them with the admitted source.

Review alpha against light/dark/checker backgrounds, smooth edges at game scale,
coherent pivots and proportions across related assets. When recoloring, the current
palette operation replaces exact RGB roles and preserves alpha; it does not repair
antialiased near-color fringes. Resolve that in source before proliferating colors.

Apply asset-production for publication, exact remarks, admission and cleanup.
Boats/planes are asset categories here; producing a sprite does not implement
buoyancy, flight or altitude gameplay.
