# Launch and online play

The launch plan as of 2026-12-06 is a self-published, paid digital release on **Steam, Epic Games Store, Xbox Series X|S and PlayStation 5** on the same day. The purchase includes solo and couch play for up to four people on one device. Private online play (**Réunion**) and public matchmaking are included when opened. Nintendo and mobile are deferred.

The shipping clients should already contain the complete online flows. The authoritative service should be deployed, tested and ready to admit matches on launch day. Opening either mode should take minutes and work with the installed client. This is a delivery target. Console approval, network performance and hosting capacity still need validation. The cloud provider and measured capacity remain open.

## What opens and when

| Stage | Player experience | Opening decision |
| --- | --- | --- |
| Paid launch | Solo and couch play start offline. The initial menu shows the available local modes. | Ship a game worth buying for local play. Present the public feature set accurately on each storefront. |
| Réunion | One household creates a private group. Others join by invitation or code and bring their local players. The friends choose teams and start a match on an official server. | Open when the service and approved clients are ready and there is demand. Two households can use it even when the public queue is empty. |
| Public matchmaking | A solo player or an existing group searches for compatible opponents. The group stays together through allocation. Private games remain available. | Open once enough compatible groups seek matches in the same region and time window. Observe time to match, abandoned searches and repeat games after a scheduled test evening. |

Give each mode its own availability setting by platform, client protocol version and region. The three menu states are **hidden**, **announced** and **open**. An announced entry can show an actual opening time, for example « Ouverture vendredi à 20 h ». Serve a small, cacheable configuration over HTTPS. Fetch it in the background on menu entry and refresh at staggered intervals while the menu is visible. Tune the cache lifetime and polling interval together to meet the minutes-to-open target. Local play works with an unreachable service or an expired cache.

The server checks current availability, client compatibility and each participating player's online permissions when admitting a session. A stale menu cannot open a closed queue. Closing matchmaking stops new searches, allows active matches to finish and leaves Réunion under its own control. Rehearse opening and closing both modes with the exact store builds. Confirm remote activation with each console partner during submission. PC players on Steam and Epic must be able to join the same private group and public pool by default. Console cross-play is a target subject to platform permissions and verification. [Epic cross-store multiplayer requirements](https://dev.epicgames.com/docs/epic-games-store/requirements-guidelines/distribution-requirements/multiplayer-reqs?lang=en-US) · [Xbox player privileges](https://learn.microsoft.com/en-us/xbox/gdk/docs/services/fundamentals/identity/privileges/concepts/live-user-privileges-client)

## Seats, connections and teams

One device opens one gameplay connection and carries the inputs of one to four local seats. Each seat has a player identity within the match, a controller assignment and its own team assignment. The match rules decide which team sizes are legal. Supporting asymmetric and mixed-household matches is part of the design. Party membership, device ownership and team membership are separate.

| Example | Challengers | Gameplay connections |
| --- | ---: | ---: |
| Two on one couch against two on another | 4 | 2 |
| Four on one couch against four on another | 8 | 2 |
| Four on one couch against four on separate devices | 8 | 5 |
| One player and one remote teammate against four remote opponents, each on a separate device | 6 | 6 |
| Eight players on separate devices | 8 | 8 |

Each device receives one logical stream of relevant match state for all its views. It includes acknowledgements for its local seats, remote teammates and opponents, robots and arena events. Joining, reconnecting or losing a controller must preserve the identity of the other local seats.

## Match simulation and input

Run the Unreal dedicated server on Ubuntu 26.04 under WSL2. Independent Windows Unreal clients represent separate households. Inject delay, jitter and loss in each direction and compare the same command recordings with the C# reference match. Hosted deployment and console qualification are release gates.

Build the dedicated Server target and client from the same C++ sources. The authority owns movement, collision, robots, projectiles, abilities, clock and scoring. Clients own animation, camera, crowd, lighting and audio. Begin with Unreal networking and profile the cost of each replicated group before specializing. Benchmark matches per machine including process memory and networking. Compare compact game-specific messages against engine replication only on equivalent workloads.

| Clock | First competitive configuration | Experiment |
| --- | --- | --- |
| Client display and controller sampling | Target 120 FPS and read the controllers each frame where supported (8.33 ms at 120 Hz). Keep timestamped button events from the input system in a buffer until the next command is built. | Verify that a slower frame rate preserves action order and game speed. |
| Client to server | 60 command sends/s per device (16.67 ms), grouping all its local seats. | Exercise short taps, simultaneous inputs and loss with four controllers on one connection. |
| Server simulation | 60 fixed ticks/s (16.67 ms per tick). | Compare 60 and 120 ticks/s with outgoing state held at 60 Hz. |
| Server to client | 60 state updates/s per device for the competitive reference. | Test the same matches at 30 updates/s (33.33 ms), holding simulation at 60 Hz. |

