# Development record — locker room browser study

Started on `feature/locker-room-stadium-guide-and-project-naming` at `71d12e4`.

## Request, baseline and notifications

The owner asked to gather and publish the pending local Skirmball changes. The locker room study already existed in the shared checkout. Its browser workspace, integration, WASM adapter, test and user guide form one change. The shared checkout also held separate Stadium guide and project naming edits.

## Design and testable behavior

The production centre opens the study at `#vestiaire`. It uses the portable match rules and the authored Challenger rig through its browser adapter. Each seat owns its equipment and offers. The [study guide](../vestiaire-workspace.md) describes the preparation, independent purchases, replay and reload scenarios. The Unreal gameplay sources and protocol are outside the study.

## Work and decisions

Copied the existing study to the dedicated worktree. The change includes the viewer navigation and inventory builder, the browser workspace and the portable rules adapter, its existing test, the study guide and the handoff. The Git whitespace check identified a trailing space in the C++ adapter and a terminal blank line in the build script. Both were removed.

## Verification

`ty check` passed for `assets-bank/tools/build_viewer.py` and `assets-bank/tools/production/vestiaire.py`. The staged viewer build created a fresh `match.wasm` with WASI SDK 25 and wrote an inventory of 130 files. The existing `vestiaire-check.mjs` passed on the loopback fixture in Chrome Headless Shell with software rasterization. It verified the four-seat HUD and separate balances, purchases and refusal, focus, replay and reload, gate entry and exit, use of all ten items and AI ball play.

## Delivery and reopening

The branch contains source, tests and documentation. The generated viewer and WASM remain in ignored build locations. The verification applies to the staged browser fixture. Deployment and gameplay integration have their own acceptance paths.
