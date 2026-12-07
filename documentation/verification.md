# Acceptance and local verification

Use the project's Windows machine, Ubuntu 26.04 under WSL2 and separate Windows game processes. Target fixed authoritative steps at 60 Hz and presentation at 120 FPS. Record engine, client/server build, hardware, display mode, resolution, refresh rate, network seed, scenario, duration and controller topology with every result.

## Gameplay regression

Use the Unity match at C:/Users/user/Desktop/ILS as an offline oracle. Preserve its rules and control timing through playable comparison. Cover kickoff, score to three, assisted and directed passes, press/release between sends, interception, shot, clearance, tackle, dash chains, cover, movement, weapon and capacity change, AI teammate decisions, neutral robots, deployables, injuries, ambulance, locker access and equipment purchases. Record control ownership when two players enter separate lockers while play continues. Include asymmetric groups and 2v2 and 4v4.

Repeat the straight-line projectile/dash sweep using the relative moving paths. The original C# comparison changed verdict for 17 of 301 starting positions between 60 and 120 Hz. A moving-intersection comparison matched at all 301 positions in that fixture. Check timing, possession and discrete event ordering separately from an AI exhibition's final score.

## Display and input

Capture actual presented-frame timestamps when the Windows session allows it. Run cold startup, first shot, first goal and first equipment hatch before warm scenarios. Log maximum interval, percentiles and consecutive misses of the 8.33 ms budget. Profile CPU, GPU and presentation waits independently. Verify long play and native camera scale in motion. Compare the source and exported hatch beside a Challenger at the largest rendered size. Use an Xbox and a DualSense together, swap to mouse, remap a button and remove one local controller during play.

## Referee and links

Measure both CPU time and elapsed tick deadlines at 16.67 ms. Test equal 60/60 ms RTT and asymmetric 20/100 ms RTT, reverse the roles, then add jitter, isolated and burst loss, duplicates, reordering and reconnects. Replay identical inputs. Compare possession, score, acknowledgement, confirmation delay, repeated actions and visible corrections on both clients. Run eight single-seat connections and two four-seat connections. Run rendering performance separately from multiple local processes competing on one PC.

## Load and release

Exercise the reference frame with roughly 100 neutral robots and 510 post-collision projectiles. Measure actual process RSS, packet rates, wire bytes, CPU and missed deadlines with simultaneous matches on named hardware. Benchmark the Linux server on production-class hardware before extrapolating its cost. Prepare per-platform build profiles for Windows local/Steam/Epic, Xbox Series, PS5 and the Linux server. Store checks need the relevant partner SDKs, real consoles and approved store builds. Record outstanding tests in HANDOFF.md.

## Dedicated-server acceptance

Use the native Ubuntu 26.04 referee and at least two separately launched packaged clients. For gameplay changes, prove the server decision and its receipt by the affected client and an observer. For presentation changes, record the displayed result through the actual graphics or audio pipeline. Give each visible phase an input, an authoritative tick, a viewer and a pass condition. Repeat on the impaired path. Inputs must pass through the normal player/controller path. A test-only rendering layer or a state override cannot prove a production behavior.

The last argument of tools/verification/local-network.mjs selects play, verify-state, soak-state, verify-motion, verify-display, verify-display-late, verify-healing-events or reject-version. The late display run waits 60 seconds, then records engine intervals for 45 seconds with swap-chain polling disabled. Its first complete court timestamp is relative to the sampling window. The older verify-healing capture layout reproduces arena-16. The state modes match independent client digests to the authority by tick and reject time regressions. The rendered healing scenario uses a one-versus-one with the observer present before the owner starts. Use verify-recovery to interrupt only one household for 20 seconds and check the same seat resumes while the other household remains live. The verify-presents option runs the signed Intel PresentMon executable for 45 seconds against only the graphical client PID and requires the operator to authorize the Windows UAC prompt. Capture without elevation may fail at the ETW session boundary. The healing verifier compares the event screenshots against the original ring mask and requires two actual focus edges from the living player to explain the selected on/off sequence. Interrupted episodes, including a knockout, retain their own captures and server decision. The soak runs at least 7,200 command samples per primary seat and requires at least 7,000 referee ticks of overlapping evidence per device. Preserve failure logs alongside successful runs.