1. **Capture intent.** Record each seat's movement and aim axes, held buttons and ordered press/release edges. Attach a command sequence, intended match tick and time offset within that tick. A tap entirely between two sends must survive. Send recent unacknowledged inputs redundantly within a bounded window. Deduplicate action edges per seat so a repeat packet cannot fire a second shot.
2. **Predict locally.** Start a local Challenger's movement or dash from its own input. The server validates intent, seat ownership, legal actions and timing against its clock. An authoritative update identifies the last processed command for each seat. The client corrects to the acknowledged state and replays its newer commands. Interpolate remote motion from buffered states, allowing for jitter.
3. **Resolve contested contacts.** For a dash crossing a projectile between tick boundaries, test their swept paths and order contacts by time within the tick. Record a stable tie rule. For the first trial, the client estimates server time and sends commands for a tick slightly ahead, while showing the local action immediately. The server bounds that lead and validates the timing. A hit already confirmed stands if a dash arrives late. Record these late arrivals when tuning the lead under jitter and loss.
4. **Send predictable motion economically.** Once a Diffuseur commits to its volley, the server can announce the origin, orientation, pattern and release tick during the visible wind-up. Clients that receive the event in time can show the charge and launch all nine orbs on cue. The server verifies contacts and sends impacts or deflections. Sequence events and provide state recovery for loss and reconnects. Measure bytes saved against the CPU cost of encoding and recovery.

### Which actions should each player see immediately?

The proposed ILS rule is to predict the local player's gesture and confirm its effect on an opponent. When one Challenger fires across another's dash, the shooter immediately sees the muzzle flash and outgoing bolt. The defender immediately sees their own dash. Both clients draw the projectile in flight. The hit marker, health change and KO appear once the server resolves contact. The open question is whether confirmation arrives soon enough for both players to connect the outcome to what they saw.

