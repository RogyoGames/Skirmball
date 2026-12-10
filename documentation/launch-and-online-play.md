# Launch and online play

The launch plan as of 2026-12-06 is a self-published, paid digital release on **Steam, Epic Games Store, Xbox Series X|S and PlayStation 5** on the same day. The purchase includes solo and couch play for up to four people on one device. Private online play (**Réunion**) and public matchmaking are included when opened. Nintendo and mobile are deferred.

The shipping clients should already contain the complete online flows. The authoritative service should be deployed, tested and ready to admit matches on launch day. Opening either mode should take minutes and work with the installed client. This is a delivery target. Console approval, network performance and hosting capacity still need validation. The cloud provider and measured capacity remain open.

The December reference port introduced protocol 9, followed by protocol 10 for court-boundary reactions and protocol 11 for rescue phases, anchored knockout events and optical scans. Only active scanning vehicles carry scan timing and geometry. Both the local and the network renderer build the hover motion, team glyph and scan from that state. Protocol 13 carries robot-specific presentation state, including turret aim, track travel, the barricade's extension and the recovery cue. Protocol 14 adds wreck identity, soot variant, clearing progress and the active fall animation. Remote cleaner tracks use the authoritative boost and wipe states. Goalkeeper prediction also uses the player’s team and the dash speed. Protocol 15 transmits the stock cycle, its last refresh tick and the referee’s six gate states. Door positions, locker plan geometry and the signal animation sequence come from the shared court or client media. Both endpoints must use the same revision. Match frames carry the authority’s regulation clock, winner, celebration time, team restart priority, loadouts, deployed-equipment state and projectile fade. The finished frame also carries each player's results. These additions use the existing input, snapshot and presentation clocks. The human 4v4 acceptance below remains tied to its protocol 8 build.

Protocol 16 carries the authoritative projectile and effect state used by the local and remote ordnance renderers. Clients place and animate the court and projectile art using their presentation clock. The network input sender now uses monotonic elapsed wall time at 60 Hz. This keeps independent seats on cadence even when Unreal's headless frame delta differs from elapsed time. The lab records sender rate per seat and checks it against the referee cadence across couch and independent-client layouts. [Packaged verification](delivery-verification.md#approved-unity-port-9-december-2026)

