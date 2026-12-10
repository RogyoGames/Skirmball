# Skirmball match rules

Two teams of Challengers contest one ball. The approved match supports 2v2 and 4v4 with up to four local controllers, AI teammates and opponents. Regulation lasts five minutes. Reaching 20 goals wins immediately. At full time the higher score wins, and a tie goes to golden goal. See [verification](verification.md).

## Starting and comparing a local round

Open either the Unity reference or the Windows Unreal game. The initial local preparation selection is 2v2, alternating controllers, a standard fleet and Medium AI for Aqua, Coral and neutral robots. Each Challenger starts with a rifle, impulse grenade and healing equipment and 12 unspent credits. The simulation waits at tick zero until **Jouer**, Enter, Start or **Observer les deux IA**. Exhibition gives both teams to the referee.

Escape ends the local round and restores the preparation screen at 0–0 with the ball free at centre. Starting equipment and budget, format, controller grouping, fleet draft and all three AI levels carry over. Purchases made in the round belong to that round. Start pauses or resumes local play, and a finished match offers **Rejouer**. A live online match has its own referee. A connected player opening their local menu leaves the other households playing.

The client frame-time histogram is visible at startup. Press **Ctrl+D** in preparation or during play to toggle it. Each bar records the slowest frame in 50 ms over the last ten seconds of visible sampling. Green covers frames up to the 120 FPS budget, amber up to the 60 FPS budget, and red covers slower frames. The panel also shows current and average FPS and the largest frame time in the window.

## What the teams play for


Keep the overhead view, stadium crowd, stands, broadcast lighting and team colours. Aim for a fast arcade sport, with the physical energy of American baseball and the off-ball movement of basketball. A solo run into an open scoring position is legitimate. Passing in any direction, making a run before receiving, marking a receiver and shooting to open a lane should all be useful. There is no minimum pass count.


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

The independent [ball-handling study](C:/Users/user/Desktop/ILS/tmp/59ca85f2-ef55-49e0-9638-b85d92a61707/ballon/index.html) lets one person play or observe each situation. It includes a free 2v2 drill and 4v4 receiver-selection and relay setups. Keyboard, touch and a standard-mapped controller feed the same simulation. Pause before contact to take over, or replay a personal attempt and inspect its trajectory at quarter speed.

Open **Terrain** to play. **Caméra ballon** follows the live ball beside the court. In observation, **Lâcher**, **Mi-vol** and **Contact** seek the actual throw in the selected drill. **Gestes du Challenger** compares the original, empty and carrying poses on the same stride. Both views use the accepted match shell, including its projection at the chest, the lifted flight profile and the neutral wake.

One human controls the focused Challenger. The other players follow the drill or its 2v2 practice pilot. Match libre and the cover drills include two curved wing walls. The traffic drill features a neutral Diffuseur. Seven test capacities are available. Four local human players, the full stadium fleet and services, lighting, crowd cues, annexes and camp terminals belong to the integrated match.

The approved match ball has an amber shell and a curved petrol panel. The editable vector reference preserves its outline and underside shading. [Illustrator artwork](C:/Users/user/Desktop/ILS/tmp/d4fe96d8-000b-4749-b312-7af0485ad125/ballon-ambre-petrole.ai)

The oval sits against the left pectoral as the chest turns through a walk, sprint or dash. The right hand operates the capacity and the left glove cups the ball. Long weapons use the rifle rail during a sprint. The pistol clips behind the right shoulder.

Assisted and directed passes use the same eight release directions relative to the runner’s course. On forward and forward-diagonal passes the ball leaves its carried position directly. The bent arm opens as the ball tilts into flight. Side and rear passes leave the moving palm. A goal shot has its own charged shoulder wind-up and follow-through. The sharp-edged shadow stays on the floor and a single neutral trail follows the oval. A directed throw rises higher than an assisted pass and a goal shot travels faster and flatter. The selected flight and trail presets are **Plus levé** and **Filet neutre**. [Ball study](C:/Users/user/Desktop/ILS/tmp/d4fe96d8-000b-4749-b312-7af0485ad125/ballons/index.html)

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
| L1 / R1 | Cycle capacities when fire is inactive. The study also offers B / N and a touch button. | Same. |