| Published evidence | Implication for the ILS trial |
| --- | --- |
| Valve described predicting local movement and replaying commands after the last server acknowledgement in 2001. A 2022 survey identified 11 kinds of compensation across more than 80 papers. [Bernier, Valve](https://web.cs.wpi.edu/~claypool/courses/4513-B03/papers/games/bernier.pdf) · [Liu, Xu and Claypool, ACM Computing Surveys](https://doi.org/10.1145/3519023) | Use prediction and reconciliation as the baseline. Judge any added technique by what changes on the two screens during the same encounter. |
| In *Knockout City*, Velan predicts a catch for the player pressing the button. An observer waits for confirmation before seeing the outcome of that contact. [Velan's account of a last-second catch](https://medium.com/velan-studios/catch-this-the-magic-behind-knockout-citys-satisfying-gameplay-9b3965717f7d) | Test the dash and hit feedback rule above with a human shooter. Count cases where a player sees an apparent contact or escape and expects a different verdict. |
| In two 2024 FPS studies involving a player emerging from cover, the defender's latency had a larger effect on the attacker's advantage than the attacker's own latency. [Tokey et al., FDG 2024](https://scholars.duke.edu/publication/1639387) | Swap which player has the slower connection and which player attacks. The size and direction of any advantage in a top-down projectile duel remain to be measured. |
| In three 2026 FPS studies, adding delay to the lower-latency player only during interactions with a higher-latency opponent improved average reported experience over a fixed added delay while preserving the fairness measured with fixed delay. [Tokey et al., FDG 2026](https://web.cs.wpi.edu/~claypool/papers/adaptive-fdg-26/) | Keep interaction-dependent delay as an experiment if the baseline reveals a consistent advantage. Compare it with the baseline and with fixed added delay, including whether the player feels their controls change on entering a duel. |

## Cloud deployment and capacity

Design for **10 to 1,000,000 simultaneous gameplay connections**. Start with one region and a small deployment. A regional service authenticates seats, manages invitations and queues, and assigns each admitted match to one worker. The devices then exchange gameplay packets directly with that worker. The directory, configuration service and persistent storage stay out of the 60 Hz loop. Scale them separately when sign-ins, invitations or menu refreshes peak.

At low demand, several of these responsibilities can share one machine. As load grows, add workers running the same server build and distribute new matches across regions by latency, available slots and compatible versions. Keep spare ready slots based on measured worker startup time and incoming groups. At the configured spend or capacity limit, queue new groups while existing games keep their tick budget. Drain workers after their last match. Verify regional quotas and actual provider capacity before increasing admission limits.

Size CPU by **active arenas and actors**, and network load by **connections, packets and bytes**. At one million connections there may be one to four million occupied seats. For example, eight-player matches would require 125,000 arenas with one seat per connection, or 500,000 arenas with four seats per connection. Both cases have the same number of connections and different simulation loads.

The following is a planning example with one seat per device, eight-player matches filled where possible and 60 packets/s per device in each direction. Assume one 400-byte outgoing packet per update, including protocol overhead, and one worker per cloud instance hosting up to 32 full matches (256 players). Worker density and packet size are unmeasured.

| Connections in play | Workers at assumed density | Outgoing gameplay packets/s | Outgoing bandwidth |
| ---: | ---: | ---: | ---: |
| 10 | 1 | 600 | 1.92 Mbit/s |
| 10,000 | 40 | 600,000 | 1.92 Gbit/s |
| 1,000,000 | 3,907 | 60,000,000 | 192 Gbit/s |

At one million connections there are also 60 million incoming command packets/s. Four hours at this constant peak amount to 345.6 TB of outgoing gameplay traffic. Use measured wire sizes for each seat mix, including loss recovery and the selected transport. Regional fragmentation, partially filled matches and warm reserve increase the number of workers required.

In the December 2026 forecast, the OVHcloud c3-16 (8 vCores) provided an illustrative compute price of **€0.1825 per worker-hour**. At the assumed density, 3,907 workers cost about **€713 per hour**, or **€2,852 for four hours**. At 128 players per worker the same peak needs 7,813 workers and approximately €5,700 for four hours. These figures exclude taxes, spare capacity, storage, addresses, common services and any separately billed traffic. Compare provider offers by region, effective cost per 1,000 hours played, tick deadlines under load, bandwidth, packet rate, quotas and time to add capacity. [Public cloud price used for the illustration](https://www.ovhcloud.com/fr/public-cloud/prices/)

## What to measure before opening

The earlier dedicated-server example illustrates how to set a CPU target. On a **Ryzen 9 9900X with 12 physical cores**, allocating six core-seconds per second to matches leaves a budget of **0.80 ms of CPU per match tick** for 125 full eight-player arenas at 60 Hz (1,000 players). That includes the gameplay networking work. It is a target to benchmark on that processor. Measure cloud worker density separately on the selected instance type.

- **First competitive trial.** At **60 ticks/s and 60 state updates/s**, repeat a shot across a last-moment dash in two independent Windows Unreal clients on this PC, connected to the same native WSL2 match server. Use **60/60 ms** and **20/100 ms** round-trip times to the server. Swap the connection profiles and alternate shooter and defender so each person tries each role on each link. Record both client views against the same server ticks. For each disputed hit, compare the input time, first visible movement, server contact and first confirmed hit or KO on each screen. Ask each player what they thought happened before showing the replay.
- **Follow-up comparisons.** Repeat with a shot from cover, simultaneous actions, jitter, loss and reordering. Track disputed hits and visible position corrections by role. Compare **60/30, 60/60 and 120/60 Hz** (simulation/state updates) with the same input traces and confirmation rule. Measure tick CPU time alongside the change in player-visible outcomes. Test adaptive delay separately so its effect can be identified.
- **Match density.** In the local lab, run independent arenas with eight one-seat client connections, then repeat with two four-seat connections. Use lightweight clients for the load run. Measure hosting capacity separately on the eventual production hardware. Include crowded robot salvos at the same instant across many arenas. Record exact CPU model or cloud instance, vCPUs or physical cores, tick CPU time, p95/p99 wall time, missed deadlines and consecutive overruns, memory, packet rates and bytes at the wire. The local four-view stadium trial reached 23 active robots. Its frame measurements provide a workload reference only. [Stadium trial](C:/Users/user/Desktop/ILS/builds/reports/unity-arena/stadium-integration/verification.md)
- **Service growth.** Ramp from 10 connections through intermediate plateaus. Exercise sign-ins and mass reconnects as well as steady matches. Measure time to admit a match, ready worker supply, regional limits and cost per player-hour. Publish a capacity claim only for the hardware, workload and concurrency actually tested.
- **Launch rehearsal.** With store-delivered clients, start a couch game offline, open Réunion remotely, finish a real two-household match and open matchmaking while the clients remain running. Repeat across Steam and Epic and each approved console combination. Verify that closing admissions preserves games in progress. This rehearsal establishes time to open for a compatible client already on the market.

## Provisional release schedule

Allow **about six months of solo publishing and integration work** counted back from a target release day, assuming a representative Windows build already exists. This estimate covers porting, testing and store submissions. The remaining gameplay and network engineering need their own estimates after the first online trial.

| Window | Deliverable |
| --- | --- |
| Six to four months before release | Prepare one publishing dossier and couch gameplay capture. Apply to PlayStation Partners and ID@Xbox in parallel. Open the Steam and Epic accounts and start financial verification. Run the same four-player scene on the available console hardware. |
| Four to two months before release | Exercise controller joins, seat permissions, save, suspend and resume. Complete the first two-household network trial, including Steam to Epic. Compare tick rates and measure worker density on named hardware. Prepare store listings, age ratings and prices. |
| Eight to four weeks before release | Submit console candidates and PC review builds. Include the online flows for testing and describe the planned remote opening. Reserve time for corrections and resubmission. Epic requests a crossplay-enabled build at least four weeks before public launch. [Epic submission guidance](https://dev.epicgames.com/docs/epic-games-store/requirements-guidelines/distribution-requirements/multiplayer-reqs?lang=en-US) |
| Final month and release day | Rehearse activation with the approved builds and the deployed service. Align the public release date across the four stores. The paid launch opens with solo and couch play. |
| After release | Open Réunion when demand and regional capacity justify it. Open public matchmaking when repeat searches reliably form matches. Exact dates depend on the audience and platform review outcomes. |
