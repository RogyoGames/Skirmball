# Git conventions for Skirmball

Use a dedicated branch for each development objective. A branch can hold several commits and can be pushed several times. GitHub protects `main` and requires a pull request, including for administrators. Direct pushes to `main` are prohibited.

## Commands used by the owner

These are French instructions to the agent. **Branche** and **chantier** mean the same thing. Natural variants such as *préparation du chantier* and *push la branche* have the same effect as the corresponding commands below. Execute a command when the owner gives it as an instruction. When the owner is discussing, quoting or drafting the command, treat it as an example.

| Instruction | Expected action |
| --- | --- |
| `git, nouveau chantier` | Start a new dedicated branch for the stated objective. Use an objective already clear from the request. If it is missing, ask what the owner wants to work on. Choose the English branch name yourself. If a matching branch already exists, identify it and clarify whether to resume it or start a distinct objective. |
| `git, prépare le chantier` | Find and resume the branch for the agreed objective, or create it if needed. Report its name, base commit and worktree. Preparation alone authorizes setting up the branch. Implementation starts when the owner requests it. |
| `git, état du chantier` | Report the target branch, staged and unstaged changes, relevant untracked files, and commits awaiting push. Check its branch on GitHub. Give the remote tip and any commits missing locally, or say that the remote branch does not exist. |
| `git, vérifie si le chantier est à jour avec main` | Compare the local branch tip to the current GitHub `main`. Report how many commits from `main` are missing and how many commits belong only to the branch. Zero missing means the branch is up to date, even with commits of its own. |
| `git, synchronise le chantier avec main` | Bring the current GitHub `main` into the dedicated branch while preserving published history and local work. Report the resulting state or any unresolved conflict. Publication requires a push instruction. |
| `git, pousse le chantier` or `commit et push` | Act **now, in this turn**. Review the current work for that objective, commit its pending changes and push the dedicated branch. Push existing commits directly if there is nothing new to commit. Verify the remote commit and report the branch and commit identifier. If already published and unchanged, report that result. |

**Which branch?** An explicit branch name takes precedence. Otherwise, “the branch” means the current branch of the worktree used for this task. If the current checkout is on `main` or has a detached HEAD and an existing work branch is required, ask which branch to target. A request to create or prepare a branch can use the stated objective from either starting point. Identify the target branch in the reply.

**Which remote comparison?** Status compares the work branch with its own remote branch. The check against `main` answers a separate question. For example, a branch can be fully pushed and still be missing two commits from `main`. Use current remote information and identify any cached result if GitHub is unreachable. Both checks leave the working files, index and local branch tips unchanged.

## Naming branches and commits

Write branch names, commit titles and commit bodies **in English**. Use full words. Translate French interface labels when describing the work in Git. For example, the **Vestiaire** tab is the *locker room*.

| | Format | Example |
| --- | --- | --- |
| Branch | `<type>/<topic>` | `feature/locker-room-lab` |
| Commit | `<type>(<scope>): <action>` | `feature(locker-room): show the equipped item beside the offer` |
| Repository-wide commit, when a scope adds no information | `<type>: <action>` | `documentation: explain how to contribute to the project` |

Write the branch topic in lowercase with hyphens between words. Name the objective so someone browsing the branch list can recognize it. Start the commit action with an English imperative verb and describe the outcome. Aim for 72 characters or fewer for the whole title and omit the final period. Use an optional body to explain a decision or its consequences.

Use these **types** for both branches and commits. The branch type describes the overall objective. Each commit takes the type of its own change.

| Type | Primary purpose |
| --- | --- |
| `feature` | Add or extend a capability |
| `fix` | Correct behavior with an established expectation |
| `refactor` | Restructure code while preserving behavior |
| `performance` | Improve runtime or resource use |
| `test` | Add or improve verification |
| `documentation` | Update guides, rules or work records |
| `build` | Change compilation, dependencies, packaging or delivery tooling |

**Scopes are open vocabulary.** Ask “Which part of Skirmball does this commit affect?” Use one short English noun or noun phrase in lowercase, with hyphens between words. Choose the level at which the change makes sense to a reviewer. A purchase can touch input, the card and the player's balance and still have the single scope `locker-room`. A scrolling fix shared by every menu can use `menu-navigation`. Reuse familiar wording when it fits. A new scope can be used directly, without registration.

## Working and delivering

1. **Prepare the branch before editing.** Check the current branch, working tree and index. For a new branch, start from the current `origin/main` unless the owner specifies another base. Use a separate worktree when the existing checkout is occupied. Preserve other work, including changes already staged by someone else.
2. **Commit by objective.** The agent chooses the local commit boundaries. Keep a change and its regression test together when they are best reviewed together. Several commits for the same objective belong on the same branch. If a new objective would expand the agreed work, raise it with the owner.
3. **Review what will be published.** Stage the relevant paths or hunks explicitly. Read `git diff --cached`, run `git diff --cached --check` and apply the checks required by the [development manual](documentation/development-manual.md). Keep generated builds, credentials, private evidence and unrelated edits outside the commit.
4. **Push when authorized.** Use the exact branch and intended remote. A push request is an instruction to publish the current work, without waiting for another milestone or another confirmation. Compare the resulting GitHub branch tip with the local commit. If a check blocks publication or Git rejects the push, report the reason and what reached GitHub. Preserve remote history on divergence.
5. **Integrate separately.** Pushing publishes the branch and leaves it available for more commits. Merging into `main` requires separate authorization through a pull request. Release tags and certification branches follow the [project release policy](documentation/contracts/cpp-architecture.md).