**Throw timing.** Cross, Triangle and Square all send the ball on release. Holding the button makes the ball travel faster. Cross keeps the assisted destination and adjusts lead for the speed of the pass. Triangle also buys distance into space. Square has the highest top speed. R3 is a distinct, high clearance. Its horizontal speed is steady while the charge changes its arc and reach. The charge meter sits in the HUD. The receiver mark remains visible for Cross. Shots, through balls and clearances use the left stick and the Challenger’s gesture without a floor target.

The first web tuning reaches full power in **0.65 s**. In study court units per second, assisted passes range from **350 to 1,110**, through passes from **310 to 1,020** and goal shots from **435 to 1,460**. Clearances travel at **525**, covering approximately **175–480** court units before a boundary or reception. These numbers are playtest settings. The ball remains in flight at every speed. Interception checks the travelled segment before awarding a goal. A high clearance can clear a defender on the floor. A Challenger can collect it on the rise or descent below the trial reach of 18 height units. Through passes remain interceptable along their ground trajectory. Tune clearance reach on the full Stadium court.

**Dash tackle.** Measure travel from the start of each individual dash. On a successful tackle the previous carrier takes a short sideways shove while the winner finishes their original dash with the ball. Glancing contact determines the side. A square hit follows the carrier’s sideways movement or the tackler’s leading side. At the boards, use the side with room. Early contact gives neither a steal nor a shove. A chained dash starts its own distance check. Loose-ball pickups and interceptions of a reachable pass remain available throughout a dash. Compare *Tacle à mi-dash* and *Tacle de trop près* in Observer or Jouer.

**Marking.** Triangle stows the capacity and faces the opposing carrier at any distance, even at the opposite end of the court. Both elbows stay ahead of the shoulder line, with the forearms bent and the gloves turned slightly inwards. On a lateral step the leading hand opens with the stride. The defender controls every step and dash. When the ball is loose or travelling, the defender keeps the last facing. A new opposing carrier redirects the stance smoothly. This works for a goalkeeper or a defender in midfield. Holding L2 with a weapon retains normal aim assist at both goals.

**Cover and possession.** Only an off-ball Challenger can attach to cover. Slide through either bend while keeping the wall on the same side. At an end, L2 peeks and R2 peeks and shoots. Releasing returns to the anchor. An occupied exit stays blocked. Away from the ends, aiming or firing releases the Challenger facing the open court. A pass received at the wall, an interception, a ground pickup or a dash steal immediately releases guard and cover at the player’s current position. It also cancels a pending return from a peek. A held Square or Triangle cannot start a shot or through pass across that change. A fresh press is required. The gathering arm follows the visible ball to the chest without a contact flash. A Cross release during the twelve-sample intake is buffered until the ball settles. Losing possession before release cancels the throw.

**Capacity buttons.** The seven study selections are the automatic rifle, pistol, sniper, impulse launcher, folding turret, heal and boost. In the combat reference, L2 is the on-self action for sustained protection, healing and the timed booster. Deployable capacities may use L2 for a mode or placement and R2 to commit. Existing reference behaviours and final sport loadouts are detailed below. The camp terminal purchase binding remains open.

**Where to test.** Both Observer and Jouer include 36 situations. Compare a tap with a fully charged Cross over the same lane in *Passe courte ou passe qui fuse*. Try *Passe en profondeur* and *Dégagement et ballon libre* for the two directed throws. *Marquer le porteur à distance*, *Intercepter et relancer*, *Longer le couvert en courbe* and *Recevoir à couvert* isolate the defensive transitions. *Match libre · 2 contre 2* brings the controls together. Keyboard equivalents are X, T, F and G for Cross, Triangle, Square and R3. Space dashes. Touch buttons follow possession.

