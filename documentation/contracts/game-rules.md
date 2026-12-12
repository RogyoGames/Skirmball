# Skirmball match rules

Two teams of Challengers contest one ball. The approved match supports 2v2 and 4v4 with up to four local controllers, AI teammates and opponents. Regulation lasts five minutes. Reaching 20 goals wins immediately. At full time the higher score wins, and a tie goes to golden goal. See [verification](verification.md).

## Starting and comparing a local round

Open the packaged Unreal game. The initial local preparation selection is 2v2, alternating controllers, a standard fleet and Medium AI for Aqua, Coral and neutral robots. Each Challenger starts with a rifle, impulse grenade and healing equipment and 12 unspent credits. The simulation waits at tick zero until **Jouer**, Enter, Start or **Observer les deux IA**. Exhibition gives both teams to the referee.

Escape ends the local round and restores the preparation screen at 0–0 with the ball free at centre. Starting equipment and budget, format, controller grouping, fleet draft and all three AI levels carry over. Purchases made in the round belong to that round. Start pauses or resumes local play, and a finished match offers **Rejouer**. A live online match has its own referee. A connected player opening their local menu leaves the other households playing.

The client frame-time histogram is visible at startup. Press **Ctrl+D** in preparation or during play to toggle it. Each bar records the slowest frame in 50 ms over the last ten seconds of visible sampling. Green covers frames up to the 120 FPS budget, amber up to the 60 FPS budget, and red covers slower frames. The panel also shows current and average FPS and the largest frame time in the window.

## What the teams play for


Keep the overhead view, stadium crowd, stands, broadcast lighting and team colours. Aim for a fast arcade sport, with the physical energy of American baseball and the off-ball movement of basketball. A solo run into an open scoring position is legitimate. Passing in any direction, making a run before receiving, marking a receiver and shooting to open a lane should all be useful. There is no minimum pass count.


## Crossing the centre after a goal

Four flush propulsors sit outside the centre circle. The two Aqua plates in the Corail half point towards Aqua. The two Corail plates in the Aqua half point towards Corail. After a goal that leaves the match in play, both pairs light up when the ball lift starts. They go dark when the conceding side takes its reserved first pickup or the 4.5-second pickup priority expires. The housings and their tinted lenses stay visible at rest.

An active Challenger in the opposing half when the goal was awarded can move towards their camp and enter a lit plate of their team to make one return. Reaching home or being knocked out ends this opportunity. The point of entry sets the landing lane. The Challenger crosses in 0.4 seconds and lands 1 m past the circle in that lane. A dash in progress gives way to the jump. A Challenger in flight can use their equipment and remains vulnerable to damage. They pass over ground contacts and cannot collect, catch or steal the ball in flight. A flight already in progress finishes after the lights go out. A knockout or the end of the match stops it.

The opening kickoff and a neutral return of the ball from a camp leave the propulsors unlit. The conceding team keeps the existing right of first pickup after a goal.

## Free carrying and possession

A Challenger can carry the ball anywhere on the playable court for as long as they keep possession. Walking, sprinting, changing direction and chaining dashes are all available from the first touch. Assisted pass range is measured from the carrier’s current position.

| What happens on court | Result |
| --- | --- |
| A Challenger reaches a loose ball | They pick it up by contact. |
| A Challenger moves into the path of a pass or a clearance | They receive or intercept the ball by contact. This requires no catch input. |
| A defender first touches the opposing carrier during a dash | At or beyond half the burst distance, while the dash still propels them, they take the ball. An earlier first contact leaves it with the original carrier for the rest of that burst. |
| The carrier is KO'd by a Challenger or a robot | The ball drops **at the place of the KO** and is live for either team. |
| An impulse pushes the carrier | The carrier keeps the ball as they slide. A defender can use the displacement to close a shooting angle or set up a dash tackle. |

An open lane lets the carrier run towards goal. A marked carrier can use a teammate’s run to bypass the defender, play a pass into space or draw the defender before returning the ball to a supporting runner.

## Controller actions

The approved match ball has an amber shell and a curved petrol panel. The editable vector reference preserves its outline and underside shading.

The oval sits against the left pectoral as the chest turns through a walk, sprint or dash. The right hand operates the capacity and the left glove cups the ball. Long weapons use the rifle rail during a sprint. The pistol clips behind the right shoulder.

