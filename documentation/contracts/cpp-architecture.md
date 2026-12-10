# Production C++ for Skirmball

This contract belongs to the [Skirmball development manual](../development-manual.md), the project entry point for « lis le manuel de développement ». Use it for feature implementation, tests, network acceptance and change records.

The offline game, online client and authoritative server ship from one codebase on main. A platform fix and its regression test land together. Release tags identify the exact sources used for a submission. A short-lived release branch can carry a correction while a candidate is in certification.

Shared rule angles and decay use `MatchMath.h`. Its small-angle paths make repeated movement updates comparable across the Windows and Linux math libraries. Preserve the threshold, coefficient precision and final conversion when changing those paths. The packaged exhibition checks both a 120 Hz match-state signature and an independently stepped 60 Hz referee signature. For an intentional rule change, review the first differing event against the agreed rule and record independently justified expected values before updating the fixture. A signature covers only the channels listed in the exhibition trace. Test visual and input changes through their owning systems.

## Files and ownership

Organize unreal/Source/Skirmball by gameplay responsibility. Keep a domain type beside its implementation. Use a matching PascalCase .h and .cpp name with a descriptive noun. Put implementation-only classes under Private. Export a type under Public only when another module needs its interface. Add a module when there is a concrete dependency or build boundary, including platform SDK calls. Keep Build.cs and Target.cs limited to compilation decisions. Product targets are Game, Editor and Server. Package Windows once per required distribution profile, the Xbox Series family, PS5 and the Linux server into their respective builds directories.

Give each state transition a single owner. A controller translates a physical gesture into a seat command. Simulation checks whether a carrier can release the ball. Network code identifies a command and carries the confirmed outcome. Presentation selects the animation and plays it once. Offline play invokes the same simulation from local commands. Keep cosmetics, icon atlases, HUD and controller detection out of authoritative rules. A new mechanic must name its owner, persisted state and externally observable outcome.

## Naming and readability

Follow Epic conventions for reflected and native engine types, PascalCase for methods and variables, b for boolean members, A for actors, U for objects, E for enumerations and F for ordinary native engine types. Include units for ambiguous measurements such as ElapsedSeconds, RadiusMeters and ServerTick. Name commands for intent and methods for the operation. Keep public behavior first, private state last. Prefer one primary type per file and cohesive objects over dispatch classes or miscellaneous helpers. Use explicit method boundaries, whitespace between independent steps and braces for control flow. A reader should be able to trace acquisition, release and confirmation without following unrelated classes.

### File and function style

Apply one reading order across owned C++. Start each implementation with the declaring header and its direct dependencies. Keep a reflected header’s `.generated.h` as its last include. Put file-local helpers close to their caller, keep related definitions in declaration order, and separate distinct operations with a blank line. Lead a type with its public behavior and keep invariants and owned state together in its private section.

Use four spaces, LF, Allman braces, a 120-column layout and type-bound references and pointers (`const FSeatSample& Input`). Give each state change its own statement, use braces even for a single branch, and split a compound condition at the decisions a reader can name. Use the same domain word for the same concept in rules, transport, presentation and tests. Distinguish a seat from a connection and a gameplay step from a referee tick. Prefer a short straight-line implementation. Add a type, abstraction, cache or buffer when a concrete responsibility or measurement justifies it. Comments explain timing, units, invariants or an otherwise surprising decision.

Use the [C++ formatter](../../unreal/Source/.clang-format) on owned runtime and native test code. From the project root, check new files in full with `clang-format --style=file:unreal/Source/.clang-format --dry-run --Werror <file.cpp>` (validated with 19.1.5). For an existing file, check each changed range with `--lines=START:END` and review the surrounding function. Apply the same rules to headers. Generated output and third-party source follow their owners. Review the diff for ownership, names, lifetime, step order and performance after formatting. Resolve every deviation before delivery. A change to this convention goes through the manual’s change process.

## State, memory and time

