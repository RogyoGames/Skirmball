# Skirmball handoff

The maintained project is C:/Users/user/Desktop/Skirmball. Work on local Git main. The game repository is independent of the private Unreal Engine source checkout. The previous Unity project is a read-only reference. The ball-design investigation has its own owner.

## Where to start

- [Production centre](https://apps.d.ewspace.in/skirmball-centre-de-production/#levels) and [operating guide](assets-bank/viewer/README.md)
- [Rules](documentation/game-rules.md), [C++ contract](documentation/cpp-architecture.md), [launch and online strategy](documentation/launch-and-online-play.md), [porting research](documentation/skirmball-online-readiness.md)
- [Verification results and open work](documentation/delivery-verification.md) and [acceptance scenarios](documentation/verification.md) and [animation reference](documentation/animation-reference.md). Track each gameplay and presentation family against [the Unity parity inventory](documentation/unity-parity.md)
- Project-owned source in unreal/Source, cooked player resources in unreal/Content/StadiumMedia, and editable artwork in assets-bank. The project keeps the copied Unity/Graphite artwork metadata for comparison. Generated builds and private workspaces stay outside Git.

## Build and run

On Windows run tools/package.ps1 with a profile, configuration and distinct build identifier. Windows packaging prepares the pinned SDL 3.4.22 controller SDK in local/toolchains and includes the runtime DLL and license beside the executable. For a first direct IDE build, run tools/setup-windows-gamepad.ps1. The Windows input module routes controller events to Unreal platform users. The Ubuntu referee has no SDL gamepad dependency. The distributable executable is Skirmball.exe under builds/game/windows/local/Development/<build identifier>. The local game opens on match preparation. Enter or Start begins the configured round. Escape ends it and restores preparation. Start pauses or resumes local play. Connected clients cannot reset the referee through their local menu. Use the actual binary under Skirmball/Binaries/Win64 for process-scoped automated captures. The main store profiles keep separate output paths. Xbox and PS5 require their partner platform integration and devkits.

Run tools/build-linux-server.sh in the Ubuntu-26.04 WSL distribution. The pinned source engine is in the distribution's user cache. Skirmball source and build scripts are owned by this project. The tool syncs those sources onto the Linux filesystem for compilation. Keep the engine's private source, object files and runtime credentials outside Git. Build outputs live under builds/server.

Run the shared rule suite from tools/match-checks using CMake, followed by match-checks --benchmark for the isolated simulation cost. The multi-process lab uses node tools/verification/local-network.mjs and the Windows package. Arguments are the actual client binary, windows-listen or linux-dedicated, the staged native Linux executable (unused with a Windows host), network profile and optional team layout. For example, 00/11 means two clients with two seats each. Input acknowledgements and server ticks must advance for every human seat. For runtime acceptance, select verify-state, soak-state, verify-healing-events, verify-motion or verify-recovery as appropriate. The display modes and operator-authorized PresentMon capture are described in the acceptance scenarios. The report distinguishes successful network transport, rendered event evidence and remaining Unity parity. Inspect the result JSON and server/client logs under local/validation.

## Operational state

The last 1080p display trace measured 75.42 visible changes per second. After the shared-screen startup fix, a 45 s engine sample starting one minute into a 4v4 measured 68.38 FPS. Sustained 120 FPS remains open. These traces predate the correction of standard versus custom robot arrival intervals. See the delivery report for hardware, builds and test conditions.

The new production-centre publication uses its own authenticated URL, loopback service and local state. The asset bank, playable levels, wiki and proposals survived the move. Keep the Xbox glyph set in visual review until accepted. Do not equate imported art, passing component tests or a successful package with full sport parity, platform certification or sustained presentation at 120 FPS. Update the linked verification report with each measured result.