Assisted and directed passes use the same eight release directions relative to the runner’s course. On forward and forward-diagonal passes the ball leaves its carried position directly. The bent arm opens as the ball tilts into flight. Side and rear passes leave the moving palm. A goal shot has its own charged shoulder wind-up and follow-through. The sharp-edged shadow stays on the floor and a single neutral trail follows the oval. A directed throw rises higher than an assisted pass and a goal shot travels faster and flatter. The selected flight and trail presets are **Plus levé** and **Filet neutre**.

### Match controls by possession

| Input | Ball carrier | Off the ball |
| --- | --- | --- |
| Left stick | Move. While holding Square, Triangle or R3, choose the throw direction. Movement stays available during an assisted pass. | Move in any direction. In guard, strafe while facing the marked carrier. On cover, move along the wall. |
| Cross (×) | Hold to charge an assisted pass, release to send it to the marked teammate. A tap plays a soft first-touch pass. | Collection and interception happen by contact. A Cross press on the contact tick starts the next pass. |
| D-pad | Change eligible receiver, including during charge. The highlighted teammate must be in range at release. | No receiver to select. |
| Square (□) | Hold to charge a goal shot, aim with the left stick and release. | Tap near a wing wall to attach. Tap again to leave. |
| Triangle (△) | Hold to charge a directed through pass. Aim into a teammate’s run with the left stick. Release for a faster, longer ball as charge increases. | Hold for unarmed defence anywhere on court. Release to leave guard. |
| R3 (right stick click) | Hold for a high clearance, choose direction with the left stick and release. Charge sets height and reach. | No ball action. |
| Circle (○) | Dash in the chosen movement direction while keeping possession. | Dash, tackle the carrier, cut a passing lane or collect a loose ball. Dashing releases cover. |
| L2 and right stick | Use the selected capacity. For a weapon, partial L2 is free aim and full L2 adds enemy lock when available. Aim and pass can coexist. | Same weapon controls, including at the goals. At a free end of cover, aim to peek. Easing L2 releases weapon lock. |
| R2 | Fire or deploy the selected capacity. A burst can continue through a dash or an assisted pass. | Fire, deploy or peek and fire from cover. Unarmed guard takes priority while Triangle is held. |
| L1 / R1 | Cycle capacities when fire is inactive. | Same. |

**Throw timing.** Cross, Triangle and Square all send the ball on release. Holding the button makes the ball travel faster. Cross keeps the assisted destination and adjusts lead for the speed of the pass. Triangle also buys distance into space. Square has the highest top speed. R3 is a distinct, high clearance. Its horizontal speed is steady while the charge changes its arc and reach. The charge meter sits in the HUD. The receiver mark remains visible for Cross. Shots, through balls and clearances use the left stick and the Challenger’s gesture without a floor target.

**Dash tackle.** Measure travel from the start of each individual dash. On a successful tackle the previous carrier takes a short sideways shove while the winner finishes their original dash with the ball. Glancing contact determines the side. A square hit follows the carrier’s sideways movement or the tackler’s leading side. At the boards, use the side with room. Early contact gives neither a steal nor a shove. A chained dash starts its own distance check. Loose-ball pickups and interceptions of a reachable pass remain available throughout a dash.

**Marking.** Triangle stows the capacity and faces the opposing carrier at any distance, even at the opposite end of the court. Both elbows stay ahead of the shoulder line, with the forearms bent and the gloves turned slightly inwards. On a lateral step the leading hand opens with the stride. The defender controls every step and dash. When the ball is loose or travelling, the defender keeps the last facing. A new opposing carrier redirects the stance smoothly. This works for a goalkeeper or a defender in midfield. Holding L2 with a weapon retains normal aim assist at both goals.

**Cover and possession.** Only an off-ball Challenger can attach to cover. Slide through either bend while keeping the wall on the same side. At an end, L2 peeks and R2 peeks and shoots. Releasing returns to the anchor. An occupied exit stays blocked. Away from the ends, aiming or firing releases the Challenger facing the open court. A pass received at the wall, an interception, a ground pickup or a dash steal immediately releases guard and cover at the player’s current position. It also cancels a pending return from a peek. A held Square or Triangle cannot start a shot or through pass across that change. A fresh press is required. The gathering arm follows the visible ball to the chest without a contact flash. A Cross release during the twelve-sample intake is buffered until the ball settles. Losing possession before release cancels the throw.

## Challenger handling and presentation

