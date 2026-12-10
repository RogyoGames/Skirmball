# Development record — Git conventions and owner commands

- Branch and starting revision: `documentation/git-conventions`, based on `f71e5c1`.
- Current status: the documentation is ready for delivery on the dedicated branch. Integration into `main` is separate.

## Request, baseline and notifications

On 10 December 2026 the owner requested a root Git guide, a discoverable instruction for agents and a verified push to a dedicated branch. The starting revision was `f71e5c1` on `main`. The shared checkout contained pending Vestiaire and viewer changes. The documentation used its own worktree and the branch `documentation/git-conventions`.

## Design and testable behavior

[GIT.md](../../GIT.md) defines English branch and commit names, full-word change types and an open vocabulary for scopes. It defines the French instructions for a new branch, preparation, status, comparison with main, synchronization and immediate push. The owner clarified that a quoted command can be a proposal for the guide. Branch and chantier are synonymous. Explicit branch names take precedence over the worktree default. The project [agent instructions](../../AGENTS.md) lead to the guide.

The owner was notified of the separate worktree, the scope of the commit and the remote verification. Existing GitHub protection requires pull requests on main and applies to administrators. The change concerns the repository guide and its discovery only. It has no effect on game rules, protocol, executable packages or the deployed production centre.

## Work and decisions

The first push published `bec6279`. On 10 December the owner asked how the guide fits the existing template and requested one path for agents. The guide and manual previously presented separate sequences, and the guide left the record implicit. We resumed this branch and record for that clarification. [AGENTS.md](../../AGENTS.md) now sends the agent to the [change workflow](../development-manual.md#change-workflow). The manual owns the sequence, [GIT.md](../../GIT.md) owns command behavior, and the [template](template.md) holds the fields to fill in. This record exercises the form on the same change across pushes.

## Verification

The owner later added `git, chantier fusionné`. The command entry and merge receipt in [GIT.md](../../GIT.md#merge-receipt) specify the user-visible outcomes for a confirmed merge, an unverified merge and a blocked local return. This addition documents the command without invoking it.

All relative links in the guide, agent entry point and this record resolved. The command inventory contained the six French commands and the immediate push alias. The type table contained all seven agreed full-word types. Both example branch names passed `git check-ref-format --branch`. On the starting revision, `git rev-list --left-right --count origin/main...HEAD` returned zero missing and zero unique. The same comparison against its parent returned one missing and zero unique. The new branch was absent on GitHub before publication. These observations distinguish ancestry from publication.

The follow-up review traced new work, resumed work, read-only status, intermediate publication and closure through the four manual steps. All 88 relative links resolved, the workflow anchors led to the intended heading, and the five headings in this record matched the template. The six command names and the immediate push alias were preserved. The change affects Markdown instructions only, so game builds, network fixtures and hardware measurements are inapplicable.

## Delivery and reopening

The first published commit matched the local tip on GitHub and was one commit ahead of `main` with none missing. Each push receipt belongs in the conversation. The current record revision can be identified with `git log -1 -- documentation/feature-records/git-conventions.md`. Reopen the record if following the documented steps for the same change leads an agent to start a second record, treat a push as completion, or edit the tree during a status request.
