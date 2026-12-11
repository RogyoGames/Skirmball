# Development record — Stadium reference link

Started on `documentation/private-rehearsal-reports` at `f4753d7`. The corrected Stadium layout link was verified.

## Request, baseline and notifications

On 11 December 2026, the owner asked to repair the Stadium layout link and publish the fix on the dedicated documentation branch. The main worktree contains a separate draft of the production centre guide.

## Design and testable behavior

The ball court link in the [production centre guide](../../assets-bank/viewer/README.md) should open the Stadium layout section of the [court and equipment study](../studies/court-and-equipment.md#stadium-layout).

## Work and decisions

Changed the ball court link in the guide to use the exact Stadium layout heading in the court and equipment study. Left the existing draft in the shared worktree.

## Verification

A read-only link check resolved the target from `assets-bank/viewer/README.md` and matched its anchor to the `Stadium layout` heading. The guide diff contains one link substitution.

## Delivery and reopening

This correction affects a Markdown link. Gameplay, builds and the deployed site are outside the verification scope.
