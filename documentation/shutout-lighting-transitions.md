# Shutout lighting transitions for Unity

Archived prototype lighting notes. These cue studies document the original experiment. Current in-game lighting decisions and validation belong to the Unreal project.

Open the match rehearsal to see the timing at half, normal or double speed. It starts with the house lights, passes through two short bursts of action, interrupts the last alert and returns the desk to its original look. The rehearsal schedules lighting events only. The Unity combat director also recalls these cues from gate, warning, blast and wave-clear events.

## Importable reference

The [show score](shutout-lighting-score.json) supplies the preset timings and exact rehearsal cue times to the web player. The [reference mixes](shutout-lighting-presets.json) contain three starting profiles and three cues resolved from the Match profile. Each value inside `profiles` or `cuesFromMatch` is a complete schema-3 desk export that can be imported individually. The same format carries personal looks. The reference exporter regenerates the catalogue and its `--check` option detects drift.

Each mix owns `channels`, two `heads`, five `fx` settings, ring `direction`, halo `glow`, hold time `duration` and `transition`. All times are seconds. Intensities are percentages, lens diameters are metres, effect speeds are metres per second and colours are sRGB hex. The web drawing uses nine scene units per metre. In Unity resolve world positions in metres. The preset's projector coordinates in point mode are percentages of the field bounds.

## Cue timing

| Field | Playback rule |
| --- | --- |
| `transition.enter` | Common fade time when taking this look. |
| `duration` | Hold after the last scheduled entry track finishes. Zero holds until another cue or a manual return. |
| `transition.exit` | Common fade back to the stored pre-cue look on manual or timed return. |
| `transition.tracks[id].enter` or `.exit` | Optional `delay` before starting and `fade` duration. Missing delay means zero. Missing fade inherits the common time for that edge. |
| Common time of zero | Cut the entire edge immediately, including tracks with overrides. A track fade of zero with a positive common time makes that individual track cut at its delay. |

Track IDs are the channel keys, `head0` (west), `head1` (east), `glow`, and the keys of `fx` prefixed with `fx.`. An FX track's delay is measured from the cue, not from its geographic arrival. For example, a tier wash held until 0.8 s starts propagating from its origin at 0.8 s. Strength, propagation speed and travel distance remain distinct.

## Sampling and interruption

1. Advance one show clock per arena. Share the sampled state across all cameras. Subdivide a step crossing a scheduled event at the event time. Freeze keeps the playhead, projector position and ring phase fixed while allowing camera inspection.
2. On cue arrival, capture the current rendered channel values, active effect layers with their weights and travel clocks, and both projector aim points in world space. Keep the original manual look as the return destination across successive live cues.
3. For each track compute `u = clamp01((elapsed - delay) / fade)` and `w = u*u*(3 - 2*u)`. At a zero-length fade take the target at the delay. Interpolate intensity, width and speed from the captured values. Convert sRGB colours to linear light before interpolation and convert back when comparing with the web swatch.
4. For a projector, resolve the new actor, point or receiver each sample. Interpolate its captured aim point towards that world position with the projector track's weight. Derive the fixture direction from that point. A moving actor remains trackable through the move. A cue arriving during the move captures its intermediate aim point.
5. Keep the angular phase of the receiver ring. Integrate angular velocity, including its sign, through the change. Keep the modulation clocks of the rim and other pulsing lamps. Blend between pattern weights if the pattern changes.
6. A running effect with matching movement settings keeps its age and travelled distance. When the effect type of motion, origin or grouping changes, fade out the existing layer while fading in the new one on its own clock. A cue interrupting that crossfade captures **all** visible layers. A newly enabled effect starts its travel clock at its scheduled start. Disabling an effect fades its contribution to zero.
7. Danger, Explosive and Victory take their destination values from their authored mixes. A new named cue starts its entry immediately from the current output. Only an explicit or automatic return uses the outgoing cue's exit timing. Changes made to an individual track at the manual desk take effect on that track while the remaining scheduled tracks continue.

## Wall and receiver neon

Open the two-circuit view to see the upper wall and receiver in one frame. Each of `channels.rim` and `channels.zones` owns its wave settings. The receiver core is a separate circuit.