- Keep the articulated Challenger and exoskeleton, walk and run rhythms, progressive foot pivots, lean in turns and active-capacity stow/draw during fast running. Aim or fire takes priority over sprint.
- Partial L2 gives free aim. Full L2 adds acquisition when an opponent is available and keeps free aim otherwise. The right stick changes targets and easing L2 releases the lock. Aiming allows strafing. The Challenger can dash in any direction while aiming and firing, continue a burst and chain up to three timed dashes.
- Keep quick capacity switching after active fire ends, individual poses and distinct effects. The impulse launcher can dislodge a carrier. The defensive shield and elastic reflector retain their distinct behaviours. The ball study will try a shorter belt than the five-slot combat reference.
- **Moving along curved cover.** Once attached, the Challenger can keep the movement stick held and slide along the same face through both inside and outside bends. The bend is part of the wall. The back stays against it, the shoulders turn progressively with the local tangent, and the same stick pressure gives the same travel speed along the surface. Releasing the stick stops in place. Reversing it retraces the curve while staying attached. Size the inside radius for the Challenger and their suit. Only a physical end counts as an edge for the existing peek.
- Keep projectiles visible in flight and dodgeable. Preserve the muzzle effect, impact, target reaction and normal, critical and blocked hit feedback. Keep the approved rounded silhouettes, physical scale and animation detail. The ball, friendly receiver and enemy aim lock must remain distinguishable during a plasma burst or explosion, from the couch. The project performance target remains 120 FPS.

Use the production C++ input mapping and the [Challenger and fleet art guide](art-direction.md) for the playable reference. The controller table above gives the sport's action vocabulary.

## Neutral robots and arena services

Use **graphite** as the stadium fleet's single hull livery. Combat robots threaten Challengers on either team, irrespective of possession. Their attacks can interrupt a run, force a pass or drop a carrier. Robots never collect or intercept the ball. Their danger comes from displacing or eliminating the players. Players can destroy a robot to clear a route or exploit its attack pattern to shake a marker. A change of possession leaves robot allegiance unchanged.

| Robot | Role in the arena |
| --- | --- |
| Lourd | Heavy combat robot with a visible red projectile. It brings a heavier threat to a route. |
| Rapide | Fast mobile attacker with visible red projectiles. Also arrives as the Porteur's passenger. |
| Artillerie | Threatens a position with a telegraphed bombardment. Its impact marks matter to moving receivers. |
| Diffuseur | Sends out its violet radial volley. A player can dodge between the projectiles or shoot it to open the route. |
| Épicentre (*Onde de choc*) | Retain the shock-wave robot. Make its attack more dangerous and its wind-up and expanding wave substantially more legible. Exact reach, force and timing need tuning. |
| Barricade | Deploys a barrier to obstruct player movement. The robot cannot take possession. Ball collision with the deployed obstacle still needs an explicit ruling. |
| Porteur | Reinforcement transport. It releases Rapides, **takes off again and leaves the arena** as soon as the drop is complete. Passenger count and arrival cadence for a ball match are open. |
| Nettoyeur | The existing cleaner comes onto the court **when enough dirt has accumulated**. Its entry is driven by the condition of the floor. |
| Ambulance | The service robot reaches the casualty from a robot corridor, picks them up with a 0.40 s green scan and brings them to their own camp. Health remains at zero throughout transport. At the end of the reverse scan the Challenger regains control at one HP and the ambulance drives back out. All incoming damage to the ambulance resolves to **zero**. It cannot be pushed or pulled. |

The field roster comprises six combat families (Heavy, Rapid, Artillery, Diffuser, Epicentre and Barricade), a reinforcement carrier, a cleaner and an ambulance. The editable robot art is in the production centre. Their stadium clips use the frame pivots, scale and heading recorded in the Graphite export.

## Court and equipment

The shared court geometry supplies field size, goal mouth, walls and collision boundaries. Use it for both the local match and the dedicated referee. An injured teammate can use a recovery station. The ambulance delivers a casualty back to their own camp. [Court geometry](../../unreal/Source/Skirmball/Private/Match/SportCourt.h)

Each Challenger has two personal shop stations in the team locker. The referee checks ownership, range, facing, availability and the player's loadout before it commits a purchase. Replay a successful buy and a refused attempt through the actual preparation and locker input paths when changing these rules. [Locker rules](../../unreal/Source/Skirmball/Private/Match/LockerRoom.cpp) · [Preparation](../../unreal/Source/Skirmball/Private/Match/MatchPreparation.cpp)

Court layout alternatives, equipment proposals and browser drill settings are maintained in the [court and equipment study](../studies/court-and-equipment.md).
