# Development record — change name

Use this form at the record step of the [change workflow](../development-manual.md#change-workflow). Replace the prompts with observations from this change. Link to evidence under its existing owner and keep private data in its designated location.

- Branch and starting revision:
- Current status and remaining work:

## Request, baseline and notifications

- Request, owner, scope, expected outcome and acceptance conditions.
- Applicable package versions and contracts, and working-tree changes already present.
- Dated notification history with request, decisions reported during work, any proposed rule or scope change, explicit owner decision if required, and delivery notification. Record the affected rule and disposition. Leave an unanswered proposal pending.

## Design and testable behavior

- Existing owner, comparable shipped interaction, production entry point and files involved. For a test or a tool, identify its actual consumer.
- Stimulus and expected behavior for each seat or participant. Include edge cases, simultaneous actions, cancellation, reset and recovery.
- Authority, persistent state, owner anticipation, transmitted fields, peer playback and late-data behavior. Include units, ticks, identity, upper bounds and protocol impact.
- Expected ordinary and failure sequences, independently derived observations, applicable thresholds, scaling bounds and budgets. Mark each inapplicable dimension with its reason.

## Work and decisions

| Date or revision | Change, experiment or discovery | Files or artifacts | Decision, rationale and owner notification |
| --- | --- | --- | --- |
| | | | |

Record every affected path, including tests, project instructions, generated deliverables and records. Group related paths when the group lists them unambiguously. Keep negative results, discarded experiments, retries and accidental departures visible.

## Verification

| Check or scenario | Revision, setup, command and evidence | Expected | Observed, counts and limits | Disposition |
| --- | --- | --- | --- | --- |
| | | | | |

Include gameplay rule tests, local and couch input, owner and peer views, impaired and recovering links, visual/audio behavior, performance, protocol compatibility and affected packages as applicable. For a C++ change, record the formatter version and checked ranges, plus the semantic review of ownership, lifetime and clocks. Include the tested executable identities, hardware and display focus for timings, seat layout and routes for network work. Record every omitted or blocked check and why. Preserve the difference between a verified outcome, a responsible person's judgment, a pending check and a check outside this change.

## Delivery and reopening

- Actual outcome and scope accepted or pending. Revisions and artifact paths. The commit containing this completed record can be identified with `git log -1 -- <record-path>`.
- Remaining deviations, unresolved defects or limits. Name the observation that should reopen the work and the fixture that can reproduce it.
- Links to updated contracts, evidence, handoff and what the owner was told. Record any follow-up as a separate identified change.
