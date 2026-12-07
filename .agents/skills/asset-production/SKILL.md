---
name: asset-production
description: Prepare, publish, revise or admit Skirmball 2D asset proposals and requested Unity copies through the common bank pipeline. Use with create-sprite or create-audio for visible/audio content.
---

# Skirmball asset production

Read documentation/asset-production-contract.md, asset-variation-contract.md,
asset-visual-review.md and the relevant family skill. Read the existing source
before extending it. Do not inherit legacy meshing or character assembly rules.

Run tools with absolute paths from C:/Users/user/Desktop/Skirmball. Create/reuse one
temporary space through temporary-tool/create-temporary-space.py --purpose TEXT.
Author candidates at tmp/<space-id>/sources/<family>/<asset>/asset.json with their
consumed images/sounds and compact selections.

For drawn 2D assets, apply the clarified SVG/JSON source boundary in the production
contract: keep AI only in temporary study/editing spaces; version optimized vector
drawings and lightweight metadata. The common build generates trimmed PNG atlas
packages and delivery.json. Use compact-sprite-source.py --source ABSOLUTE_DIRECTORY
--space-id UUID to ingest expanded SVG; the tool verifies exact pixels and refuses
overwrite. Add --visual for the supported solid-path optimizer with mandatory
bounded pixel checks on every frame/palette; review the difference report and real
viewer before replacing source. This mode does not promise identical pixels.
Bank source lives at assets-bank/assets/<family>/<id>; logical IDs stay family/id.
Generated atlas.zip contains portable delivery JSON and PNG pages and is offered
by the viewer download action. AI is accepted only for legacy temporary provenance checks, never bank
build/admission. Preserve useful native studies outside the source and compare
reconstructed frames, timings and equipment before replacing accepted source.

- Prepare: python -B assets-bank/tools/build_assets.py --asset FAMILY/ID --space-id UUID.
- Publish/update the same proposal: python -B assets-bank/tools/register-temporary-asset.py
  --asset FAMILY/ID --space-id UUID.
- Read exact notes: python -B assets-bank/tools/viewer-remarks.py list --asset FAMILY/ID.
- Inspect the actual whole image, alpha edges, scale and selected appearances in
  the sole Production Board. Compare intended game-sized views. A valid export
  does not establish artistic approval.
- Admission within the user's authorized scope: python -B assets-bank/tools/admit-asset.py
  --asset FAMILY/ID [FAMILY/ID ...] --space-id UUID. Pass the approved selection as
  one batch; it transfers checked prepared exports and publishes the catalogue once.
  This creates new bank sources and refuses overwrite. Revise an existing admitted
  source deliberately in place after preserving useful source; prepare it without --space-id.
- After external bank source/metadata changes, publish-viewer-catalog.py prepares
  and atomically publishes the bank index. Preparation verifies/reuses intact
  deliveries; source changes or damaged exports trigger generation for that asset.
  No browser GET rebuilds content.
- Unity installation only when requested: install-asset.py --asset FAMILY/ID, or
  install-bank.py for unity/bank-selection.json. Never install a proposal.
- After securing corrections, remove only the exact processed note using
  viewer-remarks.py delete --id UUID --version N. A conflict preserves newer edits.
- Secure useful source, close owned inspection processes and delete the whole
  scratch space with delete-temporary-space.py --id UUID when finished.

The commands above are relative examples for readability; tool calls must expand
their script paths to the canonical absolute root. No per-task viewer/server,
acceptance registry, copied asset per palette or source dependency on builds.