The protocol 17 client can recover the onset of a confirmed ball charge from the next sample's quantized charge and the existing possession history. Arena-80 also uses shared rotation and decay arithmetic for authority and local rules. Its regulation 4v4 reproduces the approved player's recorded gameplay state on Windows and Ubuntu. This is separate from network display timing and hosted capacity. [Gameplay and online measurements](delivery-verification.md#approved-unity-port-9-december-2026)

Protocol 18 uses two bits per seat to identify an inactive assist, locked target, equipment placement or manual correction. A lock carries a packed entity identifier. Placement and manual correction each carry two signed centimetre coordinates. The client composes the markers for the local seats and derives the radius and animation from the agreed artwork. Positions and robot identities use the same presentation timeline as the corresponding actors. Both peers must use protocol 18. [Couch and assist checks](unity-parity.md#port-against-the-approved-player-9-december-2026)

Protocols 23 and 24 reduced repeated projectile appearance and identity data. Over 320 identical recorded states, the median packet payload fell from 823 to 656 bytes, the maximum from 1,168 to 865 and every decoded field agreed. Protocol 25 adds a single goal-limit flag to finished states, so all seats display the actual match-ending rule even for a custom limit. The regular playing frame keeps its protocol-24 payload. The current Ubuntu 26.04 referee package runs the approved pose geometry inside the process using V8; the same authored geometry also runs under QuickJS for comparison. The hosting decision still requires measured concurrent-match capacity. [Network and referee measurements](delivery-verification.md#foreground-match-series-9-december-2026)

Protocol 26 represents ambulance pickup and delivery with the elapsed 120 Hz rule step, relative to the enclosing snapshot. Six bits cover all 49 transfer positions. Twelve bits describe the beam direction and the target retains its court-space centimetres. The active scan uses six fewer bits than in version 25. Every packet carries enough state to resume the effect after loss. This version requires a matching client and referee at connection time. [Approved-player and degraded-route checks](unity-parity.md)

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

Run the Unreal dedicated server on Ubuntu 26.04 under WSL2. Independent Windows Unreal clients represent separate households. Inject delay, jitter and loss in each direction and compare the candidate and accepted Unreal build using identical recorded commands and expected referee events. Hosted deployment and console qualification are release gates.

Build the dedicated Server target and client from the same C++ sources. The authority owns movement, collision, robots, projectiles, abilities, clock and scoring. Clients own animation, camera, crowd, lighting and audio. Begin with Unreal networking and profile the cost of each replicated group before specializing. Benchmark matches per machine including process memory and networking. Compare compact game-specific messages against engine replication only on equivalent workloads.

### Eight-player network conditions

Repeat the 4v4 with one foreground observer and seven independent input clients against the local Ubuntu referee. Keep the link seed and robot level fixed to compare network changes, then vary the pressure and the observer seat. The local input continues through the player's own link. The baseline uses commit `358a8df` with clean seat 7 and seven impaired connections. All delay figures below are per direction; configurations are synthetic lab conditions.

| Condition | Seat 7 and the other links |
| --- | --- |
| Clean control | All links use the real local path with zero injected delay. |
| Accepted eight | Seat 7 is clean. Seats 0–6 use the original pessimistic latency, jitter, bursts, loss, reordering and duplication. |
| All pessimistic | All eight use the original profile. Seat 7 adds 85 ms each way. |
| Mixed eight | Eight distinct profiles from 12 to 72 ms, with increasing jitter and loss. |
| Observer degraded | Seat 7 adds 65 ms, 18 ms jitter and 1.5% random loss. The others use their mixed profiles. |
| Observer severe | Seat 7 adds 145 ms, 35 ms jitter, 5% random loss, bursts, duplication and reordering. |
| Observer uplink | The observer sends through the severe path and receives through a 12 ms path. |
| Observer downlink | The observer sends through a 12 ms path and receives through the severe path. |
| Observer jitter | Seat 7 adds 65 ms with jitter up to 60 ms each way. |
| Observer bursts | Seat 7 adds 35 ms with 4 ms jitter and three consecutive losses per 151 datagrams. |
| All severe | Eight links range from 25 to 165 ms with 40 ms jitter, 4.5% random loss, bursts, duplication and reordering. |

For a physical controller on the eighth connection, pass `observer-degraded`, `observer-severe`, `observer-uplink` or `observer-downlink` to the same `local-network.mjs` launcher with `play-continuous` and team layout `0/0/0/0/1/1/1/1`. Its ready receipt lists both directions for every seat. The original `play-continuous pessimistic` command preserves the human-approved clean eighth seat. The launch performance target is 120 FPS at a minimum viewport of 1920 × 1080 with rendering uncapped. Record the foreground window, the engine frame-time distribution, complete one-second frame counts and visible remote pose holds separately.

Run `node tools/verification/review-match-matrix.mjs WINDOWS_CLIENT LINUX_SERVER [CONDITION ...]`. The launcher gives one match the desktop and ports at a time. `SKIRMBALL_MATCH_SECONDS`, `SKIRMBALL_FILM_ROBOTS` and `SKIRMBALL_LINK_SEED` control measured duration, robot danger and network randomness. Examine frame intervals, repeated moving drawings, input receipts and ordered actions on the same timeline. The last pushed configuration is a comparison point for future client changes. [Conditions](../tools/verification/match-conditions.mjs) · [Match runner](../tools/verification/review-match-matrix.mjs)

### Accepted netcode baseline (protocol 8)

On 8 December 2026 the project owner accepted the perceived motion of remote Challengers during a playable 4v4 on this PC. That build served as the initial network baseline during the migration. The accepted Unreal development baseline is documented in the [Arena-178 handover](arena-178-handover.md). Keep the two playtest conditions distinct when repeating that judgement. [Playtest conditions and measurements](delivery-verification.md#protocol-8-playtest-acceptance)

| Path | Behaviour in the accepted build |
| --- | --- |
| Local controller → referee | The client samples sticks and buttons each rendered frame, accumulates press and release bits, and targets 60 command sends/s per local seat over its device connection. Each sample has a sequence number. Unreliable RPCs resend up to the latest 16 outstanding samples. The referee deduplicates by sequence, consumes at most one new sample per seat per tick, clears transient edges after use and neutralises held input after 12 empty ticks. |
| Referee → local Challenger | The dedicated referee runs at a fixed 60 Hz. Movement and sport rules use two 120 Hz substeps per network tick. The owner receives the authoritative movement state and last processed sequence. It retains up to 64 samples for prediction, replays the outstanding commands with the shared C++ movement code and interpolates its pose at render time. The remote presentation buffer adds no deliberate delay to the player's own controls. |
| Referee → other actors | The match state requests replication at 60 Hz. Each client buffers complete received frames and interpolates remote actors against one match clock. Robots and projectiles use persistent IDs. Packet spacing and late arrivals set a target margin of 2–11 ticks. Playback speed adjusts within 0.85–1.15× to recover that margin. Actual packet arrivals and displayed frames have their own measured cadences. |
| Lost updates and the ball | Each snapshot carries the current ball state and up to seven previous authoritative ball samples. Possession, charge, release, hit outcomes and goals follow confirmed game state. Protocol 8 also carries the score and the referee's end-of-match flag separately, allowing endless practice to continue beyond three goals. |
| Short gaps in remote running | The confirmed event clock stops at the last known tick. Ordinary running animation can coast for up to six ticks (100 ms). Position follows the last known velocity for one tick, then brakes within two ticks of travel. Small corrections under one metre blend over four confirmed ticks. Carrying, dashing, cover, locker transitions and kickoff have their own confirmed poses. Render the due exoskeleton sprite with its matching hand socket so the ball and hand stay on the same animation sample. |

The rendering target is 120 FPS with an uncapped Windows client. A 60 Hz referee can deliver smooth remote movement because the client samples between authoritative ticks on every render frame. The cost of the remote buffer is that opponents appear slightly further in the past as their observed delivery becomes irregular. The referee retains the final say on contested receptions, collisions and scoring. [Input and reconciliation](../unreal/Source/Skirmball/Private/Network/MatchController.cpp) · [Remote playback](../unreal/Source/Skirmball/Private/Network/RemoteMatchHistory.cpp) · [Exoskeleton presentation](../unreal/Source/Skirmball/Private/Presentation/ChallengerPresentation.cpp)

Protocol 16 clients can reconstruct the start of an already confirmed ball flight across a missed snapshot from the original release time and subsequent samples. Protocol 17 also sends the seat of the leading defender and, after a goal, the credited finisher and assistant. Each subject uses the roster size plus one possible value for an unassigned seat. The client aims its two lamps at the displayed player positions and animates the lamps, floor and LED show locally. Deploy matching client and referee protocol versions. The input format, 60 Hz referee cadence and presentation delays carry over from the previous package.

Protocol 24 shares projectile appearance data within each complete snapshot and compresses consecutive identifiers and repeated birth ticks. On the same 320 match states, median and maximum encoded sizes were 656 and 865 bytes, compared with 726 and 1,014 under protocol 23. Windows and Ubuntu recovered the same data. The eleven eight-connection matches still included a 104 ms visible hold on the high-jitter observer, even though ten owner corrections arrived during the wider gap between world states. Treat full-world delivery and local input acknowledgement as separate measurements. [Protocol and match evidence](delivery-verification.md#december-9-viewport-and-input-measurements)

The Linux referee also has a measured geometry-runtime comparison. Its full shared C++ simulation and the numeric inputs and outputs of each rig stay the same. In two 75-second eight-connection Development comparisons on this PC, V8 reduced total referee CPU while increasing resident memory by 51–56 MB. The existing QuickJS runtime remains the portable default. Compare both CPU and memory on the selected hosting hardware before projecting simultaneous matches or cost. [Linux geometry runtime evidence](delivery-verification.md#december-9-viewport-and-input-measurements)

### Further protocol experiments

Sub-tick input timestamps, a bounded client command lead, predictive emission of a robot's announced volley and a 30 Hz snapshot variant remain experiments. Compare them against the accepted baseline with the same gameplay, link profiles and camera. Include tap ordering, contested dash contacts, referee CPU and bandwidth in the comparison.

### Which actions should each player see immediately?

The proposed ILS rule is to predict the local player's gesture and confirm its effect on an opponent. When one Challenger fires across another's dash, the shooter immediately sees the muzzle flash and outgoing bolt. The defender immediately sees their own dash. Both clients draw the projectile in flight. The hit marker, health change and KO appear once the server resolves contact. The open question is whether confirmation arrives soon enough for both players to connect the outcome to what they saw.

| Published evidence | Implication for the ILS trial |
| --- | --- |
| Valve described predicting local movement and replaying commands after the last server acknowledgement in 2001. A 2022 survey identified 11 kinds of compensation across more than 80 papers. [Bernier, Valve](https://web.cs.wpi.edu/~claypool/courses/4513-B03/papers/games/bernier.pdf) · [Liu, Xu and Claypool, ACM Computing Surveys](https://doi.org/10.1145/3519023) | Use prediction and reconciliation as the baseline. Judge any added technique by what changes on the two screens during the same encounter. |
| In *Knockout City*, Velan predicts a catch for the player pressing the button. An observer waits for confirmation before seeing the outcome of that contact. [Velan's account of a last-second catch](https://medium.com/velan-studios/catch-this-the-magic-behind-knockout-citys-satisfying-gameplay-9b3965717f7d) | Test the dash and hit feedback rule above with a human shooter. Count cases where a player sees an apparent contact or escape and expects a different verdict. |
| In two 2024 FPS studies involving a player emerging from cover, the defender's latency had a larger effect on the attacker's advantage than the attacker's own latency. [Tokey et al., FDG 2024](https://scholars.duke.edu/publication/1639387) | Swap which player has the slower connection and which player attacks. The size and direction of any advantage in a top-down projectile duel remain to be measured. |
| In three 2026 FPS studies, adding delay to the lower-latency player only during interactions with a higher-latency opponent improved average reported experience over a fixed added delay while preserving the fairness measured with fixed delay. [Tokey et al., FDG 2026](https://web.cs.wpi.edu/~claypool/papers/adaptive-fdg-26/) | Keep interaction-dependent delay as an experiment if the baseline reveals a consistent advantage. Compare it with the baseline and with fixed added delay, including whether the player feels their controls change on entering a duel. |

### Competitive games under network stress

Riot documents two separate mechanisms in VALORANT. A small receive buffer smooths enemy motion. When input processing has accumulated a severe backlog, the game can clear it and accept a movement correction to recover responsiveness immediately. Counter-Strike 2 also lets players increase the receive margin in tick increments when automatic clock adjustment cannot absorb occasional late messages. These choices trade additional latency against missed updates. [Riot’s gameplay consistency update](https://playvalorant.com/en-gb/news/game-updates/valorant-gameplay-consistency-update-2/) and [Valve’s Source 2 networking explanation](https://help.steampowered.com/en/faqs/view/5E6F-5B36-5485-F6B9).

Psyonix described a different choice for Rocket League in 2018. The local client simulates vehicles and the ball, compares the authoritative state with its history and replays physics when they disagree. For Skirmball, a freely travelling ball and a contested reception have different prediction risks. The delivered build retains the confirmed possession and flight clock. Extending free-ball simulation through a long interruption would need a separate contact, rebound and reconciliation test. [Psyonix GDC presentation](https://media.gdcvault.com/gdc2018/presentations/Cone_Jared_It_Is_Rocket.pdf).

Skirmball evaluates concealment in its overhead court view. The actor's position against a painted line, the suit's animation phase, and the ball's position relative to a receiving hand are three visible signals. During a missing update a remote runner can continue a bounded stride. A transfer of possession, hit or goal requires a confirmed event. Measure motion in native screen pixels at real presentation times, including an open-court turn and a contested reception. Feedback from other games informs the available techniques. The acceptable displacement and delay depend on Skirmball's own camera, scale and actions.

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