Construct valid objects and keep mutations behind operations that enforce their invariants. Use values and RAII for native state. Follow Unreal object ownership for reflected references, weak references for lifetime-independent observers and explicit cancellation for outstanding asynchronous callbacks. Validate filesystem, network and serializer input at its boundary. Distinguish invalid configuration from ordinary refused gameplay actions. Keep UI or storefront conditionals inside the component or adapter responsible for the difference.

Advance authoritative rules in fixed steps. A network tick limit controls engine pacing and must be measured independently of simulation steps. Express short input edges and timestamps independently of display frames. Preallocate bounded collections for recurring shots and commands when profiling demonstrates a need. Tie identifiers to match or seat lifetimes. Rejoining a seat must not confer control over another seat. Apply duplicate commands once, handle a stale connection explicitly and retain sequence information for replay.

Compile shared match rules and client prediction with precise floating-point semantics. The Skirmball module sets UnrealBuildTool's `FPSemanticsMode.Precise`. The standalone harness requests `/fp:precise` on MSVC and disables contraction on GCC and Clang. Preserve the reference units and operation order across interpolation, recoil, normalization and ball contacts. Verify affected short fixtures against the agreed event sequence and the accepted Unreal build. Run `Skirmball.Reference.Exhibition` inside the packaged Windows game and the packaged Linux referee to catch compiler and math-library differences that a standalone build can miss. Record the first divergent event as well as the final score.

The module's private precompiled header contains CoreMinimal. Each renderer translation unit includes the engine declarations it uses directly. Keep UObject reference types and texture-resource conversions explicit in their owning header or implementation so separate Windows and Linux builds compile the same sources.

## UI, stores and profiles

Match preparation, results and the in-game roster share the three Barlow faces in `UMatchFonts`. The client game instance owns the font cache. Slate and Canvas consume the same font assets and pixel-to-point conversion. The local seat uses upright Condensed Bold on the result sheet and ExtraBold Italic beside player health. Snap Canvas text anchors in physical pixels so a centred line can sample its atlas without filtering neighbouring texels. The dedicated server has no UI font cache.

Use logical actions for controls. Resolve the actual binding, local player's focus owner and controller family separately. Resolve a mouse click and a focused gamepad activation to the same button action. Render prompts per seat. Keep time-critical input independent of textures, layout and animation. Handle storefront identity, invitations, suspend/resume and permissions behind narrow integrations. Store-specific settings and packaging profiles remain versioned independently of generated artifacts.

## Authoritative state and visible effects

A replicated interval has a single referee tick and a complete set of values for that tick. Consumers must never see a partially updated frame. Commands carry continuous axes separately from one-shot input edges. Redundant command history and acknowledgement identify a physical action across retransmissions. Timers, absorption, recovery and returned projectiles are referee decisions. The clients select the bank artwork, layer, orientation, colour and animation time from that state. Use the original rig as soon as the field is presented on screen.

The authoritative match advances the authored gait history on the 120 Hz rules clock. Evaluate a hand, weapon or equipment outlet only when a game rule reads that socket. The dedicated target uses the same rig and fixed-step rules as the local game. It requires no sprite textures or graphics device. An owning client can reuse a predicted pose across camera, reticle and drawing requests for the same input sequence and authority state. Discard its prediction after reconciliation.

Keep three clocks explicit in presentation code. The local input drives the owner's first movement and dash trail. Received ball, charge, possession and combat transitions follow the confirmed referee timeline. A separate bounded gait clock can animate an opponent while the network is late. Protocol 21 adds the observed samples immediately before and after ball phase changes over the prior 31 ticks, alongside seven dense recent samples. A newer packet may repair a previously missed pass before it plays. Never synthesize a confirmed catch, hit or goal to fill a gap.

## Review and delivery

Every feature change describes its input, output, failure case and a way to replay it. Check mappings on at least two input families, offline and network paths when shared rules change, and the dedicated target for accidental rendering dependencies. Run a focused gameplay test, build and launch the affected targets. Record the commit, toolchain, hardware, workload, clock source and result for performance claims.

[Epic C++ standard](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine) · [Unreal modules](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-modules)
