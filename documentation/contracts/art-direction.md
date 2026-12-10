# Skirmball art direction

Use the accepted Skirmball court as the visual reference for stadium work. Keep its teal playing floor, ivory paint, warm safety lights and tiered audience. The centre-court mark belongs to the sport. Under-stand routes use illustrative scenery, lighting and nonverbal navigation marks. During play, scenery starts beyond the entrance threshold.

Sprites use a true overhead view, stable silhouettes, material-coloured outlines and a common physical scale. Compare changes against the accepted frame at gameplay size. Keep the approved robot liveries, moving components, emissive layers and timing in their existing packages. The design and roster decisions are in [Skirmball match rules](game-rules.md).

## What worked in the Challenger and fleet passes

### Draw the mechanism through its full movement

The Challenger's shoulder looked detached in a turn. In the revised pose, the bearing follows the chest, the plate follows the upper arm and the sleeve continues into the gauntlet. Both palms sit underneath the rifle. The shoulders swing with the stride during a sprint and settle when the player aims. The planted forefoot gives the whole chain a fixed point while the heel turns. These relationships make a stronger lean possible while keeping the soldier seated in the exoskeleton.

Start with a difficult pose such as a tight turn under load or a hand returning to the grip. Trace the outline through the joint. On rigid parts, use curves that meet cleanly and give the casting enough thickness to contain its pin. On cloth, carry one outer contour across the folded elbow. In an overhead view, showing a little more of the far helmet rim as the crown leans conveys weight. Give the outer silhouette the strongest line and use finer, material-coloured strokes for seams. Two curved marks describe the helmet crown at play size.

### Carry the same object from the locker onto the court

Choose the feature a player can recognize at thumbnail size, then draw it closed, carried and in use. The turret keeps three folded feet in its icon. During deployment those feet spread before the gun head rises. The green healing flask has one glass reservoir and a pale cap. It clips to the left belt bearing and follows the pelvis through a turn. The amber booster has a rounded turbine housing with two outlets. Colour, silhouette and motion each help distinguish the two when both are active. Reuse the same contours wherever the same piece is visible.

For a new machine, borrow a recognisable construction detail from the fleet. The companion uses the Rapide's notched round casting in a friendly livery. Its two fan housings turn with its travel direction while the gun tracks a target on a separate bearing. At arena size the player can read both where it is going and where it is firing.

### Match the picture to the event

The Rapide chooses its eight travel directions from its displacement after collisions, relative to its chassis heading. When the direction changes, it enters the new clip at the pose with the closest foot positions. A turn in place uses its own pivot. The firing pose commits to a heading and the projectile starts at the corresponding muzzle. On the Barricade, part of the turn is already drawn into each frame. Account for that angle once when placing the sprite in the world.

Check the source before redrawing a blurry unit. The Lourd's walking silhouette was 340 pixels wide in the bank. An intermediate sheet reduced it to 60 before the arena enlarged it. Restoring the native pixels, trim offset, pivot and pixels per metre recovered its detail at the intended size.

### Combat VFX

The owner singled out the grenade explosion and endorsed the full set of effects in the Challenger web trial. Use that encounter as the visual reference when adding an effect. Watch it once at play speed and identify what a player can tell from its position, shape and timing.

**Grenade.** The marks on the floor show the blast radius around the intended landing point. The detonation starts at the landing point. Paint the outer shapes of the plumes together, then their orange interiors, then the hot highlights. This lets several lobes read as one mass around a pale core. Vary their size, bearing and start time so the silhouette breaks unevenly. Fragments travel beyond it. The core burns out first, warm orange cools into grey-green smoke, and gaps reveal the teal floor again. The whole effect lasts about 0.7 seconds. That timing belongs to this grenade.

**Fire and impact.** The muzzle lights the nearby floor blue for an instant. A widening pressure front follows the barrel axis, then the cyan projectile carries the eye across the court. The Rapide and Lourd use the Diffuseur orb's rim, core and reflection in red. Diameter and travel speed tell the two shots apart. At contact, the struck plate throws off fragments and a damaged hull briefly flashes red. A critical hit gets a larger, warmer accent. A shield block produces a curved glancing mark and a zero. All three damage readouts rise on the same beat, so a burst stays readable.

**Aim and movement.** The four lock-on arcs turn quickly as they close on the target, then settle into a slow rotation with a small change in radius. Three strokes trace the actual dash path, even when the Challenger fires sideways. The speed boost leaves two shorter amber trails from its outlets. The wall contact mark stays on the face supporting the Challenger and takes the player's colour.

**Equipment and enemy effects.** Show where the force acts. The shield panel facing an incoming shot dips and brightens. The reflector bends locally along its forward arc. A heal pulse appears in the mounted flask. The turret fires mint bolts and the companion fires gold ones, so the player can trace their fire while using another capacity. The Artillerie's ground mark stays at the predicted landing site while its shell travels. For fleet attacks and destruction, play the bank effect with its owning action so contact, release and recovery agree with the robot's pose.

Review overlapping effects in a live encounter. During a firing dash, the trail should explain the Challenger's travel and the muzzle should still show the direction of fire. During a detonation, watch for the instant when the next incoming orb becomes visible against the cooling smoke.

### Review the transition that exposed the fault

1. Keep the previous revision and replay the same input in both. For the Challenger, use a straight sprint, a sustained circle in each direction and a transition from running to aiming. The gait and ground contacts provide a baseline while the upper body is redrawn.
2. Freeze the frames either side of the change. Follow the planted boot, shoulder joint, grip or muzzle. Correct the first frame where the parts separate, the heading jumps or the shot leaves the wrong port. Replay the whole motion at normal speed.
3. Judge the result at arena size beside related units. For equipment, compare the locker icon, the hand, the harness and the deployed object. For an explosion, inspect ignition, maximum spread and dissipation with a target on screen.
4. Give a recurring fault a focused check. The Challenger check replays the same inputs and compares feet and body travel. The fleet check exercises all eight Rapide directions, bounds its turn rate and verifies the shot origin. The final visual judgment comes from watching the encounter, and handling is judged on the controller. [Visual review](asset-visual-review.md)
