# In-game animation reference

Use the accepted Unreal game, authored assets and approved action timing for current animation work. The Unity measurements and replay commands below document the completed port and apply only to historical investigations. Preserve motion, event timing, orientation, dimensions, contacts, transitions, layering and camera framing. The HUD can change its layout. Preserve each action, HUD state and input method. Improve raster sharpness from the approved artwork at the same in-game size.

## Challenger locomotion

The Unity sport path is SportMovement, SportChallenger and ChallengerMatchView. Drive the drawing with the latest movement input, body facing, independent sight, dash travel, stance and ball/equipment channels. Use 173 × 173 texels at 52 texels per metre with a centred pivot. The native worker delivers RGBA with the bottom scanline first. In Unreal the viewport inverts V when drawing those surfaces. Court art and other upright PNGs keep their own orientation.

The referee advances at 60 Hz. Each movement update integrates two 1/120 s substeps. Button edges apply to the first substep. Keep both positions so the local viewport can sample the movement and body turn on intermediate images. The sport camera follows the ball and locally controlled players, reserves 15% for the HUD and gives occupied locker rooms their own viewport region.

The movement test loads the original compiled BCT.Gameplay assembly on Windows and independently runs the C++ port. Its input script covers rest, analogue walking, full-speed running, direction reversal, aiming and strafing, three chained dashes, entering cover on both sides, travel along the curved cover, and peeking. Both drawing instances begin every clip with fresh procedural state. Their common input clock advances at 120 Hz. The drawing test keeps ball and weapon-recoil stimuli neutral to isolate locomotion.

| Clip | Drawn poses | Identical RGBA poses | Largest root difference | Worst silhouette overlap |
| --- | ---: | ---: | ---: | ---: |
| Walk, run and reverse | 624 | 550 | 0.011 mm | 99.959% |
| Strafe while aiming | 400 | 386 | 0.007 mm | 100% |
| Three chained dashes | 216 | 216 | 0.001 mm | 100% |
| First side of cover | 470 | 273 | 0.049 mm | 99.946% |
| Opposite side of cover | 346 | 173 | 0.050 mm | 99.955% |

Poses on each side came from independent simulations. Silhouette overlap is the intersection divided by the union of pixels with nonzero alpha. Exact RGBA counts compare the visible foreground. The four discrete stance channels agree at every sampled half-step. Internal comparisons, presented screenshots and display timings answer different acceptance questions.

## Live camera comparison

The original Windows Unity player and the packaged Unreal arena-11 client each ran the solo circle rehearsal, with analogue movement rotating at 0.8 radians per second. The Windows Graphics Capture helper recorded just the selected game window. The seven-second pair in local/validation/live-movement-comparison.webp uses a constant time offset fitted to the centre-court wordmark. There are 54 usable camera observations and a normalised RMS difference of 0.01387 in the wordmark centre and width. That measure describes framing; it cannot measure foot placement or latency by itself. The 15 FPS review copy is for inspecting the two scenes. Inspect the 30 FPS originals and the separate 120 Hz rig comparison for movement details.

From tools/verification/movement run build-window-capture.cmd once. Pass the original executable to record_window.py unity, and the actual project binary under Binaries/Win64 to record_window.py unreal. Use separate private output directories. Run compare_windows.py with those two directories and local/validation as the destination.

## Reproducing the replay

1. Build tools/verification/movement/UnityReference.csproj with the UnityManagedDirectory MSBuild property pointing at the reference player's Skirmball_Data/Managed directory. Pass the original Court.json, tools/verification/movement/scenarios.txt and output local/validation/unity-movement.txt to its compiled program.
2. Build tools/match-checks using CMake in Release mode. Run match-checks --movement-trace tools/verification/movement/scenarios.txt local/validation/unreal-movement.txt in the project root.
3. On Windows run python -B tools/verification/movement/compare_drawings.py --reference C:/Users/user/Desktop/ILS. It writes movement-drawing-results.json and movement-comparison.webp in local/validation. The moving ground grid uses metres and the same camera scale on both sides. The playback is sampled at 30 images per second. The comparison uses every simulated image.
4. To check the packaged viewport independently, launch the Development game at 1280 × 720 with -SkirmballInputProbe -SkirmballMotionReview=<absolute-output-prefix>. The HUD records the uploaded raw surface, camera rectangle and screenshot for six sampling points. Run python -B tools/verification/movement/check_viewport.py <absolute-output-prefix>. Record the result beside the tested package. Keep screenshot capture out of timing runs.

## Acceptance by animation family

| Family | Reference cues to compare through normal play |
| --- | --- |
| Challenger | Local and remote movement, body versus sight, boot placement, stopping, wall-slide/peek, guard, dashes, turning, held ball and aimed movement. |
| Ball and equipment | Pickup and hand sockets, short and through pass, charged throw, release, contact angle, ball shadow and flight height, recoil of each weapon, heal, boost, deflection, knockdown and recovery. |
| Robots and combat | Each role's entry, orientation, attacks, damage, death, deployed objects, debris collection, ambulance pickup and return; exact timings and actual drawing layers. |
| Stadium | Opening/blinking gates, net impact for each lane, score wave, 3.25 s goal restart and its animated lift, 16 equipment-lift states, spectator poses/waves, moving lights and goal cues. |
| Broadcast and controls | Field framing, locker room changes, simultaneous room and field, markers, receiver/target ring and feedback through local and remote controller seats. |

## Network motion captures

Arena-18 ties the opponent's animation clock to the interval between confirmed referee ticks. The owner samples the clock of the predicted movement command. This replaces each process's unrelated time since launching. Two separately launched 1920 × 1080 clients photographed the same athlete while the owner supplied continuous circular movement via the player input path. Each client recorded six screen rectangles, screenshots and uploaded rig frames spanning five seconds. The owner used the match camera and the opponent the tactical overview. A normal and an impaired run provide 24 observed poses.

The screenshot verifier reproduces the four-texel bilinear lookup at each physical pixel centre on the actual fractional screen rectangle. It compares opaque actor pixels with both the authored orientation and a vertical reflection, with no image shift or registration search. An image-library resize had previously averaged over extra texels when the tactical view reduced the actor to 36 pixels, which inflated the measured difference. The original clean screenshots reproduce the discrepancy with the old filter. The corrected verifier also ran in fresh network sessions.

Across those two sessions, the correctly oriented upload had an average absolute RGB difference of 0.89–1.34 levels per sample out of 255. The vertically mirrored uploads measured 29.94–41.17. On the impaired path the opponent's paint timestamps were 33.3–74.3 ms behind its latest observed referee tick. The owner's predicted pose was 67.2–134.4 ms ahead of its latest observed tick. These intervals compare two simulation clocks and exclude display scanout and physical input latency. The port investigated authored movement separately from these transport and upload measurements. Evidence directories are local/validation/linux-dedicated-clean-1796650712371 and local/validation/linux-dedicated-unstable-1796650744081.

The [sport parity inventory](unity-parity.md) identifies the source paths and remote acceptance cases for each cue and match subsystem.

For every family record the stimulus, time origin, game and asset revisions, reference and candidate captures and numerical differences where measurable. Keep any known difference open until evidenced in the live game. Measure cold/warm 120 FPS client performance on representative full animation only. Network timing, the isolated rules benchmark and a frame with unloaded or static sprites cannot qualify the renderer.