| Cue data | Physical interpretation |
| --- | --- |
| `pattern` | `travel` moves the crest, `pulse` breathes in unison, `blink` switches all emitters on that circuit together, `steady` emits at the selected master intensity. |
| `level`, `base`, `depth` | Percentages. For an animated pattern emission is `master × (base + (1 − base) × amplitude × envelope)` with normalized parameters. With master at 80%, base at 25% and amplitude at 50%, the trough is 20% and the peak is 50%. Base zero and amplitude 100% give genuine darkness between lit intervals. Unpowered glass stays visible as material. |
| `shape`, `span`, `softness` | Bell, asymmetric comet or flat band. Width occupies 5–100% of one repeat. Edge softness at zero gives a hard edge. Increasing it extends a smoothstep ramp inside the width. |
| `crests`, `speed`, direction | One to eight repeats around the loop. Speed is 0–200%. At 100% the wall travels 210 drawing units/s (23.3 m/s); the receiver makes one turn every 4 s. The wall stores its sign in `rim.travelDirection`; the receiver uses the mix's existing `direction`. |
| `period`, `duty` | A pulse or blink cycle is 0.4–8 s. Blink is on for 5–95% of that period. Reduced-motion mode presents a steady level. |

The sharp face uses continuous position along a tube and the angle of each receiver LED. For Unity, bake a normalized perimeter coordinate along the raised wall mesh, aligned to the full closed playing boundary. Preserve distance through gaps between fixtures and through gates. Both the body of light and its spill sample the same wave; a zero value emits neither. Each circuit has its own travel phase and beat clock. Changes to speed or direction preserve phase. During a live look change, blend the contribution of the old and new waveforms, including different crest counts, from the currently displayed mixture. An interrupted cue keeps moving.

Wave reference and defaults · Numeric acceptance checks. Schema-1 and schema-2 profiles without the new fields receive the circuit defaults while retaining their stored intensity, amplitude, movement and colour.

## Victory at the gong

| Time after gong | Direction |
| --- | --- |
| 0–0.20 s | Wall faces reach emerald green. |
| 0–1.00 s | Both moving heads converge on the active player from their current aim points. The demo uses the controlled player. A Unity match event can supply the player credited with the decisive action. |
| 0.12–1.12 s | The steady terrain light changes colour. The separate floor wash starts at the gong and spreads out from the receiver. |
| 0.80–2.00 s | The steady stands light changes and the tier wash begins travelling. The steady stands transition ends at 1.80 s. |
| 1.10–1.55 s | Crowd participation rises as the ola travels around the seats. |
| 2.00–8.20 s | The default live cue holds its completed look for 6.20 s. A normal live return takes 1.40 s. The rehearsal director issues its own return at show time 32.00 s. |

The decisive rehearsal interruption is at 23.85 s, only 0.85 s into a three-second Danger entry. At normal speed the entire rehearsal lasts 33.40 s, including the exit.

## Unity implementation and acceptance

The current Unity combat build has its own day/night and vehicle lighting. In the Shutout scene give the show player ownership of these broadcast tracks. Gameplay publishes a cue and optional actor or world position. Presentation resolves those references and applies the shared sampled frame to lamp emission, local spill, terrain and stand masks, projector aim and crowd poses. Separately retain the authored material colours and the two independent travelling washes.

Use the deterministic playback checks as porting vectors. Black to white reaches `#bcbcbc` halfway through a one-second fade. Interrupt Danger with Victory and compare the last Danger frame and first Victory frame at the same timestamp. The wall colour and projector aim coincide at that boundary, the rim and ring retain phase, and the outgoing fixture wave keeps its age. Verify the 0.20 s wall endpoint, the 0.80 s tier launch, a track-specific exit delay, and an immediate cut. Repeat with split cameras and a paused show clock. A schema-1 mix loads with zero common entry and exit, preserving its original cut behaviour.

The Windows player shares the authored transition, profile validation and neon-wave scripts with the reference. The Unity renderer uses a baked fixture field, a continuous show clock, two world-space moving heads and a batched audience. The [stadium verification](C:/Users/user/Desktop/ILS/builds/reports/unity-arena/stadium-integration/verification.md) records the desktop player conditions, timings and remaining visual and performance coverage. Console performance requires a hardware run.
