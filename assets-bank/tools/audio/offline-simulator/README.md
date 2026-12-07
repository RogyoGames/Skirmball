# Offline engine recorder

Versioned production tool for recorded vehicle banks. It is outside Unity and
is not a runtime plugin. The public entry is the existing common constructor:

```powershell
python -X utf8 -B assets-bank/tools/install-bank.py
```

The installation command prepares the explicitly selected Bokaro voice without
publishing a catalogue. `Repository.build("audio/engine-sedan")` prepares all four
Sedan variants. The existing build_assets.py CLI additionally publishes the bank
and requires publication scope. Model `asset.json` and compact variants select the original script, RPM anchors,
startup pedal, lift RPM, explicit channel-order exceptions and retained PCM
reference hash. Shared
`assets-bank/shared/audio/engine-recording.json` owns capture/edit controls.
No local recording report, previous WAV, source reserve, archive or downloaded
executable is a build input. The audio phases are internal Python modules.

## Retained sources

- zabayone/open-engine-sim: 9abd876e8521a39ad3b423bf03a4b2325d4f8338;
  original core, scripting and headless renderer; MIT notice retained.
- ange-yaghi/simple-2d-constraint-solver:
  e009f4ff1c9c4c5874e865e893cdb62e208fb2b3; MIT notice retained.
- ange-yaghi/piranha: 432f0b122bb1663b686c553c7e7269300afac3bc;
  local parser/scanner and standard-filesystem compatibility. No LICENSE was
  present at this pinned commit; tool distribution clearance remains unresolved.

`assets/` retains original scripts/impulse responses and thin Bokaro/Dockson hosts.
The constructor fingerprints the selected script/import/response graph, simulator
sources, Python processing, protocol, dependency versions and compiler settings.
Changing an unrelated model script does not invalidate another voice.

## Compiler profiles and exact PCM

`assets-bank/tools/toolchain.json` pins CMake, MSVC toolset/compiler, Windows SDK,
Release and runtime libraries; requirements.txt pins the Python audio packages.
The earlier stable takes used the upstream DLL CRT build, whereas the captured
start/stop/lift events used the static CRT build. The compiler/runtime profiles produce
slight steady-signal differences. Both profiles are retained. Separately, original
pointer-ordered exhaust sets caused different channel order between executions.
The offline graph now assigns channels in authoring order; per-take reversal
choices in the compact recipe preserve the corresponding original recordings.
No hash is silently replaced to accept these differences.

The same headless source compiles an original steady entry and an event entry
with `BCT_RECORDING_EVENTS`. The event entry only changes operator controls:
lift releases the pedal at 0.8 seconds; shutdown disables ignition/dyno at 0.2
seconds. Natural startup retains the original cranking mode. Combustion, mechanics
and gas flow remain original. Seed zero is retained by the source renderer.

Built tools and verified receipts are cached under
`builds/tools/engine-recorder/{steady,events}`. Compilation/intermediate captures
use generic managed temporary spaces. Successful work deletes its scratch space;
a failure names its retained owner for diagnosis. Final banks/auditions live in
`builds/assets/audio/<id>/<revision>`, not source folders.

The reference hash covers sorted filenames, frames and decoded PCM of all 42
clips. A mismatch stops construction and preserves the previous delivery. Never
replace the expected hash silently. A deliberately changed voice requires a new
listening review and explicit reference update. Current proof is in
`builds/reports/pickup-driving/engine-reconstruction.json`; exact reconstruction on the
pinned PC environment is not a cross-platform or perceptual certification.
