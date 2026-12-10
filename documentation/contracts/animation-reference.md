# In-game animation reference

Use the accepted Unreal build and the approved action timings when changing gameplay animation. Compare the candidate at the same camera scale, court location, action phase and viewport size. Record the expected change when a new owner decision supersedes the accepted behavior.

## Challenger locomotion

The referee runs at 60 Hz with two 1/120 s gameplay steps per tick. Exercise analogue walking, full-speed reversal, aiming and strafing, chained dashes, entering cover on either side, following a curve and peeking. Compare the movement root, body and sight directions, boot placement and drawn pose. Include the airborne catch and release when verifying the hand socket. The accepted [Challenger drawing](../../unreal/Source/Skirmball/Private/Presentation/ChallengerDrawing.h) uses a 424-texel square at 52 texels per metre. Check extremities and transparent margins during a full dash.

## Reproducing the replay

1. Pin the accepted and candidate Unreal revisions, package settings and art. Use the same input sequence, initial state and camera in each. For an isolated locomotion trace, run `match-checks --movement-trace tools/verification/movement/scenarios.txt <output-file>` from the project root with each revision and a distinct output file. Inspect the first differing rule step.
2. Repeat the action in the packaged game. Align the runs at a gameplay event such as the first dash step or release. Check the transition into and out of the action. Match camera framing, sprite size and facing before comparing poses, sockets, layers or contours.
3. Check solo, shared-screen and online play for the affected seats. In an eight-connection game, observe both the owner and a remote peer under clean and degraded routes. Match the local pose to the predicted input and the remote pose to the presentation clock. Log the referee event, sampled motion time and uploaded pose to isolate a visible hold.
4. Capture visual evidence separately from timing measurements. For the latter, keep the actual game window focused at 1920 × 1080 or larger, render uncapped and measure the 8.33 ms frame budget and repeated-pose durations. Record package, route, workload and observer seat. [Foreground match procedure](verification.md#reproducing-the-foreground-network-investigation)

## Acceptance by animation family

| Family | Reference cues to compare through normal play |
| --- | --- |
| Challenger | Local and remote movement, body versus sight, boot placement, stopping, wall-slide/peek, guard, dashes, turning, held ball and aimed movement. |
| Ball and equipment | Pickup and hand sockets, short and through pass, charged throw, release, contact angle, ball shadow and flight height, recoil of each weapon, heal, boost, deflection, knockdown and recovery. |
| Robots and combat | Each role's entry, orientation, attacks, damage, death, deployed objects, debris collection, ambulance pickup and return, with exact timings and actual drawing layers. |
| Stadium | Opening/blinking gates, net impact for each lane, score wave, 3.25 s goal restart and its animated lift, 16 equipment-lift states, spectator poses/waves, moving lights and goal cues. |
| Broadcast and controls | Field framing, locker room changes, simultaneous room and field, markers, receiver/target ring and feedback through local and remote controller seats. |
