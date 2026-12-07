# Production C++ for Skirmball

The offline game, online client and authoritative server ship from one codebase on main. A platform fix and its regression test land together. Release tags identify the exact sources used for a submission. A short-lived release branch can carry a correction while a candidate is in certification.

## Files and ownership

Organize unreal/Source/Skirmball by gameplay responsibility. Keep a domain type beside its implementation. Use a matching PascalCase .h and .cpp name with a descriptive noun. Put implementation-only classes under Private. Export a type under Public only when another module needs its interface. Add a module when there is a concrete dependency or build boundary, including platform SDK calls. Keep Build.cs and Target.cs limited to compilation decisions. Product targets are Game, Editor and Server. Package Windows once per required distribution profile, the Xbox Series family, PS5 and the Linux server into their respective builds directories.

Give each state transition a single owner. A controller translates a physical gesture into a seat command. Simulation checks whether a carrier can release the ball. Network code identifies a command and carries the confirmed outcome. Presentation selects the animation and plays it once. Offline play invokes the same simulation from local commands. Keep cosmetics, icon atlases, HUD and controller detection out of authoritative rules. A new mechanic must name its owner, persisted state and externally observable outcome.

## Naming and readability

Follow Epic conventions for reflected and native engine types, PascalCase for methods and variables, b for boolean members, A for actors, U for objects, E for enumerations and F for ordinary native engine types. Include units for ambiguous measurements such as ElapsedSeconds, RadiusMeters and ServerTick. Name commands for intent and methods for the operation. Keep public behavior first, private state last. Prefer one primary type per file and cohesive objects over dispatch classes or miscellaneous helpers. Use explicit method boundaries, whitespace between independent steps and braces for control flow. A reader should be able to trace acquisition, release and confirmation without following unrelated classes.

## State, memory and time

Construct valid objects and keep mutations behind operations that enforce their invariants. Use values and RAII for native state. Follow Unreal object ownership for reflected references, weak references for lifetime-independent observers and explicit cancellation for outstanding asynchronous callbacks. Validate filesystem, network and serializer input at its boundary. Distinguish invalid configuration from ordinary refused gameplay actions. Keep UI or storefront conditionals inside the component or adapter responsible for the difference.

Advance authoritative rules in fixed steps. A network tick limit controls engine pacing and must be measured independently of simulation steps. Express short input edges and timestamps independently of display frames. Preallocate bounded collections for recurring shots and commands when profiling demonstrates a need. Tie identifiers to match or seat lifetimes. Rejoining a seat must not confer control over another seat. Apply duplicate commands once, handle a stale connection explicitly and retain sequence information for replay.

## UI, stores and profiles

Use logical actions for controls. Resolve the actual binding, local player's focus owner and controller family separately. Resolve a mouse click and a focused gamepad activation to the same button action. Render prompts per seat. Keep time-critical input independent of textures, layout and animation. Handle storefront identity, invitations, suspend/resume and permissions behind narrow integrations. Store-specific settings and packaging profiles remain versioned independently of generated artifacts.

## Authoritative state and visible effects

A replicated interval has a single referee tick and a complete set of values for that tick. Consumers must never see a partially updated frame. Commands carry continuous axes separately from one-shot input edges. Redundant command history and acknowledgement identify a physical action across retransmissions. Timers, absorption, recovery and returned projectiles are referee decisions. The clients select the bank artwork, layer, orientation, colour and animation time from that state. Use the original rig as soon as the field is presented on screen.

## Review and delivery

Every feature change describes its input, output, failure case and a way to replay it. Check mappings on at least two input families, offline and network paths when shared rules change, and the dedicated target for accidental rendering dependencies. Run a focused gameplay test, build and launch the affected targets. Record the commit, toolchain, hardware, workload, clock source and result for performance claims.

[Epic C++ standard](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine) · [Unreal modules](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-modules)
