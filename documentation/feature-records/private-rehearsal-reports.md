# Development record — private developer rehearsal reports

Started on `documentation/private-rehearsal-reports` at `f4753d7`. The updated procedure and local archive were verified.

## Request, baseline and notifications

On 11 December 2026, the owner requested an ignored local directory for developer rehearsal reports and asked for the procedure to require writing them there. The shared checkout already contained unrelated project instructions and Vestiaire changes. This change uses a separate worktree.

## Design and testable behavior

The [developer onboarding contract](../contracts/developer-onboarding.md) governs the examiner's report. A rehearsal has one private Markdown report in the canonical project's `local/validation/developer-rehearsals/` directory, which the root Git ignore file already covers. Repository changes to the procedure use the normal [development workflow](../development-manual.md#change-workflow).

## Work and decisions

The new location keeps the reports with local verification evidence. Updated the root agent instructions, development manual and onboarding contract. Moved the untracked assessment, archived the standalone assessment from the branch and extracted the assessment section from the production documentation record. Preserved the workflow verification summary in that record. Rebased relative links in the three archived documents and verified the content through the inverse link transformation before removing the old working copies.

## Verification

`git check-ignore -v` confirmed that the root `/local/` rule excludes all three reports. A read-only check resolved 103 relative links across the changes and archive, including the companion Stadium link fix. The production wiki reader loaded 57 articles and exposed the updated procedure. The index hash of the shared checkout matched its starting value. This documentation change required no product build or match.

## Delivery and reopening

The owner asked for publication on a dedicated branch and will report the merge. The branch carries the procedure and this work record. The local archive retains the reports. Reopen this record if a rehearsal produces a report under the tracked documentation tree or if the archive leaves the ignored local tree.
