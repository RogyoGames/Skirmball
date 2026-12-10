# Level authoring

A level is a named JSON document shared by the Level Editor and its local trial. Open Level Editor in the Skirmball production centre. Select an existing level in Niveau ouvert. Nouveau opens a rectangular four-point court with one robot gate, one annex vestibule, base equipment and an empty event list. Fichier contains naming, duplication and JSON import and copy. Save to make a level available on another device. Duplicate a level to branch it. A browser keeps its own unfinished drafts. Concurrent saves use the revision last read from the centre.

## Stadium

The reference contour matches the original drawing at 50% smoothing. Click an edge to split it, drag a control point to move it and use Delete to remove the selection. Draw a closed loop or supply a seed, base width, depth and anchor count. Generated poses become editable data. Drag the background to pan with a mouse or one finger. Select doors and equipment directly on the drawing to open their properties. Drag an object to move it. Placer sur la carte arms placement by click. The arrow keys pan a focused editing map. The equipment position lock applies when replacing the field. The plan exposes portal locations as fractions of the perimeter and equipment poses as coordinates and angles. The reference contains five robot gates and three custom entrances. Add or remove either type and change its width. A new custom entrance gets its own attached rooms. The level keeps at least one entrance of each type. From Equipment, remove or restore optional fixtures and lift covers. Unresolved event targets are flagged before a trial.

## Stands and doors

Dragging a control point keeps each door at its relative distance along the wall between its two neighbouring anchors. The editor updates the tier bands, the doors and the equipment during the drag. Releasing the point rebuilds the seats. A placement conflict keeps the stadium visible and identifies the correction needed before rehearsal. A self-crossing contour stays editable in the plan view.

The renderer samples rows along the stadium perimeter, checks seat footprints and reserves the equipment doors. Robot gate markings stay upright on screen as the opening follows the wall. The five reference gates carry A through E. Each additional robot gate displays its number. Custom entrances run beneath the upper audience. Rows and attendance can be edited. The original drawing retains its original crowd at reference dimensions and attendance. Other configurations rebuild the rows. The renderer checks the actual rasterized floor, gate visibility, seat visibility and SVG references after each completed change.

## Custom zones

The three authored under-stand routes retain their original door-local floor, islands, cabinets, spools, loot and layered vector art. The northeast Décors maze contains the metal vestibule, transit and service galleries, greenhouse, saloon and snow hall. The north Technical Reserve admits the pickup. The southwest Boss Fork contains a guarded vault. The original numbered generator builds loops, foot-only bottlenecks, wider galleries and themed rooms from its seed.

Select a gate in Salles, choose a room and use Cadrer la salle to inspect its artwork at walking scale. Parcours entier fits the whole layout. Tester ce parcours opens that gate for an isolated rehearsal, with the crew at the threshold. Follow the route, choose an item near a crate, collect it and return to the court. The under-stand cutaway expands from the sill to 15 metres indoors. The boss protects the vault until defeated.

Décor, caisses et murs exposes the exterior and island vertices, furniture, crate contents, and guardian positions. Drag a marker, enter coordinates or split a wall by clicking the selected contour. Manual rooms and tunnels can extend the original architecture. Construction libre offers a fully authored room graph with adjustable width, curvature and themes. Applying a different route is undoable. Existing saved drafts retain their data.

## Timeline and trials

In Scénario, choose the wave, crew count, robot cap, receiver, time limit and victory condition. An event records its cue, delay, action, target, repeats and wave. Robot groups have a roster member, entry location, interval, formation, behaviour and count per crew member. Choose a spatial target from the list or directly on the map. Door and room names are shared by the map, the event editor and the rehearsal journal. The document retains stable identifiers when a door moves or a room is renamed. Chain actions to a group clearance, hatch opening, room entry, pickup or previous event. A hatch waits when occupied. An open lift can bring the pickup, a supply crate or a solid barrier onto the court. Le Fer à cheval includes a scheduled supply delivery. Playback runs at 30 simulation steps per second. Pause, advance one second or scrub through recorded input. New input after rewinding branches the rehearsal.

Arrow keys or ZQSD move the selected crew member. Space fires, V boards or leaves the nearby pickup, E collects and Tab switches crew members. Touch controls are available on the map. This rehearsal uses simplified robot movement and contact damage. The roster art and the full combat specifications remain in the sprite bank and arena design. Production game integration belongs to the Unreal project.

## Coordinates and reconstruction

The reference uses nine drawing units per metre. The court and equipment use the same planar coordinates, with x growing rightward and y downward. A two-value anchor stores a position. A six-value anchor also stores incoming and outgoing cubic handle offsets. Gates store their fraction of total perimeter length and follow the local tangent. Annex rooms, widths and bends use metres in the door's local frame, with negative local y leading away from the court. Equipment poses store drawing x, y and rotation in degrees.

A future runtime reader can transform the resolved coordinates into its ground plane and construct the court, gates, stands and rooms from those values. Preserve room, gate, equipment and event identifiers when moving geometry. The compact level document contains the working layout. The vector source and sprite bank own its appearance. The maintained structural contract is [level.schema.json](../../assets-bank/schemas/level.schema.json).
