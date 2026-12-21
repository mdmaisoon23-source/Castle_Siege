# What this build is, and what it is not (21 Dec 2026)

Plain answers to "how close is it?", kept honest: only things proved on the harness or the emulator are claimed.

## In and working
- Village: 10 building types plus the Keep, levels 1-10, four builders, move mode (drag and snap, walls turn on
  tap), repair after a raid, storage caps that actually bite.
- Economy: food/wood/stone production and trickle, gold from objectives and battles, pennants from campaign stars.
- Timers that keep running while the game is closed: builds, upgrades, University research (5 tracks x 5 levels),
  the army training queue, the peace treaty.
- Shop: crates with a storage check, hero training to level 5 for each of King and Sultan.
- Army: 6 troop types with food/wood/stone costs, camp capacity, training queue with a gold finish.
- Campaign: 10 castles, stars, loot, replay. Battles: squad deployment, targeting, hero abilities as charges
  (x1..x4 per battle), loot banked against his own caps, result card with what was left behind.
- Defence: raids happen while he is away (never during a peace treaty), the card reports the losses that were
  actually taken, the defence replay re-runs the fight, and the Battle Log keeps the record.
- Objectives with gold rewards, a "NEXT" tracker on the village screen, the Battle Log.
- Save: versioned file, backup, damaged save kept as castle.sav.bad and announced, read-only folder banner,
  export/import to and from the phone's file picker.
- Delivery: signed arm64 APK that installs over the last build, Windows zip from GitHub Actions with the
  extract-first warning, edge-to-edge landscape with a full-screen layout that scales from 900x600 to 4K,
  touch controls (tap, drag to pan, pinch to zoom), version string on Settings.

## Approximated, deliberately
- Art: the original's painted hero portraits and per-building animation frames are not in; the game uses the
  sprite sheet and overlays it has. Undated - it needs hand painting, not code.
- Hero abilities are a charge count per battle, not a cooldown timer with an animated effect.
- Defence is auto-garrison: the garrison fights where it stands. Real-time defender placement is not in.
- Economy and upgrade numbers were tuned to the campaign curve and then left alone by his instruction.
- Castles 6 and 7 were not rebuilt (his instruction); the generated opponents follow the same curve.

## Not in, and why
- PvP against other people: needs a server that costs money. His rule is free tooling only, so it is out until he
  says otherwise.
- Anything that spends real money: there is no shop, no currency purchase, no ads.
- A store listing: he asked for the download link only, no publishing to a store.
- iPhone build: Android and Windows only.

## Caveats that are still true
- The arm64 APK has never run on a real phone. It is proved on an x86_64 emulator with touch and on the desktop
  build, and every build so far has installed and launched there.
- Pinch zoom is proved with two synthetic fingers through the phone's input path, not with a real two-finger
  gesture on a physical device.
- The Windows exe cannot be executed here (this machine is Linux), so the zip is verified by its contents, not by
  running it.
