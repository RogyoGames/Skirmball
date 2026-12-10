# Development record — Git conventions and owner commands

## Request and scope

On 10 December 2026 the owner requested a root Git guide, a discoverable instruction for agents and a verified push to a dedicated branch. The starting revision was `f71e5c1` on `main`. The shared checkout contained pending Vestiaire and viewer changes. The documentation used its own worktree and the branch `documentation/git-conventions`.

## Decisions

[GIT.md](../../GIT.md) defines English branch and commit names, full-word change types and an open vocabulary for scopes. It defines the French instructions for a new branch, preparation, status, comparison with main, synchronization and immediate push. The owner clarified that a quoted command can be a proposal for the guide. Branch and chantier are synonymous. Explicit branch names take precedence over the worktree default. The project [agent instructions](../../AGENTS.md) lead to the guide.

The owner was notified of the separate worktree, the scope of the commit and the remote verification. Existing GitHub protection requires pull requests on main and applies to administrators. The change concerns the repository guide and its discovery only. It has no effect on game rules, protocol, executable packages or the deployed production centre.

## Verification and delivery

All relative links in the guide, agent entry point and this record resolved. The command inventory contained the six French commands and the immediate push alias. The type table contained all seven agreed full-word types. Both example branch names passed `git check-ref-format --branch`. On the starting revision, `git rev-list --left-right --count origin/main...HEAD` returned zero missing and zero unique. The same comparison against its parent returned one missing and zero unique. The new branch was absent on GitHub before publication. These observations distinguish ancestry from publication.

The delivery check covers the staged path list, whitespace and comparison of the resulting commit with the live remote tip. The conversation carries the receipt. The commit containing this record can be found with `git log -1 -- documentation/feature-records/git-conventions.md`.
