# QuickJS-NG

The match authority evaluates Skirmball's authored Challenger geometry using QuickJS-NG commit `6a9fe9af5ca0bf7c49ae697edef44864272317d1`. The client drawing worker uses the same revision. The match evaluator loads a local, staged program with the hand and muzzle geometry. It has no graphics, filesystem or networking bindings. The MIT notice ships with the game and referee.

The public header is the upstream `quickjs.h`. On Windows, configure the [upstream source](https://github.com/quickjs-ng/quickjs/tree/6a9fe9af5ca0bf7c49ae697edef44864272317d1) with CMake and the x64 MSVC generator, build target `qjs` in Release, and copy `qjs.lib` into `Win64`. On Linux, run `bash tools/build-pose-vm-linux.sh /absolute/path/to/quickjs` from the repository root. It builds the five core C translation units against the same x86_64 sysroot as the Unreal server. An SDK installation elsewhere can be selected with `UE_LINUX_SDK`.

Generate the two Skirmball programs with `node tools/art/bundle-challenger.mjs` and check them with `--check`. The game owns one runtime per active round authority and keeps separate animation histories for each Challenger.
