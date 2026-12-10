# Development record — Skirmball development manual

## Request, baseline and notifications

On 10 December 2026 the owner requested one binding entry point for development of any Skirmball feature, including its tests. It must preserve the project’s C++ and filesystem conventions, the authority and presentation model, local/couch/online behavior and performance criteria. The owner specified notification and traceability for all changes and deviations. Baseline for this documentation change is local `main` at `dc0230c`. The accepted game is tagged `arena-178` at `a31f471`.

The owner was informed that the manual would be checked against the game sources, then that the confirmed ball clock and remote gait clock would be illustrated with the receive/shoot path. The stronger change-control and testing requirements were acknowledged during drafting. After writing the manual the owner was notified of two planned headless network checks. The completion message identifies the record, verified scope and local revision.

Unrelated existing work concerned the asset viewer build, its README, navigation and main script, the vestiaire workspace, its tools and tests, and an untracked root file named `0`. These paths are outside the manual change.

## Design and changes

| Files or artifacts | Decision and reason |
| --- | --- |
| [Development manual](../development-manual.md) | One reading path, with the binding C++ and verification chapters linked in context. Record the current protocol from its implementation. Trace a shipped possession and shot across layers. Label the owner's launch-pad scenario as hypothetical. |
| [Record template](template.md) and this record | Provide the same accounting of decisions, files, evidence, failed attempts, owner notifications and limits for product, test and documentation changes. |
| [Project instructions](../../AGENTS.md), [root README](../../README.md), [documentation index](../README.md), [handoff](../../HANDOFF.md) and [C++ contract](../contracts/cpp-architecture.md) | Map the French instruction to the canonical file from every normal development entry point. Preserve the specialized documents and the tag for the accepted game. |
| [Wiki registry](../../assets-bank/viewer/backend/wiki.py) | Append the manual as a searchable article group, retaining existing article identifiers and the initial article. The installed worker already reads the C++ chapter from disk. |
| Local network run directories under `local/validation` | Use the checked-in runner and staged game binaries to verify the command examples. Record result paths below. Builds, generated logs and administrative settings stay on the host. |

The manual separates established constants and measured outcomes from future feature decisions. It makes state ownership, conflict handling, input replay, outage recovery, scope-appropriate testing, independent observations and the meaning of the 120 FPS budget explicit. It changes no match rule, wire layout, client timing or performance tolerance. No rule exception was requested.

## Verification

- **Code and reference audit.** Compared the manual with the active rule and transport paths, remote history, renderer, named tests, module manifest, packaging scripts and recorded results. A read-only source check matched 33 implementation landmarks in 12 C++ files including the protocol version, send history, queue limit, hold timeout, ball history, gait reserve and HUD thresholds. Compared the eleven route names and action coverage with the existing verification guide.
- **Documentation navigation.** Resolved relative references and heading anchors from the manual, record template and project entry points on disk. A negative-control check verifies that a mistyped anchor is rejected. The complete record is also included in the final link pass.
- **Wiki integration.** `ty check assets-bank/viewer/backend/wiki.py` passed (ty 1.1.0). An isolated instance of the production HTTP handler on loopback returned 401 to an anonymous request and 200 with a disposable fixture credential. The response contained the overview and all nine manual sections and retained the existing verification and game-rules identifiers. Against the already running viewer, a read-only authenticated GET confirmed that its C++ chapter names the manual. The existing worker still has the preceding article list in memory. The new group is registered in the source and is available on its next normal reload. No shared service restart was performed for this repository delivery.
- **Inventory note.** An exploratory invocation of `git status --short --cached` returned a usage error. The index was checked with `git diff --cached --name-only`. No project state changed in that attempt.
- **Documented network commands.** Used the staged Arena-178 Windows Development clients and Ubuntu 26.04 referee on this PC, WSL loopback transport in mirrored mode, V8 enabled and link seed 7463. The first command below admitted two controllers on two connections into the default 4v4 roster. Each connection matched the server on 36 sampled states. The second admitted four seats on three connections in an exact 2v2. The couch connection matched 35 states and the two opposing connections matched 31 and 27. The degraded links reported 187 dropped datagrams in aggregate. The four measured command rates were 59.997–60.002 Hz. Both processes returned success and the clients and referee shut down. [Clean receipt](../../local/validation/linux-dedicated-clean-1796898710577/result.json) · [Mixed couch receipt](../../local/validation/linux-dedicated-pessimistic-1796898754487/result.json)

```powershell
# Use the staged executable paths in the development manual.
$env:SKIRMBALL_V8_RIG = '1'
$env:SKIRMBALL_WSL_LOOPBACK = '1'
$env:SKIRMBALL_LINK_SEED = '7463'
node tools/verification/local-network.mjs $client linux-dedicated $referee clean 0/1 verify-state
$env:SKIRMBALL_ROSTER_FROM_LAYOUT = '1'
node tools/verification/local-network.mjs $client linux-dedicated $referee pessimistic 00/1/1 verify-state
```

## Delivery and reopening

The canonical manual and work-record template are ready for use from the repository. The scope of the match checks is seat assignment, command cadence and sampled state agreement. They were headless input simulations. Physical controller feel, visual parity, frame delivery, store certification and console performance were outside this documentation change. No game binary was rebuilt. The template and manual require these checks when applicable to a subsequent feature.

Reopen the relevant chapter when a source constant, protocol version, lifecycle, package profile, acceptance budget or notification policy changes. Compare against the cited source and fixtures before changing the contract. The local documentation commit is identifiable with `git log -1 -- documentation/feature-records/development-manual.md`.
