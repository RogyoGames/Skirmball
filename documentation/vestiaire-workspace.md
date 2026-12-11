# Vestiaire study

The production centre's **Vestiaire** tab runs a four-seat, local browser study at `#vestiaire`. It keeps the centre's existing application identity. The browser workspace is a design reference for the Unreal team.

## A repeatable trial

1. Choose a situation and a player in **Préparation**. Each of the four seats has its own three equipped items, active slot, starting health, balance and two personally priced offers. Click a numbered slot to make it active. The catalogue's prepare button installs its item into that slot. Selecting another player's preparation preserves the previous player's edits.
2. **Lancer cet essai** copies the entire preparation into a fresh trial. Editing the preparation leaves a running match intact. **Rejouer** restores the last applied setup, including all balances and both unsold offers for each seat. The preparation survives a browser reload on this device. Purchases last one trial.
3. **Cibles mobiles** gives opponents a repeatable lateral run. Enable their return fire to exercise the shield and reflector, or start a player below 150 HP to exercise healing. **Match 2 contre 2** retains the sport AI and ball. **Devant la porte** starts the pilot at the physical entrance. **Deux vestiaires ouverts** starts one shopper in each room while the other two seats continue play.
4. Click a player's HUD header to take control in the same trial. On a standard controller the left stick moves. The right stick aims on court. Inside a room its vertical deflection switches the offer card between its effect and its statistics. The keyboard and mouse controls are listed in **Commandes**.
5. Cross your team's court gate without carrying the ball. A straight side panel opens while at least one teammate is inside. Each player owns two stations. Walk up and face one or click a station to walk to it. Select the equipment slot to replace. The player card shows the offer, price and replacement. A successful purchase charges that player once and replaces the active slot. Owned items, sold offers and insufficient credit prevent purchase. Walking back through the doorway closes the panel when the last teammate leaves. Both teams can shop simultaneously.

## Rules and presentation

The WASM adapter compiles the project's portable sport referee. The court, door coordinates, ball, shot rules, defensive fields, active targeting, emitter behaviour and Challenger drawing/geometry programs come from the shared sport rules and authored rig. The browser advances the referee at 120 Hz and resolves grip and muzzle positions from the authored rig. The canvas presents that state with study-specific markers, shots, impact drawings and a simplified stadium broadcast.

The upright room plans override only the copy of the locker translation unit compiled for the study. They keep both real gate transforms. Laboratory stock, prices and budgets are independent of match score. The range, optional target fire, preparation UI and replay belong to the study. The fleet is disabled. Capacity ranks, long-term progression, bosses and future catalogue entries are open design topics.

## Build and verification

Run `bash tools/vestiaire/build-rules.sh` from Linux or WSL with the WASI SDK. Set `WASI_CXX` to the SDK's clang++ path when needed. The script writes `builds/vestiaire-rules/match.wasm`. Rebuild it when the adapter, locker plan or the portable referee inputs change. The viewer builder compiles a missing WASM artifact on first use (through WSL on Windows). It adds the authored geometry, ink and a finite list of media to the published frontend.

Use the project's isolated test workspace, staged viewer, fixture host and Chrome Headless Shell. Run `node assets-bank/tests/viewer/vestiaire-check.mjs SPACE_ID --capture` against that fixture. It exercises the visible dual-room purchase flow, physical gate entry, shopping at the second station, return to court, replay, independent wallets, all ten items, AI ball play and persistence across reloads.