## Challenger handling and presentation to carry over

- Keep the articulated Challenger and exoskeleton, walk and run rhythms, progressive foot pivots, lean in turns and active-capacity stow/draw during fast running. Aim or fire takes priority over sprint. Preserve the responsiveness of the reviewed web study.
- Partial L2 gives free aim. Full L2 adds acquisition when an opponent is available and keeps free aim otherwise. The right stick changes targets and easing L2 releases the lock. Aiming allows strafing. The Challenger can dash in any direction while aiming and firing, continue a burst and chain up to three timed dashes.
- Keep quick capacity switching after active fire ends, individual poses and distinct effects. The impulse launcher can dislodge a carrier. The defensive shield and elastic reflector retain their distinct behaviours. The ball study will try a shorter belt than the five-slot combat reference.
- **Moving along curved cover.** Once attached, the Challenger can keep the movement stick held and slide along the same face through both inside and outside bends. The bend is part of the wall. The back stays against it, the shoulders turn progressively with the local tangent, and the same stick pressure gives the same travel speed along the surface. Releasing the stick stops in place. Reversing it retraces the curve while staying attached. Size the inside radius for the Challenger and their suit. Only a physical end counts as an edge for the existing peek.
- Keep projectiles visible in flight and dodgeable. Preserve the muzzle effect, impact, target reaction and normal, critical and blocked hit feedback. Keep the approved rounded silhouettes, physical scale and animation detail. The ball, friendly receiver and enemy aim lock must remain distinguishable during a plasma burst or explosion, from the couch. The project performance target remains 120 FPS.

Use the production C++ input mapping and the [Challenger and fleet art guide](art-direction.md) for the playable reference. The bindings below establish the sport's action vocabulary.

## Neutral robots and arena services

Use **graphite** as the stadium fleet's single hull livery. Combat robots threaten Challengers on either team, irrespective of possession. Their attacks can interrupt a run, force a pass or drop a carrier. Robots never collect or intercept the ball. Their danger comes from displacing or eliminating the players. Players can destroy a robot to clear a route or exploit its attack pattern to shake a marker. A change of possession leaves robot allegiance unchanged.

| Robot | Role in the prototype |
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

## Stadium layout

