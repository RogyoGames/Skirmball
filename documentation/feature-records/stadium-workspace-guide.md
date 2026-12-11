# Development record — Stadium workspace guide

Started on `feature/locker-room-stadium-guide-and-project-naming` at `71d12e4`.

## Request, baseline and notifications

The owner asked to publish the pending local guide revisions on the same branch as the locker room and naming changes. Pull request 2 had already corrected the Stadium layout link.

## Design and testable behavior

The [production centre guide](../../assets-bank/viewer/README.md) describes the available Stadium authoring controls, lighting and kickoff rehearsal.

## Work and decisions

Carry the authored guide revisions together with the merged Stadium layout target.

## Verification

`ball-stadium-layout.mjs` passed 288 court layouts. `stadium-goal-net.mjs` passed 24 rehearsal shots and two narrow live strikes. `stadium-play-check.mjs` passed in the staged viewer on Chrome Headless Shell, covering both formats, covers, protected camps, both scoring ends, centre ejection and first-touch priority.

The broader `stadium-workspace-check.mjs` stopped at its goal-arc assertion on desktop and mobile. The staged candidate and the clean `71d12e4` control both produced 14 segments where the fixture expects 12. The comparison used the same browser and fixture method. This guide change carries no adjustment to the goal-arc drawing or test expectation.

## Delivery and reopening

Publish the guide with the requested branch. The goal-arc assertion remains open as a separate Stadium verification issue.
