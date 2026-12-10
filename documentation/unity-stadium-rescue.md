# Stadium, rescue and recovery in the local Unity match

Archive of the first prototype. The procedures below describe its historical builds. Current rescue gameplay and validation belong to Unreal.

The [Plan B reference](../../ILS/documentation/skirmball-unity-plan-b.md) supersedes this revision for live rescue, capacity deployment, match lighting and HUD.

Windows reference for the next local Unreal comparison, 8 December 2026. Launch [the Unity player](../../ILS/builds/game/skirmball-stadium-rescue/Skirmball.exe) with the adjacent data and plugins. The [earlier Unity comparison](unity-parity.md) covers Challenger controls, sport and combat. Match preparation offers 2v2 and 4v4.

For subsequent Unity revisions, use the [local match comparison](../../ILS/documentation/skirmball-local-unity-unreal-parity.md) for updated goal dimensions, restart priority, goalkeeper movement, robot camp protection and walk-over recovery. The figures below describe the rescue build linked above.

## Court and access

The [production Stadium](../assets-bank/viewer/frontend/stadium/drawing.js) and its [marking paths](../assets-bank/viewer/frontend/stadium/zone-markings.js) define the open field. The [Unity export](../../ILS/unity/Assets/Resources/Skirmball/Court.json) holds the perimeter, the two curved camp boundaries including their locker approaches, gate poses and depths, locker plans, four recovery stations and 524 occupied seats. Use that resolved file to reconstruct a local match. The sport pitch ends at the camp lines. The two locker doors meet the perimeter. The centre hatch supplies the ball. The four equipment lifts and fixed field barricades have been removed from the current layout.

Coordinates below use metres, positive Y up, origin at centre. Goal lines are at X = ±32, mouth width 7 m. The two stations in each camp are at X = ±35.22, Y = ±8.46. The resin slab pattern crosses the camp line continuously. Both camps use the pitch resin at 70% brightness. A texture probe at Y = 6 m reads RGB (54, 119, 121) on the field and (38, 83, 85) in both camps before show lighting. The team stripes run along the rear rail.

Each of the four robot corridors is 8.22 m deep. Ordinary reinforcements start at the outer end, move through the corridor, pass beneath the sliding gate and enter the field. Role actions start after entry. The open gate and its lamps are drawn independently of fleet sprites. The two team equipment rooms remain in stadium world space, with their existing split and reunion. A friendly Challenger approaching opens their door. A refreshed offer can light the approach while the door is physically shut.

### Locker approach LEDs

The dormant chevrons and side strips use the robot floor lamp's metal rim (#a79d7e), border (#526a61) and smoked lens (#655e51). Each refresh lights the strips in the team colour and runs the three chevrons from the outer approach toward the sill. The pulse follows Stadium's 1.25 s curve, with adjacent chevrons staggered by 160 ms. The full signal rises over 160 ms. After four seconds it fades over 200 ms. The physical door opens independently.

The exporter samples the production animation every 25 ms into a small transparent atlas per team, with an initial stagger followed by a 50-frame repeating cycle. Unity draws only the emission above the resting lens and evaluates its overall fade from match time. This preserves the movement when locker and pitch views are visible simultaneously.

### Perimeter, robot approach and scoring circuits

The comparison uses the live **Stadium** tab in the production centre. On each of the four robot approaches, two recessed lamps share each of three rows. The light desk advances the rows from the sill toward the field. The doorway brightens its own approach as it opens. The locker glass, robot approach lamps, robot corridor floor and moving door leaves are drawn at different depths so a robot visibly passes under a gate.

All six thresholds reserve the housing and both mounting brackets. The light rail, pitch markings, goal wave and locker chevrons stop at those physical cutouts. The exact wall plates and gate casings belong to the same ambient-light surface as the pitch. The sport match look uses the Stadium marking circuit at 52% in steady mode.

The physical scoring routes are exported twice, once from each receiving cage. The crest runs along the near goal and camp line, halfway branches, centre ring and far end. Its shape, travel envelope and circuit gain are driven separately from the net impact. The centre exclusion ring has a broad coloured lens and a narrow light core. Its reserved version uses the conceding camp colours and its open-pickup version uses amber.