Open the [Stadium workspace](https://apps.d.ewspace.in/skirmball-centre-de-production/#stadium) to inspect the current web layout for playtesting. Level Editor retains its separate arena-authoring workflow.

- **Two ends.** A attacks right and B attacks left. Both ends retain the original goal line, open eight-metre deck, recessed locker entrance and curved stadium border. Two square recovery stations sit on that deck, one on either side of the cage. Each station is two metres wide on the match court, with room for a Challenger to walk behind it and around all four faces. On narrower custom decks the housing scales down if needed to keep that passage open. At any face, an injured teammate facing the station presses Square to refill their health instantly. The ambulance delivers outside interaction range. The home colour follows the rear rail and the net remains clear.
- **Four robot entrances.** The middle doors on the north and south boards face midfield. The northwest and southeast tunnels admit flank arrivals. Stadium is testing a 4.5 m clear opening for all four tunnels and both team entrances. The graphite practice robot enters through a sliding door, targets Challengers of either team and cannot intercept the ball.
- **Two locker entrances.** A uses the southwest entrance and B the northeast. The coloured enamel stays visible while closed. A teammate approaching the threshold opens the shutters and lights the jambs. Offer renewal pulses the recessed floor chevrons independently of door access. Walking across the threshold enters the home room. Leave through the same sill. In the trial, pass the ball before leaving the field. The room is outside combat and the other Challengers continue playing.
- **Open court.** The reference Stadium layout has open wings in both formats. Select **Avec couverts** to compare the two curved armoured walls. In that variant the same spine drives their drawing, collision and movement on both faces. An attached Challenger is concealed from an opponent looking through the wall. The opposing view hides their body and markers, aim assist drops them, and neutral robots investigate their last visible position. Rounding the end or exposing a shoulder restores sight. The carrier cannot attach.
- **Visual identity.** Retain the resin floor, tiered stands, crowd poses, original gates, moving heads and lighting desk. The halfway line, centre circle, goal markings, nets and end colours identify the sport. A goal rehearsal sends a team-coloured wave from the cage that conceded and animates the crowd.
- **Floor markings and camp protection.** The playing surface meets the north and south boards. At each locker, the dark resin ends at the outer shoulder of the entrance. Its white boundary turns back to the wall and touches the inner face of the board. The other camp and halfway markings keep a small gap there. The goal lighting follows these same strokes. The resin boundary intercepts weapon fire. It protects both teams, also against neutral rounds, turret fire and grenade impulse. A Challenger lowers their weapon inside. The goalkeeper can fire on the field side and the ball can cross the scoring line. The centre circle and both goal arcs keep their dashed lights.
- **Goal net and collection hatch.** During a goal rehearsal the whole ball crosses the line to score. Its first contact with a cord deforms the net and sends cyan light along the connected diamonds into the frame. The net holds the ball behind the line. It settles on the tray, the two floor shutters retract and the ball drops below them. The centre delivers the next ball once the cage shutters have closed. Both ends support gate widths from 5 to 9 m.
- **Kickoff hatch.** The amber-and-petrol ball rests on a flush round hatch with a contact shadow. After either team scores, the next ball waits beneath the closed shutters. The opening slit reveals its amber shell as it rises. Once the ball reaches floor height, the shutters close beneath it. The hatch stays shut during ordinary play and kickoff lighting rehearsals. With reduced motion the new ball appears already in place. The sand-coloured SKIRMBALL wordmark sits below the ball, with outlined Barlow Condensed ExtraBold Italic lettering and a forward lean of about 13°. Only the name is painted.
- **First touch after a goal (Stadium trial).** The opening ball is neutral. After a goal, play continues where the Challengers are. During the 1.25 s centre lift the painted circle and eight hatch LEDs light up in the conceding team's camp colour. Challengers inside are pushed radially beyond the circle without damage, and a dash cannot enter it. At delivery the circle returns to its normal markings and both teams can enter. Only the conceding team can collect the ball. The hatch holds its colour until that first touch, when ordinary tackles, passes and interceptions resume immediately.
- **Match cues.** The match lighting profile keeps the markings steady in pale mint. Kickoff briefly lights the whole centre circle. A goal tints the dashed rings and continuous court markings in the scoring team's colour. A brighter crest runs along the receiving goal, the camp boundaries and the halfway line, around the centre circle and into the far end. The LEDs return to the desk look as the cue fades. Reduced motion keeps the goal accent local. Rehearse either goal or kickoff in the Stadium lighting desk.

The default court measures **80 × 44 m** across the original bowl. A 7 m mouth and the original 8 m rear deck at each end leave 64 m between the goal lines. The same court serves both formats. Rows follow its whole perimeter. The 2v2 and 4v4 locker rooms use the same neutral industrial floor, lamp and grate artwork at the same physical scale.

### Playing the Stadium trial

Choose **Jouer**, then a Challenger. A single physical controller or the keyboard drives the selected player. The remaining players use practice AI. The camera follows play and **Cadrer** shows the entire arena. **Devant mon vestiaire** places the selected Challenger near the actual approach for inspection. Walk to the door, visit a terminal, return to the field and resume play. The ordinary route from the field works without this shortcut.

The approved articulated pose, ball handling, charged pass, through pass, shot, clearance, tackle and cover modules run in court coordinates. The ball measures approximately 0.74 m on its long axis in the glove, in flight, on the centre lift and in the net. The live shot supplies its lateral crossing and direction to the net. Scoring triggers the lighting cue, collection tray and the next centre ball. The goalie, shop economy, full neutral fleet and simultaneous local control remain playtest or implementation topics.

## Starting equipment and purchases

Before kickoff, each player uses a loadout screen. Everyone chooses from the same **fixed, non-random starting catalogue** within a maximum credit budget. Favour a few consequential choices with strong, distinct uses. **Up to three active capacities** is the working limit for the ball test, so reaching a capacity during a possession stays practical.

Use the existing automatic plasma rifle, impulse launcher, folding turret, companion drone, shield, reflector, healing kit and speed booster as the first selection to test. The pistol is included in the handling study as a potential rival to the automatic rifle. Its place in the match catalogue is open. The sniper remains available for handling comparisons while its range needs a shared-camera test. Deployed equipment and sustained personal effects can keep working when the player switches back to their weapon.

During play, each Challenger has **two personal terminals** in the team locker. Each terminal displays one capacity. This gives four terminals per locker in 2v2 and eight in 4v4. Only the owner can buy. In the Unity match, face the terminal and press Square. Both offers rotate every 30 seconds. The web trial starts everyone with a rifle, impulse launcher, heal and 12 practice credits. A purchase replaces the active slot. L1/R1 or B/N selects the slot. There are four recovery stations on the field, two per camp.

Passives can join the catalogue and terminals later. Start playtesting with the existing active capacities. The possible allowance of up to five passives, final belt size, opening budget, prices, offer cadence, handling of a full belt and sources of match income are open.

## Decisions that still need the playable court

For the next Stadium review, overlay the measured pass range, full through-pass distance and clearance landing point on the proposed 80 × 44 m court. Play both wings in both directions. Check whether a marked receiver can reach the ball before the defender and whether a goalkeeper can read a fully charged shot. Use those observations to settle goal width, cover placement and court scale together.

Compare the Unreal build with the playable 2v2 and 4v4 reference. Profile the full crowd, lighting, combat effects and selected fleet together within the 8.33 ms presentation budget. The browser drills supply control and visual references. Record display timings separately for each packaged target.

- **Scoring and restarts.** The approved match ends at 20 goals or after five minutes, with a golden goal on a tie. The new Unity trial makes the ball available to either team after the centre lift has cleared the circle. Compare the authored radius with 9 m and optionally reserve the first pickup for the conceding side. Recheck goal-line contacts and final-whistle feedback in the port.
- **Possession tuning.** Test the balance between a solo carry and passing against an active defender. Tune pass range, ball speed, assist lead and throw charge against the real dash. Resolve simultaneous contacts. In 4v4, check how the D-pad selects among multiple eligible runners.
- **Controller feel.** Try a goal shot while running across the goal face. Decide how the stride continues while the left stick aims. Compare the feel of charging R3 for a clearance with charging Triangle for a through pass. Check a pressured clearance, a first-touch pass and a directed pass into space on physical pads.
- **Curved-cover playtest.** On each wing cover, start on a straight section and keep the stick held through the bend on each face. Stop halfway around, reverse, then continue to the free end and try aiming out and returning. Check for a snag, a sudden turn, clipping or losing contact. The ball study exercises this continuous attachment on two test wings. Compare both faces against the actual Stadium geometry at match scale.
- **Court and danger.** Repeat an attack on the covered and open courts. Try a direct central pass, a switch of wings at halfway and a wide reception followed by a sheltered run to an open annex. Check whether each route is worth choosing under pressure. Compare the number of useful passing angles and the defender's chance to recover. Watch whether the ball stays visible during a neutral volley and whether leaving for an annex is worth giving up a teammate on the pitch. Tune the number of active robots against 2v2 first.
- **Service timing.** Set dirt threshold, reinforcement density and ambulance pickup/return time against a live match. Zero damage and immunity to push/pull are specified. Collision with other players, projectile passage and aim-lock eligibility around the ambulance remain open.

Try the same attack twice. First leave the wing open and let the carrier run at goal. Then have a defender close the lane while the teammate makes an overlapping run. Watch whether the carrier spots the pass, continues the run or takes the shot, and whether the defender has time to act on that choice.
