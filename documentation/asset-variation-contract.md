# Asset variation contract

A source owns its base appearance plus supported compact variants and colors.
Selection identity is variant/color; base/default are reserved built-in IDs.
Families without meaningful variation need no extra directories.

For the clarified lightweight SVG/JSON protocol, repeated vector drawing data should
be factored into optimized SVG groups/references and explicit shared bank inputs
where useful. Unique drawn variations remain authored geometry. The common builder
resolves named SVG frame viewports and generates trimmed raster atlases per resolved
configuration. Sharing within an SVG is supported; external shared-file resolution
remains unsupported. The rules below do not authorize duplicating all drawings for
a palette or storing AI in Git.

variant.json may override frames, pixelsPerUnit, sounds, animations, attachment and display name.
Object overrides merge recursively; lists/scalars replace and null removes.
Identity, family and kind remain owned by asset.json. Variants cannot reference
another asset or generated output.

color.json contains only palette and optional display name. Keys must already
exist in the base semantic palette. Values are #RRGGBB; geometry, scale, frames,
pivots, audio and gameplay behavior do not belong to colors.

SVG palettes replace exact fill/stroke/stop-color #RRGGBB presentation attributes
before rasterization, including antialiased edges. One vector drawing remains the
source for all color selections; no duplicated drawing per color is required.
The PNG/WebP implementation replaces exact source RGB palette values while
preserving alpha. It does not promise recoloring of antialiased near-color pixels,
lighting or arbitrary photographs. Choose suitable source regions or explicit
frames; do not hide poor edges by duplicating the whole asset. Palette/art technique
should be established with the first style study before a production fleet.

All variant/color combinations are explicit prepared configurations. Changing
catalogue paths/tags or the current viewer selection never changes fabrication.