[Compare the complete court](../../ILS/builds/reports/unity-arena/skirmball-match/stadium-rescue/stadium-unity.png) · [Inspect both locker signals and robot thresholds](../../ILS/builds/reports/unity-arena/skirmball-match/stadium-rescue/stadium-unity-doors.png) · [Compare a goal and centre delivery](../../ILS/builds/reports/unity-arena/skirmball-match/stadium-rescue/stadium-unity-goal.png).

## Ball after a goal

A goal selects one of nine sampled net impact lanes. The scored ball sinks beneath the cage before the centre delivery begins. The new amber ball is visible between the opening leaves. The rise lasts 1.25 s. During delivery, the centre ring and the hatch LEDs signal the exclusion and players caught inside are pushed outward over about a quarter second. The impulse deals zero damage. Play resumes on delivery. A winning goal has no restart.

The initial playtest leaves first pickup open to both teams and uses the Stadium circle of 7.48 m. Preparation also offers 9 m and first pickup reserved to the conceding side. Treat these as test settings.

## KO and ambulance

The [revision 25 study](../tmp/458f6b2a-4246-4921-a85a-c8829401bf3c/secours-25/index.html), the [admitted ambulance drawing](../assets-bank/assets/props/skirmball-ambulance/drawings.svg) and [Challenger rescue drawing procedures](../assets-bank/shared/skirmball/rescue) are the visual references. The reproducible [bank package](../builds/assets/props/skirmball-ambulance/b71daef4e8326e1acce304ea1a053f1bc34abfadefd8ac07e433e239a18d5ef2/delivery.json) contains the trim and pivot information. The [Unity importer](../../ILS/tools/unity/skirmball/import-rescue.py) restores this in atlas space.

1. The lethal hit interrupts play for the casualty. A carried ball departs from chest height in the drawing and rolls loose on the court. The pose starts from the actual Challenger, flashes on impact, then falls into the prone pose. The initial impact lasts 45 ms and the fall reaches its rest at 390 ms. Local effects leave the other players' match clock running.
2. An available ambulance selects a reachable robot gate and approaches a docking point near the casualty. Its tracks, beacon and rotating optic are separate layers. It turns toward the patient before projecting the green scan. Pickup takes 400 ms. The patient remains at zero HP throughout transport.
3. At the friendly end, the ambulance stops, aligns its scanner and plays the reverse transfer for 400 ms. Completing delivery restores control at **1 of 6 HP**. The ambulance exits through a reachable corridor. With more casualties than vehicles, the remaining casualties wait for a vehicle. Setting the ambulance count to zero in preparation uses the debug fallback of returning at one HP.
4. Either friendly recovery terminal restores the Challenger immediately to six HP on a fresh **Square / F** press while close and facing it. Walking past or holding the button through arrival leaves health as it is. Inside the locker the same action buys from a personal terminal. The ball's charged shot keeps its normal release outside the interaction.

A cached clearance grid and per-vehicle paths determine travel. The nominal speeds are 17 m/s for approach, 14.5 m/s loaded and 19 m/s on departure. Transport, input, ball ownership and recovery use the 120 Hz match clock. The flattened stadium art, equipment room sprites, sampled nets, impact atlas, native Challenger drawing and scanner shader are presentation assets. See the [rules](../../ILS/unity/Assets/BigCrimeToon/Runtime/Gameplay/Skirmball) and [Unity presentation](../../ILS/unity/Assets/BigCrimeToon/Runtime/UnityIntegration/Skirmball).

## Reproduction and evidence

Run the [crew checks](../../ILS/tools/crew-checks/SportMatchChecks.cs) in Release and the project's D3D11 PlayMode tests. The crew fixtures take both teams down together in 2v2 and 4v4, advance two ambulances through both scans and their return, inspect health during the trip and check recovery, purchase, and both restart policies. The native exchange check covers 1,000 Challenger frames across equipment, actions and team palettes.

The [verification record](../../ILS/builds/reports/unity-arena/skirmball-match/stadium-rescue/verification.md) includes actual standalone windows, a dense-match frame-time comparison and limits of the visual checks. Scope is the local Unity match. Network parity and Unreal presentation need separate side-by-side runs.
