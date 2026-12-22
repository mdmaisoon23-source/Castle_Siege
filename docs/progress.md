# Progress
- 2026-12-07 clone-build branch created, Linux headless build working.
- 2026-12-07 Phase 2 step 1 persistence test: PASS. Home resources + building layout survive Home -> Battle -> Home and a full process stop/restart.
  - Tested: fresh start (no save) -> Play -> Move mode -> dragged the Mill on grid (3,5) to empty courtyard cell (4,4) -> Attack -> Battle! -> red X (no troops deployed) -> Home -> stop -> restart -> Play -> Home.
  - Save evidence: `save/castle.sav` line 38 changed `building 3 5 7 0` -> `building 4 4 7 0` and stayed that way after the round trip and restart. Building lines at stop vs after restart are identical (`diff` clean). Resources persist: at stop 51121/53049/17827; restart Home HUD 51,300/53,193/17,849 matches that plus the documented trickle (~9 s elapsed), autosave later 51,718/53,527/17,901.
  - Screenshots: /tmp/persist_0_title.png, /tmp/persist_0_home.png, /tmp/persist_0_move_mode.png, /tmp/persist_1_moved.png, /tmp/persist_1b_move_off.png, /tmp/persist_1c_hero_select.png, /tmp/persist_1d_battle.png, /tmp/persist_2_returned.png, /tmp/persist_3a_restart_title.png, /tmp/persist_3_restart.png, comparison /tmp/persist_evidence_compare.png.
  - Note/bug: none blocking. Minor: drag target is computed from the cursor as a grab-point (code adds kTH*0.6), so dropping at the visual footprint centre lands ~1 tile lower; use ~40 px above the intended cell centre. The blue well's tall neighbour (Mill, depth 9) captured the pick at (588,345), so the Mill moved instead of the Well - expected pick-by-depth behaviour, not a persistence bug.
- 2026-12-07 Phase 2 step 2 Army data: `src/game/ArmyData.h` added (7 troops: Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan) with food/wood/stone costs, train seconds, housing; every value marked ESTIMATE (wiki 403).
- 2026-12-07 Phase 2 step 2 save: `Save.h`/`Save.cpp` v2 now persist `army` counts and the sequential `training` queue (`trainingentry troop remaining total`); old v1 saves still load. Build + /tmp round-trip test PASS.
- 2026-12-07 Phase 2 step 2 Army scene: `ArmyScene.cpp` added (7-troop list, portrait top-half, owned counts, costs/time/space, TRAIN buttons, 50-space camp bar, sequential queue with countdown + progress, saves via Save v2). `Engine.h` declares `CreateArmyScene`; CMakeLists registers the file; Home Army button opens it and Home autosave now preserves loaded army/training (buildings cleared before rewrite to avoid duplicates). Build PASS.
- 2026-12-07 22:12 Recorded full-flow run (Title, Home, Army training queue, hero select, battle deploy). Findings: battle troop bar still shows fixed x24/x16/x8/x4/x3 (not linked to Army counts); Army portraits blank; my scripted deploy clicks did not finish a battle (no result screen in the clip).
- 2026-12-08 Phase 2 step 3 battle army wiring: `VillageScene.cpp` `InitBattle()` now loads `save/castle.sav` and sets each `counts_[i]` from `save.army[i]` (clamped >=0) when the save exists, else falls back to the old `St(i).count` defaults; `startCounts_[kUT]` snapshots the battle-start counts and `Finish()` reports losses as `max(0, startCounts_[i] - counts_[i])`. No new saves/balance changes; loot banking untouched. Build PASS (`cmake -S . -B build && cmake --build build -j4`). Live test with save army `2 1 0 0 0 0 0`: troop bar showed Infantry x2, Archer x1, others x0, King/Sultan FALLEN (previously x24/x16/x8/x4/x3 + heroes x1); dragged 2 Infantry + 1 Archer out, clicked X -> Defeat result screen with no crash; `battlelog.txt` recorded troop losses `2 1 0 0 0 0`. Replay restored x2/x1 from the save, confirming InitBattle refreshes on replay. Screenshots: /tmp/cs_verify_battle.png, /tmp/cs_verify_deploy2.png, /tmp/cs_verify_finish.png, /tmp/cs_verify_replay.png. Caveat: with save army at 0 heroes, King/Sultan show FALLEN (army-driven, accepted).
- 2026-12-08 Army portraits: `ArmyScene.cpp` now draws real troop portraits from `assets/ui/troops_packed.png` in the list and training queue, matching `VillageScene::TroopIcon`. Fix: `DrawPortrait` calls `LoadTexture` every frame (kicks off the async decode / cheap cache hit) and uses the full-height UV `{i*128/896, 0, 128/896, 1}` (the `_packed` loader folds the alpha silhouette row away, leaving 896x128). Previously the handle was cached in `OnEnter` while still the white placeholder, so thumbnails stayed blank white. Build PASS; screenshot /tmp/cs_army_fixed.png shows Infantry/Archer/Cavalry/Templar/Catapult/King/Sultan portraits replacing the white squares.
- 2026-12-08 13:05 Build screen list (BuildScene.cpp, BuildingData.h, costs ESTIMATE) opens from Home hammer button. No place/construct action yet.
- 2026-12-08 Build button per row: BUILD deducts food/wood/stone, saves (Save: new 'built' line, counts per type bought-not-placed), shows xN and a status message, greys out when unaffordable. Tested headless: 2 Barracks + 1 Mill -> save 'built 2 0 0 0 1 ...', resources deducted. Next: place-building on Home.
- 2026-12-08 Place-building: bought buildings (save 'built' counts) are auto-placed on the first free courtyard tile when Home opens, saved as extra 'building gx gy level flip type' lines (Save: optional 5th token), movable in Move mode. Tested: 2 Barracks + 1 Mill + 1 Archery bought -> 3 new buildings on Home, built counts reset to 0. Next: Upgrade screen.
- 2026-12-08 Upgrade: select a Home building, Upgrade button deducts level-scaled ESTIMATE cost (100*L food/wood, 50*L stone), max level 10, saved. Tested Keep 7->9.
- 2026-12-08 NOTE: commits 71a02cd (Build button), 49d4ec3 (place-building), 4c024b9 (Upgrade) were hand-written by the Instinct agent because OpenCode was not installed in the new sandbox. OpenCode 1.19.6 now installed (npm, ~/.local/bin); later steps are written by OpenCode (opencode/deepseek-v4.1-flash-free) and tested via scripts/game_mcp.py.
- 2026-12-08 Procedural audio: Audio_Synth.cpp (SDL callback, synthesized click/build/upgrade/battle blips + quiet 8-note ambient loop, silent fallback when no device) replaces Audio_Null on Linux; PlayEvent("ui/click") on Build/Upgrade. Builds; headless 8s no crash (ALSA unavailable -> silent fallback).
- 2026-12-09 Upgrade screen (OpenCode-written): new `src/game/UpgradeScene.cpp` lists every placed building with level and next-level cost, per-row UPGRADE button (deducts cost, saves, click sound, disabled when unaffordable or max level 10), scrollable, back to Home. Home gained an UPGRADE button above the hammer. Tested via game MCP: Keep 9->10, cost deducted and persisted; screenshot-verified.
- 2026-12-09 Real stats fetched: the wiki 403 was a wrong domain (ageofempirescastlesiege instead of age-of-empires-castle-siege). Pulled real per-level tables for the Keep, all 10 clone buildings and 5 mappable troops via the wiki API into docs/spec/buildings.md and docs/spec/troops.md (sources cited inside). King/Sultan have no real counterpart and stay ESTIMATE.
- 2026-12-09 Real stats in code (OpenCode-written): BuildingData.h build costs and a new per-type kUpgradeCosts table now use the wiki values from docs/spec; ArmyData.h train cost/time/housing real for 5 troops (King/Sultan remain ESTIMATE, no real counterpart). HomeScene inline upgrade and the Upgrade screen share BuildingUpgradeCost(); unknown-type old saves keep the 100*L/50*L fallback. MCP-tested: Barracks bought free, upgraded 1->2 (1,300 food) and 2->3 (3,000 food), exact wiki costs deducted and persisted; max-level rows show disabled MAX.
- 2026-12-09 Real economy (OpenCode-written): Home production now sums per-building spec rates by type+level (Farm->food, Mill->wood, Quarry->stone) at kTimeScale=144 (1 game hour = 25s, preserves L1 pacing). Storage caps = base 150k/150k/67.5k (clone design choice) + Silo food / Lumberyard wood / Storehouse stone per spec tables; recomputed on load, buy/place and upgrade; HUD Max labels show computed caps. Verified: measured regen matches spec rates exactly (e.g. Quarry L5 = 18.4 stone/s), caps food 292,500 / wood 667,500 / stone 367,500 match base + village storage buildings.
- 2026-12-09 Battle stats + star rules (OpenCode-written): troops use real L1 HP/damage from docs/spec/troops.md (attack cooldown derived so sustained DPS matches spec); building HP from docs/spec/buildings.md level 3 with a documented kHpScale=0.15 for pacing; stars now 50% destruction / Keep destroyed / 100% (was 30%/keep/80%); destruction % now derives from the building list so defensive towers count (tower % bug fixed). MCP-tested: 60% mid-battle = 1 star, 100% = 3-star victory, towers count toward %.
- 2026-12-09 Hero abilities (OpenCode-written, nemotron model after deepseek stalled): deployed hero portraits in the battle bar are tappable with a 45s cooldown and countdown label. King "Rallying Cry": +50% damage / +25% speed for 10s to nearby units, golden glow ring while active. Sultan "Healing Aura": instant 30% max-HP heal to nearby units with a heal flash. MCP-tested: King deployed, ring visible on activation, portrait counts down 45s->41s.
- 2026-12-09 Construction timers + builders (OpenCode scaffold, hand-fixed and verified): buildings and upgrades now take the spec Upgrade Time (kUpgradeSeconds per type+level, kTimeScale=144) and occupy one of 4 builders. Home map shows a grey tint + green progress bar over anything under construction; HUD "Build Capacity" shows the live busy/total count instead of a hardcoded 1/4; new buys are auto-placed under construction and produce/store nothing until done (economy skip); completion levels up, frees the builder, toasts and saves. Save format extended with per-building remaining/total/is_upgrade fields (type token now always written so the fields stay aligned; old 4/5-token saves still load). Hand fixes after the model stalled: builders_busy_ declaration, per-row under-construction guards, SaveLayout preserving construction fields, save-on-start/complete, negative-remaining ordering. MCP-tested end to end: wall L4->L5 upgrade survived a mid-construction quit/reload (1/4 + progress bar on load, completed to L5 after 25s); Storehouse bought and auto-placed held the stone cap at 367,500 while building and raised it to 373,500 on completion.
- 2026-12-09 Age gating (hand-written: OpenCode stalled on this step twice, so the code is mine, not the subagent's): added kAgeRequired[type][level] from the spec "Age Required" columns plus BuildingAgeRequired(), and the real Keep tables (kKeepCostWood / kKeepUpgradeSeconds: 400..3,500,000 wood, 45s..14d). The Keep's level is the player's Age (KeepSaveIndex/AgeOfSave map the save order to the base layout; the HUD shows Age next to Build Capacity). Build screen greys locked rows and shows "AGE n"; the Upgrade screen does the same and shows "Requires Age n" when clicked; the home Upgrade button shows the required Age too. Only the ten buildable types are gated - walls, gates, towers, storage, the Silo and the Keep itself keep the old fallback and are never locked. MCP-tested with the Keep at Age 2: Build screen showed AGE 5 (Stable), AGE 3 (Church/Storehouse), AGE 4 (Quarry) with BUILD still live on Barracks/Archery/Mill/Farm/Lumber/Tower, clicking Stable toasted "Stable requires Age 5"; Upgrade screen showed Barracks Lv4 as AGE 5 and Storehouse Lv1 as AGE 4, clicking Barracks toasted "Requires Age 5"; the Keep row showed 2,750 wood (Age 2->3) and starting it deducted exactly 2,750 wood with 7,200 spec seconds on the timer. Save restored to the Age 7 state afterwards.
- 2026-12-09 Gold + Shop (hand-written): gold is a new save field ("gold <n>" line, old saves start at 500 via a hasGold flag, so nobody is reset to zero) shown in the home HUD next to the trophies. Battle gold loot (already computed as 150 x destruction) is now banked with the other loot. New ShopScene (Home -> SHOP button, gold ingot icon on the right column) sells 6 packs for gold: Food/Wood/Stone Crates (100 gold), Builder's Bundle (150), Stone Pile (400), Merchant's Cart (600); BUY greys out when the purse is short and the footer shows current stock. Shop purchases may push resources above the village cap; the home screen trims them to its own cap on load. MCP-tested: fresh purse 500, Wood Crate bought (gold 500->400, wood +5,000), Food Crate bought (400->300), gold line persisted in the save and shown on the home HUD; screenshots confirm the shop layout after fixing a clipped third price column and a SHOP button that overlapped the ATTACK label.
- 2026-12-09 University research (hand-written; OpenCode stalled on this step too): new ResearchData.h (5 lines, clone design ESTIMATE, +5% per level: troop damage, troop health, farm food, mill wood, quarry stone) and ResearchScene.cpp behind a RESEARCH button on the home right column. Each level costs gold (150-250 x level) and takes spec seconds (25s-1m15s real at kTimeScale=144); one research at a time, the button shows STUDYING with a live countdown, and the row shows the next cost/time. Progress persists every second, so leaving the screen mid-research keeps it, and the timer also ticks on the Home screen (research runs while you play). Save gains `research 0 0 0 0 0` and `researchtimer <active> <remaining> <total>` lines; old saves load with defaults. Effects are wired, not cosmetic: HomeScene multiplies farm/mill/quarry production by the research level, and VillageScene scales deployed troop HP and damage. MCP-tested: started Sharpened Blades (gold 300->150), left the screen mid-research, it kept ticking on Home and completed to Lv 1; started Padded Armor, it completed the same way; save shows research 1 1 0 0 0 and researchtimer -1 0 0. Fixed a SHOP label hidden behind the new RESEARCH button (button moved to y=296).
- 2026-12-09 Battle gold on the result screen (hand-written): the victory/defeat panel now lists the gold earned under the food/wood/stone rows, using exactly the amount Finish() banks (150 x destruction). MCP-tested with a full 3-star battle: 100% destruction, panel showed +149 gold on the animated readout and the save went 0 -> 150, which is why the label now reads the banked value instead of the animating one. Also re-verified the whole battle loop still works after the research changes (troop HP/damage multipliers read at battle start).
- 2026-12-09 Research progress in the home HUD (hand-written): while a research is running the top bar shows "<line> <seconds>" under the Age, so you can see it ticking without opening the University. MCP-tested: started Padded Armor Lv1->2 (gold 1000->700, 7200 spec seconds), the HUD read "Padded Armor 47s" and the save kept ticking. Also wrote the campaign plan into docs/gaps.md for the next step.
- 2026-12-09 Campaign + pennants (hand-written): CampaignScene (10 named levels, stars per level, next level unlocks at 1 star, LOCKED rows) behind a CAMPAIGN button on the home left column; Game().campaignLevel tells VillageScene it is a campaign fight, and Finish() saves best stars and pays 3 pennants on a first clear. Save gains `campaign` (10 ints) and `pennants` lines (old saves default). Pennant count shows on the home HUD and campaign screen. Limitation: all levels still use the same enemy village and difficulty; fixed per-level layouts are not done. MCP-tested: level 1 played to 3 stars, save went to `campaign 3 0 ...`, `pennants 3`, gold +150.
- 2026-12-09 Per-level enemy villages (hand-written): VillageScene no longer draws one hardcoded castle. `BuildLayout(level)` builds the battle map at InitBattle: a random skirmish still gets the original hand-authored castle, and campaign level N gets a generated walled castle whose footprint (8-10 x 7-9), gate count (1 at L1-2, 2 at L3-5, 3 at L6+), building roster (houses/farms/windmills, then lumber, quarry, stables, ballista, vault, market, cannon, watch tower, smithy at higher levels) and toughness (x1.0 at L1 to x1.8 at L10) all grow with the level. Defender count 6+2N and defender HP also scale. Deterministic per level from a level seed, so a level always looks the same. MCP-tested: L1, L2, L5 and L10 all show different castles, a random skirmish still shows the original, and a full L1 fight went to 100% destruction, 3 stars, pennants 3 -> 6, gold +150.\n- 2026-12-09 Defense variety + traps (hand-written): four new defense types in the battle. Flame tower ('Z', range 3.6, fires a fireball every 0.4s, drawn as a round tower with a lit brazier), musket tower ('U', range 7.8, one 26-damage shot every 2s), catapult emplacement ('O', range 9.5, lobs a boulder that splashes for 34 over 1.6 tiles, drawn as a timber frame with a throwing arm) and guard house ('P', no ranged attack, spawns 3 patrol defenders at 1.6x HP). Generated campaign castles get them from level 4 up. Hidden spike traps (`Trap` list, not part of the destruction %) spawn inside campaign castles from level 1 and blow up for 55 damage in a 1.5-tile radius when a deployed unit walks over them. MCP-tested on level 5 and level 10: the debug layout dump showed Z x2 U x2 O x2 P x2 in the level 10 castle, traps placed 4 and two of them fired during a level 5 fight, and both fights ran to 100% destruction / 3 stars. Also lowered the bare-grass share inside generated castles from 20% to 7% after a screenshot showed a field of prop shadows.
- 2026-12-09 Loot from storages (hand-written): battle loot is no longer just 45% of the enemy stock times the overall destruction %. Finish() now weighs the castle's resource buildings (storehouse double, farms/mills/quarries/lumberyards single) and pays the destroyed share, with a floor of a quarter of the destruction % so wrecking the rest still drops something. The result panel keeps showing the pre-fight projection while the fight runs, then switches to exactly the amounts Finish() banks. MCP-tested: a 20% raid banked +5,254 / +13,701 / +6,360 and +37 gold, and the save moved by exactly +37 gold; the earlier bug where the panel said +59 while the save moved +93 is gone.\n- 2026-12-09 Sound pass (hand-written): Audio_Synth.cpp rewritten. Every sound is now a recipe of voices (sine / noise / gritty) instead of one generic blip: sword, arrow, tower shot, flame, cannon boom, building collapse, deploy, victory arpeggio, defeat descent, coin, build, upgrade, click. Scene music picks tempo, scale and base note from the track name (Attack = 0.22s minor line at 196Hz with a bass, village/keep = 0.50s major, intro = slow), replacing the single pentatonic loop. Battle hooks: Deploy, every melee hit, every ranged shot (both sides), every building destroyed, trap blasts and the result jingle, behind a 45ms rate limiter (~22 sounds/second). New: `CS_AUDIO_DUMP=out.wav` runs the game headless with no device and renders the exact mix to a WAV (rewritten every 2s so a killed process still leaves a file), and `CS_AUDIO_TRACE=1` logs each sound name. Verified by rendering a full level 1 battle to WAV (44.4s, quiet music bed then a loud fight, peak 28015) and by the trace showing battle/sword, battle/arrow, battle/tower, battle/destroy, battle/deploy, battle/boom and battle/victory all firing. The sandbox has no audio device, so this is offline-render verification, not listening.
- 2026-12-09 Squad deployment (hand-written): one tap on the battlefield now drops a full squad instead of a single unit. SquadSize(): infantry 5, archer 4, cavalry 2, templar/catapult/heroes 1 (ESTIMATE - the wiki pages we have do not give units-per-squad). DeploySquad() places the squad in a small ring around the tap so it lands as a group, and the 0.28s deploy cooldown replaced the old 0.09s per-unit stream, so drag-holding no longer pours units out. The troop bar gained a small badge in each slot's corner showing the squad size. MCP-tested: one tap on Infantry took the count from 24 to 19 and put five units on the field, one tap on Archer took 16 to 12 and landed four; screenshot shows both groups fighting at 2% destruction.
- 2026-12-09 Hall of Heroes, the pennant sink (hand-written): the Shop now has a HALL OF HEROES section with the King and the Sultan, each trainable for pennants (3/5/7/9/11 for levels 1-5) and each level adding 18% health and damage in battle. Save gains a `herolvl a b` line (old saves default to 0). The shop's top bar shows the pennant purse beside gold. MCP-tested: spending 8 pennants took 20 to 12 and wrote `herolvl 2 0`; deploying the King in a level 1 battle logged hp 1571 with damage x1.36 (level 2 plus one Padded Armor research level), and the untrained Sultan logged hp 682 with damage x1.00.
- 2026-12-09 Android port (hand-written): new android/ Gradle module (manifest, MainActivity extending SDLActivity, build.gradle wired to the root CMakeLists), a CMake ANDROID branch that fetches SDL2 release-2.30.9 with FetchContent and builds the game as libmain.so against GLESv3/log/android, GLES 3.0 shader variants behind CS_GLES (and GL_MULTISAMPLE skipped, which GLES does not have), main_sdl.cpp asking for a GLES 3.0 context and chdir-ing to the app's internal storage, and MainActivity unpacking the APK assets into files/assets on first launch. Two build paths documented in docs/android.md: Gradle (scripts/fetch_sdl_android.sh copies SDL's Java bridge) and Gradle-free (scripts/build_android_apk.sh: CMake+NDK, javac, d8, aapt2, zipalign, apksigner). Verified with NDK r27 + build-tools 34 + JDK 17: arm64-v8a libmain.so links against SDL2, dex builds, and a 12.3MB debug-signed CastleSiege.apk passes apksigner verify and dumps as package org.instinct.castlesiege, launchable MainActivity, uses-gl-es 0x30000, minSdk 21. NOT verified: running on a device (no emulator/KVM here), GLES shaders on a real driver, touch, audio.

## UI polish pass (scene fade + deploy preview)

- Scene changes now fade up out of black (`src/engine/Application.cpp`, `fade_` in `Engine.h`): 0.22s overlay drawn after the scene renders, so Home -> Campaign -> battle no longer hard-cut.
- Battle deployment got a placement preview (`DrawDeployPreview` in `src/game/VillageScene.cpp`): a pulsing ground glow plus one dot per soldier in the selected squad, drawn on top of the ghost troop icon, only where the deploy is actually valid (not over the HUD, not inside the walls, not on blocked ground).
- Preview spread and brightness raised after the first screenshot showed the dots hidden under the ghost sprite; moved the call to after `DrawCursor` so the dots sit above it.
- Tooling: added a `move` tool to `scripts/game_mcp.py` (`xdotool mousemove`) so hover states can be tested headlessly, not just clicks.
- Hand-written (OpenCode subagents not used for this pass).
- Verified with screenshots: dots visible at two different open-ground spots; fade captured as a brightness ramp after a scene switch (33 -> 68 -> 114 -> 124 mean luma). Fade looks slower in the software-rendered sandbox than the 0.22s it is on a GPU, because the overlay decays per frame.

## Defense variety finished: crossbow tower, trebuchet, patrol point

- New building types in `src/game/VillageScene.cpp`: `Y` crossbow tower (def 7: 0.85s cooldown bolts, 6.8 range), `V` trebuchet (def 8: 12.5 range, 5s reload, 55 damage over a 1.8 splash, lobbed shot), `p` patrol point (spawns 2 guards, like a small guard house).
- Art: `CrossbowTower` (green-roofed tower with a visible bow that tracks its target), `Trebuchet` (timber deck, A-frame, counterweight and sling, arm winds back while reloading), `PatrolPoint` (tent, standard and red pennant).
- Roster: crossbow from level 6, patrol point from level 5, trebuchet from level 8, so a level 10 castle now fields the full defense set.
- Hand-written (OpenCode subagents not used).
- Verified: builds clean, level 10 campaign castle loads and renders with no visual artifacts at 2x zoom. Individual new sprites have not been isolated in a dedicated screenshot yet - next pass should stage one of each on empty ground to confirm scale and depth.

## Isolated sprite check + art fixes for the new defenses

- Added a dev harness: `CS_SHOWCASE=1 ./build/CastleSiege` builds a flat, wall-less battle layout with one of every defense in two rows (T t A k Z O U Y V O P p, then R K H C M), so scale and depth can be judged side by side. `BuildLayout` in `src/game/VillageScene.cpp`.
- What the harness showed, and what was fixed:
  - Patrol point: the tent was drawn flat on the ground and read as a rock. Rebuilt as a pyramid tent (apex raised Z(28), lit front face, shaded right face, dark doorway) with the standard standing beside it.
  - Trebuchet: the arm read as a loose plank. Rebuilt with a taller A-frame, thicker two-tone throwing arm, a banded counterweight crate on the axle, twin sling ropes and a stone in the sling, plus a wind-back animation tied to its reload.
  - Crossbow tower: the bow was hidden inside the roof cone. Moved it onto the tower wall at Z(36), added a mounting shadow, bolt head and string, so it is visible from the field and still tracks its target.
- Verified visually at 3-6x zoom on the isolated lineup, then on a real level 10 castle.

## Squad targeting (tap a wall or building to send the next squads at it)

- Tap-to-target in `src/game/VillageScene.cpp`: while a battle is running, tapping a wall or building sets the order target instead of deploying. Every squad deployed afterwards goes for that building; when it falls, the troops fall back to picking the nearest target themselves. Tapping open ground inside the walls clears the order.
- `BuildingAt` hit-tests the drawn box of a building (footprint plus its height) and prefers the front-most one, because tall sprites overhang the tile behind them - a plain tile test missed the Keep when tapped on its roof.
- `Unit::ordered` keeps an ordered squad on its target instead of re-picking the nearest every 1.5s. Defenders in reach are still fought first.
- On screen: red brackets round the target tile, a crosshair and a TARGET label above the building, plus a one-line hint ("Tap a wall or building to send your next squad at it") while no target is set.
- Verified with screenshots: tapping the Keep shows the marker and does not deploy a squad; the squad deployed afterwards marches to the wall in front of the Keep and breaks through it.
- Hand-written (OpenCode subagents not used).

## Per-building levels in battle (real health per level from the wiki tables)

- New generator `scripts/gen_building_hp.py` reads the health columns out of `docs/spec/buildings.md` and writes `src/game/BuildingHp.h` (`cs::SpecBuildingHp(kind, level)` for levels 1-10, holding a building's last listed level where the wiki table stops early - Stable, Cathedral, Quarry and Storehouse do not go to 10).
- `Bld` now carries `lvl`. Campaign level N fields its buildings at level N, with the Keep and the archer towers one level ahead (`BldLevelFor`). The skirmish keeps the old level-3 baseline. Health comes from the spec table times `kHpScale`, so the real curve is what you fight: a level 3 castle's Keep has 2,625 battle HP, a level 10 castle's has 8,076, and a level 3 barracks has 317 against 832 at level 10.
- Buildings with no wiki table (walls, gates, houses, smithy, market, vault, ballista, cannon, flame/musket/crossbow towers, trebuchet, catapult, guard/patrol points) keep the previous generic scaling.
- The target marker now reads `TARGET  LV n`, so the level of the building you are ordering troops onto is visible.
- `CS_DEBUG_BATTLE=1` now also logs one line per building type with its level and battle HP (`[bld] K lv 4 hp 2625`).
- Verified: level 3 and level 10 castles logged, screenshot of the `TARGET LV 4` marker on a level 3 Keep.
- Hand-written (OpenCode subagents not used).

## Hero abilities verified (gap 2 was stale)

- Both hero abilities already existed in the battle scene; they were never checked in-game, so the gap list still called them missing. Verified now: deploy the King, tap its slot again, and Rallying Cry fires (golden aura on the King, slot switches to a 45s cooldown sweep). The Sultan's slot works the same way and heals nearby troops.
- Gap 2 marked DONE with the caveat that the ability effects themselves are ESTIMATEs, because docs/spec has no hero ability data.

## Defenders fall back on the Keep when their post falls

- `RoutNear` in `src/game/VillageScene.cpp`: when a building is destroyed, every defender within 3.5 tiles of it stops wandering and heads for the Keep (or off the field, if the Keep is already down). They still fight any troop that comes within reach on the way, and once at the Keep they hold position instead of drifting back out.
- `Def` gained `routing`, `rx`, `ry`. `UpdateDefenders` moves a routing guard at 1.45 tiles/s toward its rally slot, with each guard getting its own small offset so they do not stack on one point.
- This closes the last line of gap 6 ("defenders that retreat to a rally point when their post falls").
- Verified: a level 6 battle with the whole army deployed at fast-forward logged eight rout events (`[rout] post at 6.5,9.5 fell -> 6 guards fall back (keep 26)`) as the wall sections came down, and the 69% destruction screenshot shows the surviving guards clustered on the Keep. `CS_DEBUG_BATTLE=1` prints the rout lines.
- Hand-written (OpenCode subagents not used).

## Destruction percentage rule: walls do not count, the Keep has its own star

- Researched the open question in gap 1 against community sources: TV Tropes' Castle Siege page ("a star can be earned if you destroy the keep or 50% of the castle buildings (walls don't count)") and the gaming.stackexchange answer on stars ("1 star for destroying the keep, 1 star for destroying 50% of the buildings (excluding the keep) and the final star for completely wiping out all buildings and towers (but not walls or decorations)").
- So `Pct()` in `src/game/VillageScene.cpp` now measures destruction over real buildings only: walls and gates are skipped, and the Keep is scored on its own. `Stars()` is 1 for the Keep, 1 for 50% of the buildings without the Keep, 1 for every building and tower down.
- Effect: knocking walls down no longer inflates the counter, and a castle at 40% with the Keep down scores 1 star, which is the real game's behaviour.
- Verified: a level 1 castle reports `[pct] 10 of 36 buildings count toward destruction (walls and gates excluded)`, and a full clear still ends in a 100% three-star victory.
- Hand-written (OpenCode subagents not used).

## Hand-authored castle layouts for campaign levels 1-4

- `BuildLayout` in `src/game/VillageScene.cpp` now starts with a hand-authored table `kHand[4][N]`: levels 1-4 are designed castles (one gate, a courtyard, the Keep at the centre, buildings growing with the level) instead of coming out of the per-level seed. Levels 5-10 still use the generator.
  - 1: frontier post - Keep, a house, a farm and one archer tower behind a small wall.
  - 2: adds a second house, a tower and a paved courtyard.
  - 3: larger compound with a road cross, two houses, a farm, a mill and a barracks.
  - 4: largest of the hand-made set - two towers, a ballista, two farms, two houses, a road cross.
- The generator's HP scaling still applies, so per-building levels and health are unchanged.
- Verified with screenshots of all four castles in-game.
- Hand-written (OpenCode subagents not used). Levels 5-10 still need authoring.

## Hand-authored castle layouts for campaign levels 5-10

- The hand-authored table `kHand` now covers all ten campaign levels. Levels 5-10 were laid out with a small offline script (rectangular wall, one south gate, a road spine up to the Keep and a cross road at the Keep row) and then placed by hand:
  - 5: 10x12 compound, Keep, cathedral, barracks, stable, mill, 2 houses, 2 farms, archer towers, flame tower, ballista, guard house.
  - 6: wider, adds lumberyard, quarry-side props, musket tower, small towers, more houses and farms.
  - 7: full 12x12, west gate opens, adds storehouse, catapult emplacement, crossbow tower.
  - 8: adds a second flame tower, trebuchet, more ballistae, a second west-gate pair.
  - 9: west and east gates both open, five archer towers, two guard houses, a patrol point.
  - 10: the densest castle, three gates, seven archer towers, three flame towers, two trebuchets, three ballistae, three guard houses, two patrol points.
- Verified: `CS_DEBUG_BATTLE=1` on level 10 reports 42 of 86 buildings counting toward destruction (86 = 44 wall tiles + 42 buildings), all at building level 10, Keep 8,076 HP. Screenshots of all six castles taken in game.
- Layout only; HP, levels and the destruction rule are unchanged. The generator still runs for the skirmish map (level 0).

### Level 10 battle check on the hand-authored layout

- Attacked level 10 end to end with a full army plus both heroes: squads deploy outside the south wall, march in, buildings fall, and the castle HP bar drains (49,830 -> 38,747 in one pass).
- Defender posts rout to the Keep as they are destroyed (`[rout] post at 6.5,11.5 fell -> 2 guards fall back (keep 37)`), so the fallback behaviour works inside the new layouts.
- Deploy taps must land on a tile outside the walls: at level 10 the wall reaches grid row 12, so a tap aimed at the old level-1 foreground row lands on the wall and is rejected. Test scripts should aim at grid row 13 or beyond.

## Village life, and a fix for empty hand-authored castles

- Peasants now walk the courtyard of every campaign castle (3 + level of them) and sheep graze by the farms. They are decoration only: no health, no targeting, drawn in the same depth-sorted pass as the buildings and troops.
- When the attack starts the peasants break into a run for the Keep, so the courtyard clears as the army comes over the wall.
- Bug fixed on the way: defenders, guard-house troops, traps and villagers all spawned from the '+' courtyard tiles, and the hand-authored layouts for levels 1-4 have no '+' tiles, so those castles had no defenders at all. Spawns now use a `walk_` list of every walkable interior tile ('.' or '+'), which covers both the generated and the hand-authored maps.
- Verified by screenshot at levels 1 and 10: defenders patrol, peasants move between frames, sheep sit by the farms.
- Villagers only pick targets they can reach in a straight line (`ClearWalk` samples the segment and rejects any route through a building or wall), so they no longer cut through houses. A full pathfinder is still a later polish item if the courtyards get more crowded.

## Troops fight at the level the player has trained, and the castle HP is rebalanced

- New generated table `src/game/TroopStats.h` (from `scripts/gen_troop_stats.py`, reading docs/spec/troops.md) carries real health and attack per troop level.
- A troop now fields at the level of the building that trains it: Infantry and Templar from the Barracks, Archer from the Archery Range, Cavalry from the Stable. The clone has no Cultural Barracks or Siege Workshop, so Templar and Catapult ride the Barracks level as a stand-in; heroes still level through the Hall of Heroes. Levels with no wiki row fall back to the nearest lower one.
- Damage and health are now per unit (`Unit::dmg`), so a level-4 Infantry hits for 18, not the flat level-1 10.
- `kHpScale` raised 0.15 -> 0.45 in the same step. With level-appropriate troops the old value let a mid-level army flatten a level-10 castle in about 75 seconds (100%, three stars). Measured on level 10 with the full army plus both heroes: 0.30 gave a 100% clear in 75s of battle clock, 0.45 gives the same clear in about 107s, and a mid-level army reaches 61% and one star at 0.30 where 0.15 finished the map. 0.45 keeps high-level castles a real fight while a strong attack still wins.
- Battle clock set to 4m 40s (was 5m 37s) to match the reference battle video, where the HUD reads "Battle ends in 4m 21s" about twenty seconds into a fight. A 100% level-10 clear now lands with roughly 2m 50s still on the clock, so the limit is a real ceiling without being tight.
- Verified with `CS_DEBUG_BATTLE`: `[troop] Infantry lv 4 hp 835 dmg 18`, `[troop] Templar lv 4 hp 2898 dmg 138`, `[troop] Catapult lv 4 hp 4865 dmg 568`, Archer and Cavalry at level 1 because those buildings are not built in the test save.

## Raids: your castle now gets attacked

- New `src/game/Raid.{h,cpp}`. Defence is automatic, as in the real game: the player does not place defenders, the castle's own garrison and towers decide the outcome.
- `SimulateRaid` weighs the saved army at each troop's training-building level, the Watch Towers (count and level) and the Keep against a raider that grows with campaign progress, with a deterministic seed so a raid is reproducible.
- The result takes at most 35% of the stockpiles plus a few garrison infantry, writes the save back, and shows a report card on the first Home visit of a session: attacker, destruction %, raiders' stars, the exact losses, and whether the castle held.
- Verified by screenshot: a test save (42,630 food, 5 buildings, 24/16/8/4/3 army) took a 27% raid from LadyMorgana, lost 5,179 food / 5,620 wood / 2,038 stone and 2 infantry, and the HUD showed exactly those reduced numbers afterwards.
- Outcome curve is deliberately steep (`pow(share, 1.6)`): a thin garrison should get wrecked, a real army with towers behind it should hold at a few percent.
- Testing limit: the game's save parser rejected the hand-written test saves, so every run fell back to the built-in default castle (no army, two towers) and reported the same 26%. The card, the deduction and the save write-back are verified end to end; the garrison term could not be varied in testing.
- Raids are kept in the save (`raids N` + one `raid` line each, newest first, last 10) and the Battle Log's Defense tab now lists them: raider name, percent, stars, loot taken and the army they brought. Sample rows only appear while the castle has never been raided.
- The replay is in: the card now has a "Watch replay" button. It plays back the raid over your own castle layout - a dozen raider squads march in from the south edge, every Watch Tower shoots at the nearest one, the destruction counter climbs to the percent the card reported, and the card comes back when it ends. It is a reconstruction from the result, not a recording of a full simulation.
- Card grew to 470px tall so the replay button no longer covers the garrison-loss line.

## The castle is alive: villagers, chimney smoke, cloud shadows, birds

- First piece of the art/animation pass, all procedural (no new art assets).
- Four villagers walk the roads outside the walls, back and forth, drawn with the shared `Painter::Figure` walker (swinging legs, flip to face the way they walk, soft shadow under them).
- The Keep and the Storehouse now have a chimney plume: nine drifting puffs per chimney, stateless (position is a function of time), rising and fading with a little wind drift.
- Three soft cloud shadows drift across the grass under the buildings, and four birds cross the sky with flapping wings.
- Verified by screenshot: villagers visible on the north and west roads, the smoke plume above the Keep tower, shadows on the grass.
- Still open on the art pass: asset-packed sprites for more building and troop art, per-building animation frames (windmill sails, forge sparks), and real pathfinding for the villagers.

## Scaffolding and a builder on buildings under construction

- A building that is being built or upgraded now shows a wooden scaffold over its footprint (two uprights, two cross beams and a diagonal brace) and a builder at its foot swinging a hammer, on top of the existing grey tint and progress bar.
- Verified by screenshot on a tower in the north wall: poles, brace, builder and the green progress bar all draw over the real sprite.

## Villagers route around buildings instead of walking through them

- Home villagers now walk a real route: a breadth-first search over the castle grid that only steps on roads and open ground, treating every building and wall as blocked and every gate as walk-through. Each villager follows the tile path, turning to face the next tile, and picks a fresh destination when it arrives.
- Moving a building (drag and drop) clears the routes so they are recomputed against the new layout.
- Verified with `CS_DEBUG_VILLAGERS=1`: every villager path is made of single-tile steps, every step lands on a routable tile (`bad steps 0`), and two of the five villagers walk into the courtyard corridor rather than only circling outside the walls.
- Honest limit: the base castle's open ground is a narrow cross-corridor (11 walkable courtyard tiles), so most routes are straight runs along the roads; the routing shows its worth once a building is dropped on a road, which forces a detour.

## Raids leave wrecked buildings you have to repair

- `SavedBuilding` gains a `damaged` flag, written as the last field of the building line (absent in older saves = undamaged).
- When a raid resolves, one real building is wrecked for every 12% of the castle the raiders destroyed (walls and gates are never picked, so the damage lands on things you can see and repair).
- A wrecked building draws a dark smoke stain over its footprint, a rubble pile at its base and a slow smoke wisp.
- Tap a wrecked building and the info panel offers **Repair** instead of Upgrade, at 30/20/10 per level of food/wood/stone; repairing clears the flag and saves.
- Raids are now gated to at most one every three hours of real time (`kRaidGapSecs`), so opening the game twice in a row no longer means two raids.
- Verified: `CS_TEST_REPAIR=1` repaired a damaged Archer Tower (food 859 -> 619, cost 240/160/80 at level 8), the save's damaged count dropped 6 -> 5, and the screenshot shows the stain and rubble on the Keep.
- Test hooks: `CS_DEBUG_DAMAGE=1` prints every damaged building with a suggested tap point.
- The raid card now says how many buildings are wrecked ("6 buildings wrecked - tap them to repair") so the repair step is not a hidden one.

## Raids are a real fight now, and the replay is that fight

- New `src/game/DefenceBattle.{h,cpp}`: a rendering-agnostic, deterministic defence simulation.
  The raiders' squads walk in from the south edge in waves, pick the nearest building, break
  walls and gates on the way in, and your towers and garrison answer them. Destruction is
  measured the same way an attack is scored (walls and gates excluded, Keep scored separately),
  and the raid is called at the end of a 90 second attack window, the way the real game times
  an attack - so the result is graded by how well the castle actually fought instead of coming
  out all-or-nothing.
- `SimulateRaid` no longer guesses a percentage: it sizes the raider army (now spread by fighting
  weight, so a cavalry-heavy raid is not secretly three times stronger than an infantry-heavy one
  at the same count), runs the fight headlessly, and reports what happened. Loot is still a capped
  share of the stockpiles (max 35%) taken from the measured destruction.
- The raid record now stores the fight's seed and the garrison that stood the watch (new trailing
  fields on the `raid` line; older saves read them as zero), so the replay re-runs the identical
  battle. Checked headlessly: recorded 81/73/52/51% and the re-run gives 81/73/52/51%.
- "Watch replay" now plays that battle over your own castle instead of a canned animation: raiders
  and garrison as depth-sorted soldiers, tower shots, the destruction counter climbing on live
  state, then a star line. Tap during the replay to skip to the end.
- Which buildings are wrecked now comes from the fight (the ones the raiders actually brought
  down) instead of a spread picked from the percentage.
- The garrison fights at the level of the castle's own Barracks / Archery Range / Stable
  (base-layout buildings count, not just bought ones); the raiders' level tracks the campaign.
- Balance checked headlessly over 18 raids on the shipped save: no garrison 50-86% and 1-2 stars,
  a thin garrison (12 infantry, 8 archers) 0-30%, a full garrison 0-3%. `CS_RAID_POWER` overrides
  the raider strength multiplier for tuning (default 3).

## The attacker's side: a named opponent and their own stores

- The hero-select page now shows who you are raiding: "Next raid: <name>, <trophies>" with their
  stores underneath (food / wood / stone / gold), and a "Find another" button that rolls a new one.
  The opponent lives in `GameState` (name, trophies, stores, seed) so the battle and the log agree.
- The loot you carry off a random battle is now a share of that opponent's stores scaled by how much
  of their castle you wrecked, instead of a fixed set of numbers. Campaign levels keep their own
  stores. Beating an opponent clears the match, so the next battle finds someone new.
- The result panel and the Attack tab of the Battle Log record the opponent's name and trophies, and
  the battle HUD's enemy panel shows that opponent's real stores (their capacity scaled to it) and
  drains exactly what the result banks.
- Also fixed while in here: attacking troops now fight at the level of the castle's own
  Barracks / Archery Range / Stable (base-layout buildings were being ignored, so troops always
  fought at level 1).

## Windows delivery: an automated build anyone can download

- `CMakeLists.txt` gains `-DCS_SDL_WINDOWS=ON`: a portable Windows build (SDL2 static + OpenGL +
  the procedural synth audio) using the same sources as the Linux/macOS builds, so it needs no
  FMOD SDK. The native Win32 + D3D11 + FMOD build is still there and is what you get without the flag.
- `.github/workflows/windows-build.yml` builds it on `windows-latest` (free minutes: the repo is
  public), zips `CastleSiege.exe` + `assets/` + a README, uploads the zip as a build artifact, and
  publishes it to a rolling `windows-latest` pre-release so it can be downloaded without a login.
- Verified: the workflow run (public repo, free minutes) succeeds; the release asset downloads without a
  login (HTTP 200, 8,682,532 bytes = 31 files, ~10 MB unzipped: CastleSiege.exe 2.7 MB + assets 7.3 MB);
  the exe is a 64-bit GUI PE whose only imports are Windows system DLLs (KERNEL32, USER32, GDI32,
  IMM32, ADVAPI32, OLEAUT32, ole32, SETUPAPI, SHELL32, VERSION, WINMM) - the static CRT and static
  SDL2 mean no Visual C++ redistributable and no SDL2.dll.
- NOT verified: the binary has never been launched on Windows from here (no Windows machine, no Wine
  in the sandbox). Compilation, packaging and dependencies are checked; first launch is his.

## Watch a past raid from the Defense Log

- Every Defense Log row now carries two actions: **Revenge** (fight that player back) and **Watch**,
  which replays that raid over your own castle exactly as it happened.
- Watch only appears on raids recorded with a fight seed, so the older rows (from before the
  simulation existed) keep just Revenge rather than playing back a battle that never happened.
- Verified in-game: a fresh raid shows "9s ago / 74% / Watch"; pressing Watch opens the defence
  replay with that raider's name and their squads walking in.

## Revenge raids the player who raided you

- The Defense Log's **Revenge** button used to drop you into a random battle. It now matches you
  against that raider by name, with their trophies and their stores rolled from when they hit you,
  so the hero-select page reads "Next raid: IronFist_Lars 2,881 trophies" instead of a stranger.
- Verified in-game: raided by IronFist_Lars, Revenge opened hero-select showing IronFist_Lars.

## Campaign levels 5-10: checked, already hand-authored

- The gap list still claimed levels 5-10 came from the per-level seed. They do not: `kHand` holds all
  ten layouts and `BuildLayout` returns after copying one, so the generator below it is unreachable.
  Corrected `docs/gaps.md` rather than redoing the work.
- New dev hook `CS_TEST_LEVEL=n` (LoadingScene) drops straight into campaign castle n, so a layout can
  be inspected without clearing the levels before it. Verified by rendering levels 5, 7 and 10: each is
  a distinct designed castle (level 10 has two gates, crossbow/musket towers, trebuchets, catapults).

## Defenders answer a breach

- Garrison defenders used to react only to attackers within 3.2 tiles, so a squad that broke in on the
  far side of the courtyard was ignored until it walked into them. Now, while any attacker is inside
  the walls, the whole garrison engages out to 6.5 tiles; they still only chase troops inside the
  walls, so they never run out into the open field and get picked off.
- Seen in play on campaign level 7: after a breach at the west wall the defenders leave their posts
  and meet the squads at the hole instead of standing in the courtyard.

## Art pass started: what is actually left

- Found the battle scene already draws the same building art as Home (`TrySprite`), so the building
  gap was smaller than the plan said; wrote `docs/art-plan.md` with the real state.
- Troops are the remaining gap. Added `scripts/gen_troop_sprites.py`, which generates a 7-type walk
  sheet from primitives. First pass was judged below the current procedural figures at the game's
  zoom, so it is deliberately **not** wired in and the PNG is not committed. The plan for the real
  pass (frame layout, fallback, tinting, attack frames) is in `docs/art-plan.md`.

## First real play session: his six defects (Dec 15)

He played the Windows build on his laptop and sent photos. What each one actually was, and the fix:

1. **The view moved.** The title screen carried a mouse parallax on the background art (up to ~4% of
   the image); it is gone, and the title is now provably still (two screenshots at opposite corners
   are pixel-identical). The home village and the battle had no camera at all, so a new mouse-edge
   camera was added to both: the field slides when the cursor pushes its inner edge, up to 150x92 px
   on Home and 130x84 px in battle, and it is inert over the HUD so reaching for a button never
   scrolls. Picking, dragging and deploying all read the same camera offset.
2. **No way out of the replay.** The defence replay only left by itself three seconds after the fight
   ended. It now has a BACK button top-left that returns to the raid card at any moment.
3. **The upgrade button sat outside its bar and opened the shop.** On Home the UPGRADE caption was
   drawn 24 px above its button, which put it inside the SHOP button's hit box, so tapping the word
   opened the shop. RESEARCH / SHOP / UPGRADE captions now sit inside their own buttons. In the
   Upgrade screen the row highlight and its UPGRADE button ran 8 px past the list panel's edge; rows
   are now 816 px wide with the button 18 px inside the panel.
4. **Troops were stick figures.** `Painter::Figure` is a body with a spear line, and every troop type
   was built on it. New `Painter::Soldier` draws the chunky helmet/tunic/legs/weapon silhouette the
   defence replay already used for raiders, with seven weapon styles; all seven troop types, the
   catapult crew, the enemy garrison and the enemy villagers now use it.
5. **Every villager was the same knife figure.** Villagers have trades now - woodcutter (axe),
   archer (bow and hood), porter (sack and straw hat) and spearman - cycled across the five walkers.
   `CS_VILLAGER_LINEUP=1` parks one of each in a row for inspection.
6. **Attacking with no troops did nothing.** An empty army now opens a prompt over the battlefield
   ("NO TROOPS IN YOUR ARMY") with TRAIN TROOPS (Army page) and BACK TO CASTLE.

## Settings: music and sound volume, window mode (Dec 19)

There was no way to turn the music down and no fullscreen, which is the first thing anyone
playing a desktop build wants. Added `src/game/SettingsScene.cpp`, reachable from the gear on the
title screen:

- Music and Sound sliders (0-100% in 10% steps) applied live to the audio mixer: the synth backend
  now scales its event voices by the sound level and its music line by the music level.
- Window mode toggle, FULLSCREEN / WINDOWED, plus F11 anywhere in the game.
- Everything is written to `save/settings.txt` as it changes and re-applied at startup, so the
  volumes and the window mode survive a restart. A fresh install has no `save/` directory, so the
  writer creates it first.
- Verified here: the screen renders, the sliders move and the values persist across a restart
  (50% music / 80% sound / fullscreen read back from the file), and F11 toggles without crashing.
  The audible difference itself needs a machine with speakers.

Follow-up: the same gear sits beside the back arrow on the castle screen, and the settings back
arrow returns to whichever screen opened it (title or castle), so volume is reachable mid-game.

Home layout: the CAMPAIGN caption no longer collides with the ATTACK caption. The campaign icon
moved up inside its button (y+20, size 30) and the caption sits at y+46, 12pt, so it stays inside
the button's own hit box and leaves the attack caption clear. Verified with a fresh screenshot of
the left button column on the castle screen.

Campaign difficulty, measured. `CS_SIM_LEVEL=n` (with `CS_TEST_LEVEL=n`) now runs one campaign castle
headlessly: every squad is dropped at the south gate in turn, the hero abilities fire when ready, and
the fight prints one line - result, destruction %, stars, game-clock seconds, troops sent, troops
alive, defenders left. `CS_SIM_ARMY` sets the army, `CS_SIM_TROOPLVL` pins the troop level, and
`CS_SIM_STEPS` (in the application loop) runs the fight faster than real time. The run exits on its
own when the result card comes up.

Measured with a 51-unit army (20 infantry / 20 archer / 6 cavalry / 2 templar / 1 catapult / both
heroes) at troop level 3:

    level  1  2  3  4  5  6  7  8   9  10
    clock  8  9 11 15 26 36 50 62  76  93   seconds of battle time
    lost   0  0  0  0  0  0  0  2   0   7   troops
    result 3 stars on every level, 100% destruction, the Keep down each time

and with a starter-sized army (12 / 12 / 4 / 2, no heroes) at troop level 1: level 1 clears in 17s,
level 3 in 26s, level 5 in 62s, no losses.

So the curve is real but gentle: the castle gets bigger and the fight longer, yet nothing on the
field actually threatens the army - a garrison man does 7 damage a hit and dies to the first
cavalry swing. Raising the garrison's health and damage to make the late levels bite is the next
balance pass; it needs a smarter deployment in the harness first (spread along the wall, target a
gate), because dropping the whole army on one tile makes the level-10 courtyard wipe any army
regardless of the numbers.

Also fixed while in here: `InitBattle` had its `pctDisp_` and star-pop resets swallowed by a comment,
so a second battle started with the previous fight's destruction % and star timers.

Campaign balance pass, measured with the harness (51-unit army: 20 infantry / 20 archer / 6 cavalry /
2 templar / 1 catapult / both heroes, troop level 3):

    level    1   2   3   4   5   6   7   8    9   10
    clock    8  11  14  17  29  43  55  78  111    -    seconds of battle time
    lost     0   0   0   0   0   0   0  10   23    all  (level 10 at troop level 3)
    stars    3   3   3   3   3   3   3   3    3     0

Level 10 with a bigger, better army (74 units at troop level 6) clears in 57s losing 8, so the last
level is a real wall that army investment answers. A starter army (12 / 12 / 4 / 2, no heroes, troop
level 1) clears level 1 in 17s, level 3 in 31s and level 5 in 71s losing one man.

What changed: the garrison and the towers now get a per-level strength multiplier, and a garrison man
has real health (220 + 90 per level instead of a flat 80) so he survives long enough to land hits.
Before this, a man died to the first cavalry swing and levels 1-9 cost the attacker nothing at all.
Level 1 is untouched (the multiplier is 1 at level 1), so a new player's first fight plays as before.

The harness also spreads the army now: one landing point per column along the open ground in front
of the castle, instead of the whole army on one tile, which is what a player actually does.

The wiki is readable after all, just not through a plain fetch: `web_fetch` gets HTTP 403 from
fandom, but the cloud browser loads the pages fine (config-c, Dec 19), and `/wiki/<Page>?action=raw`
returns the wikitext. Infantry page, read Dec 19:

- Units per Squad **9** (our squad size of 5 was an ESTIMATE) - now used.
- Preferred target: **towers and siege weapons** - now set, so infantry soak tower fire the way the
  real game intends instead of picking the nearest building.
- Movement speed "Fast", army camp space 1, and the level 1-7 table (health 380/494/642/835/1086/1303/1565,
  attack 10/12/15/18/22/26/30) - level 1 matches what the game already used, so the per-level numbers
  are worth importing next.

Still to read the same way: Archer, Crossbowman, Cavalry, Heavy Cavalry, Catapult, Templar pages
(their squad sizes and preferred targets are still ESTIMATEs).

Re-measured after the change: level 9 with the standard army still clears 3 stars in 105s, 22 men lost,
and the infantry are the ones who die - they are now doing their job.

Squad sizes and preferred targets from the wiki (cloud browser, `?action=raw`): Infantry 9 units a
squad, Archer 8, Cavalry 6, Battering Ram 1; Infantry and Archers prefer towers and siege weapons,
Cavalry prefers foot soldiers, the ram prefers gates. Infantry and Archer now carry that preference,
so they draw tower fire. Re-measured: level 9 costs 28 men instead of 22 (the archers are now in the
tower fire), still 3 stars in 111s; levels 1 and 5 unchanged at no losses.

The wiki also confirms two units the clone does not have at all: the Crossbowman (8 a squad, prefers
towers) and the Battering Ram (1 a squad, prefers gates, slow). Logged in docs/gaps.md item 12.

Battle deploy bar: a hero you do not own used to read FALLEN (the slot assumed "count 0" meant
deployed). It now reads NONE and stays dimmed, and the squad badges show the wiki sizes (9 infantry,
8 archers, 6 cavalry). Verified on screen at campaign level 3.

Two units the real game has, added (Dec 19): **Crossbowman** and **Battering Ram**, from the wiki's
numbers in docs/spec/troops.md. They are real troops now - trained at the Army Camp (20 Food / 40s and
50 Food / 100s), carried in the save (the army line went from 7 numbers to 9, and a seven-number line
from an older save still loads), deployed from a nine-slot battle bar, and they fight with the wiki's
health and attack (crossbow 140 hp / 7 damage at level 1 and up its eight-level table, ram 7,440 /
225). The bar order puts them beside their kin: Infantry, Archer, Crossbow, Cavalry, Battering Ram,
Templar, Catapult, then the heroes.

Verified on screen: the Army Camp lists all nine with their costs, and the battle bar shows nine slots
with the right counts. Still missing: portrait art for the two new slots (they draw as empty panels),
and the ram's gate-first targeting - it currently picks the nearest building like everything else.

Portrait art for the two new units: the sheet `assets/ui/troops_packed.png` grew from seven 128px
cells to nine (1152 wide), generated by `scripts/gen_unit_icons.py`. Until a proper painted pass, the
crossbowman and the ram are the painted Archer and Catapult cells re-tinted (cool steel-green and warm
brown), so they sit in the sheet's style instead of standing out as flat shapes. The three places that
index the sheet (battle bar, Army Camp, Battle Log) now divide by 1152. Verified on screen: all nine
Army Camp rows and all nine battle slots have portraits, and a simulated level 5 with 8 crossbows and
2 rams in the army still clears in 29s with no losses.

The Battering Ram now goes for gates first (its wiki preference) instead of the nearest building, and
falls back to the nearest building once the gates are down. Level 8 with three rams in the army clears
in 67s against 78s without them, which is the gate going down early rather than the wall being chewed.

Art note: overpainting a crossbow and a ram onto the re-tinted Archer and Catapult cells looked worse
than the tint (the original shapes stayed visible behind the new ones), so that attempt was reverted
and the tinted cells ship. Written up in docs/art-plan.md with what a real pass needs.

Re-measured the whole campaign with the two new units in the army (62 units: 20 infantry, 20 archers,
8 crossbows, 6 cavalry, 3 rams, 2 templar, 1 catapult, both heroes, troop level 3):

    level    1   2   3   4   5   6   7   8   9  10
    clock    7  10  12  18  26  36  51  67  74  97   seconds
    lost     0   0   0   0   0   1   3  18  10  26   troops

Level 10 used to wipe a 51-unit army; the rams take the gate down and the crossbows work the towers,
so it is now a 3-star clear that costs a quarter of the army. Levels 1-5 still cost nothing, which is
the intended tutorial stretch, and the cost now starts climbing at 6 instead of 8.

Battering Ram per-level table completed from the wiki (7,440 / 9,600 / 12,600 / - / 19,500 / 23,400
health, 225 to 809 damage), with the two missing health cells taking the level below. Its level is the
Barracks level until there is a Siege Workshop. Level 8 with the standard army now clears in 60s.

Art: a from-scratch generator for the two cells was tried and rejected as well - at 128px it reads as
flat vector shapes, and at the 74px the battle bar draws it is a cartoon next to the painted icons.
Reverted again; the tinted cells stay, and docs/art-plan.md records what a real pass needs.

Defence stand-in for the new units: the defence battle still fields seven troop types, so when the
castle is raided the crossbowmen are added to the archer slot and the ram to the siege slot (both in
the strength estimate that sizes the raid and in the garrison the replay fights with). They defend;
they just do not appear under their own names in a defence report yet.

Battle Log: the log keeps six troop slots, so an attack with the new units counts the crossbowmen with
the archers and the ram with the siege engines (a level 1 attack with 12 archers and 6 crossbows logs
18 archers). Verified in battlelog.txt.

Two more ESTIMATEs settled from the wiki: the Knight Templar is **6 a squad** (was 1) with preferred
target "any", and the Onager is 1 a squad (already was). Re-measured: level 5 clears in 23s and level 9
in 66s with the standard army, same stars and losses as before.

Hero abilities now follow the real game's, from the wiki's hero pages (read Dec 19 through the cloud
browser): the King's slot fires **Inspire** (Richard the Lionheart's ability - nearby infantry get
+50% damage and +25% speed for ten seconds, infantry only, as the wiki says) and the Sultan's fires
**Launch** (Saladin's - a trebuchet strike on the nearest tower within 6.5 tiles for heavy damage and
splash, scaling with the hero's Hall of Heroes level). Launch keeps its cooldown if there is no tower
in range. Verified with CS_DEBUG_BATTLE: `[hero] Launch at t (2.8 tiles)`.

Also from the wiki: heroes cannot be used in defence, so the raid no longer fields them.
Re-measured: level 9 still clears 3 stars, costing 15 men instead of 10 (the Sultan's heal is gone and
Inspire only lifts infantry).

End-to-end check after the Dec 19 changes, played the way a player would (title -> castle -> campaign
-> level 1 -> deploy -> result): 3 stars, 100% destruction, loot banked (+21,017 food, +54,805 wood,
+25,440 stone, +150 gold), the campaign save records the three stars, and the nine-slot bar shows the
new units with their squad badges (Crossbow 8, Templar 6).

Docs correction: gaps.md item 8 said defender patrol/sally behaviour was still to do. It is in the code
(the garrison answers at 6.5 tiles once the walls are breached, and routed defenders fall back to the
Keep), so the line now says so.

Battle Log: the third tab was a blank stub that only toasted "Nothing here yet". Removed, so the log
is the two tabs that have content (Defense Log, Attack Log). Verified on screen.

Hero Select: the third row of hero portraits was half hidden behind the "Next raid" footer strip.
Rows now sit at 205 + 126 per row instead of 255 + 140, so all three rows clear the footer with their
rank pips, locks and info dots inside their frames. Verified on screen.

## Dec 19 - QA sweep: the new units were invisible in battle

`DrawUnitSprite` still had no case for `kCross` or `kRam`, so a deployed Crossbowman or
Battering Ram squad drew only its ground shadow: the bar and the deploy cursor looked right
(TroopIcon) while the battlefield showed empty ellipses. Found by deploying an army of
8 Crossbowmen and 3 Battering Rams into test level 3 and zooming in.

Both sprites added in the same switch: the Crossbowman in blue-grey with a wide-brim hat and a
level crossbow so he reads apart from the green Archer, the Ram as a wheeled frame under a
hide roof with the log and iron head out front, lunging on each hit and with a crew soldier.

Also from the same sweep, two layout defects fixed earlier in the pass: the Battle Log's blank
third tab (`ca997b3`) and the Hero Select third row hidden behind the footer (`a7e3a17`).

## Dec 19 - QA sweep, continued: the free Barracks, and the xN label

The Build screen sold an unlimited number of free Barracks: the wiki builds the Barracks in the
tutorial and never sells another, but the row kept its 0/0/0 price and the base layout already
places one, so every tap handed out another free building. A building with no price at all is now
a one-off: the row reads BUILT and refuses once the player has one. Verified: the button no longer
buys anything, and a paid building (Watch Tower, 200 wood) still buys, persists in the save's
`built` line and places on the map (building count 54 -> 55).

The "xN ready to place" count also drew at a fixed x and ran into long names ("Watch Towe x1");
it is right-aligned against the food column now.

Screens checked clean in this pass: Settings from the castle, University (rows, costs, timers),
Shop (disabled BUY on the unaffordable cart, hero training), Battle Log with the two tabs and a
raid entry, the defence replay, and the raid repair panel on a wrecked building.

## Dec 19 - QA sweep: the training queue label

The Army Camp's training panel drew the troop name at a fixed 24px next to a right-aligned timer, so
"Crossbowman" ran straight into "35s" ("Crossbowma35s"). The name now shrinks until it clears the
timer. Verified with a Crossbowman in the queue: name and timer separated, and the queue survives a
restart (the training entry is in the save).

Repair flow checked too: the Guard House's Repair button spends the listed food/wood/stone and the
wrecked flag clears in the save.

## Dec 19 - the defence battle fields all nine kinds

The last stand-in is gone: your Crossbowmen defend as Crossbowmen and the Battering Ram as itself,
instead of being folded into the archer and catapult slots. That meant taking the two units into the
generated troop tables (scripts/gen_troop_stats.py now reads their wiki sections out of
docs/spec/troops.md, so `kCross` and `kRam` are real kinds), giving them defence-battle stats (crossbow
2.5 range, ram melee and slow), and widening the garrison record to nine numbers
(RaidResult::garrison, SavedRaid::garrison, the raid line in Save.cpp, and the replay).

Old saves still load: an older raid line carries 24 tokens, so only its seven garrison numbers fit and
the rest stay zero - checked by replaying a record written before this change. A fresh raid writes 27
tokens (header, six raider kinds, seed, nine garrison) and replays too.

While in there: a defender at a level past the end of its wiki table was spawned with 0 hp - archers at
building level 9, templars at level 6, the ram at its blank levels 4 and 7. `SpecTroopHpCarry` /
`SpecTroopAtkCarry` now walk down to the nearest real cell, and VillageScene's duplicate crossbow/ram
tables are gone (they read the generated ones).

## Dec 19 - campaign re-measured after the new units became real kinds

Headless harness, 38-unit army at troop level 3 (9 infantry / 12 archer / 4 cavalry / 2 templar /
8 crossbowman / 3 battering ram), one run per level:

| Level | Result | % | Stars | Clock | Lost | Defenders |
|---|---|---|---|---|---|---|
| 1 | win | 100 | 3 | 7s | 0 | 8 |
| 2 | win | 100 | 3 | 8s | 0 | 10 |
| 3 | win | 100 | 3 | 13s | 0 | 12 |
| 4 | win | 100 | 3 | 11s | 0 | 14 |
| 5 | win | 100 | 3 | 19s | 0 | 19 |
| 6 | win | 100 | 3 | 22s | 0 | 21 |
| 7 | win | 100 | 3 | 30s | 0 | 23 |
| 8 | win | 100 | 3 | 37s | 3 | 28 |
| 9 | win | 100 | 3 | 43s | 2 | 32 |
| 10 | win | 100 | 3 | 53s | 10 | 39 |

That is a real shift from the Dec 19 morning numbers, where the 51-unit mixed army (no crossbowmen)
was wiped at level 10 and needed 74 units at troop level 6. Two control runs at level 10 say where it
comes from: the same army without its rams still wins (35 units, 14 lost), but without its crossbowmen
it loses at 8% with every man dead. The crossbowman's preferred target is the tower, and towers are
what kills the infantry, so eight squads of them are now the answer to the tower-heavy last third -
which is what the real game intends, but it does mean 8-10 no longer bite. Retuning them is a taste
call, not a defect: a tower/garrison bump for 8-10 is the lever if the user wants the last third back.

## Dec 19 - the last third tuned back to a fight

The crossbowman made 8-10 free (table above). Levels 6-10 now carry two extra levers in
VillageScene::InitBattle, both zero below level 6 so 1-5 keep the curve they were measured with:
garrison health and tower damage get a multiplier of 1 + 0.15 x (level - 5) (1.15x at 6, 1.75x at 10),
and the garrison gets four more men per level from 8 up. `CS_LATE_SLOPE` and `CS_LATE_EXTRA` override
them for tuning runs.

Final curve, 38-unit troop-level-3 army (9 infantry / 12 archer / 4 cavalry / 2 templar /
8 crossbowman / 3 ram), one run per level:

| Level | Result | Stars | Clock | Lost | Defenders |
|---|---|---|---|---|---|
| 1 | win | 3 | 7s | 0 | 8 |
| 2 | win | 3 | 8s | 0 | 10 |
| 3 | win | 3 | 13s | 0 | 12 |
| 4 | win | 3 | 11s | 0 | 14 |
| 5 | win | 3 | 19s | 0 | 19 |
| 6 | win | 3 | 23s | 0 | 21 |
| 7 | win | 3 | 31s | 1 | 23 |
| 8 | win | 3 | 41s | 5 | 32 |
| 9 | win | 3 | 47s | 11 | 40 |
| 10 | win | 3 | 65s | 23 | 51 |

Strong army at level 10 (56 units at troop level 5: 15/18/8/4/0/8/3): win, 3 stars, 47s,
**27 of 56 lost** before the extra garrison men were added, **18 of 56 (32%)** with them - the
quarter-to-a-third the brief asked for.

How the two levers were picked, all at level 10 unless said otherwise: the multiplier alone at 0.15
cost the strong army 18 men but left the mid army winning with 20 lost; at 0.25 it cost the strong
army 27 (48%, too much) while level 8 only cost 7 and level 9 11; at 0.40 levels 8 and 9 cost 10 and
20 but the strong army would have lost far more than a third. Extra defenders alone barely moved it
(level 8: 5 lost at +4, 5 lost at +6) because the fight is decided by tower fire, not by a few more
men. The pair that lands on the brief is 0.15 with +4 a level from 8.

Level 6 still costs nothing: it does not respond to the multiplier (0 lost even at 1.45x) because its
castle is thin - 21 defenders and no towers worth the name. Making 6-7 cost men needs a castle change
(more towers in those layouts), which is a different lever from the one approved here.

## Dec 19 - portrait art: the last two placeholder cells

Crossbowman and Battering Ram were the only two unit portraits still re-tinted copies of another
unit. They are now hue-remapped copies instead of flat tints (`scripts/gen_unit_icons.py`): the
crossbowman's greens move to steel blue, the ram's grey stone moves to timber while its smoke and iron
straps keep their own colours. Verified on screen at both sizes the game draws them - the 74px battle
bar and the 44px Army Camp list - where each now reads as its own unit. `docs/art-plan.md` records all
three attempts and why the first two failed. Everything else on the art list (painted buildings, unit
animation frames, a proper hero portrait) stays undated, as agreed.

## Dec 19 - a damaged save no longer wipes a village

`SaveGame` keeps one previous generation (`castle.sav.bak`) and `LoadGame` falls back to it: if the
main file is there but does not parse, the game loads the backup, renames the broken file to
`castle.sav.bad` so the next save cannot overwrite it, logs the recovery, and the Home village shows
"Save was damaged - restored from the last backup" for eight seconds instead of pretending nothing
happened. Before this, a truncated or hand-edited save silently started a new village at Age 1 with
500 food.

Verified by corrupting `save/castle.sav` (garbage resources line) with a good `.bak` beside it: the
game logged `[save] main save unreadable, recovered from save/castle.sav.bak`, quarantined the
2-line bad file, loaded the backup's village (gold 319, 22,743 food rather than a fresh start) and
showed the notice. A missing file still means a new player, and a bad file with no usable backup
still falls back to a new village - both unchanged.

## Dec 19 - the village moves: torches at the gates, dust from the quarry and the mill

Two cheap overlays, both drawn procedurally so no new art is needed. Every gate now carries a pair
of torches with a flickering flame and a soft glow, drawn after the buildings so a neighbouring roof
cannot hide them, and the quarry throws pale grit out of its pit while the mill puffs flour off its
roof. Together with the chimney smoke and the birds that were already there, the castle is never
completely still.

Tried and rejected first: a windmill sail shadow sweeping the ground, to suggest the sails turning
without drawing over the painted ones. It works on paper but not in this layout - the mills sit in
the middle rows, so their shadow lands under the neighbouring roofs and never shows. The lesson is
in docs/art-plan.md: on this castle, animation has to happen above the roofline or on top of the
buildings, never on the ground.

## Dec 19 - Replay on a campaign result was replaying the wrong castle

The Replay button on the victory/defeat panel restarted the fight, but it rebuilt the castle from
`Game().campaignLevel` - and a campaign win had already cleared that to -1 to stop the stars being
paid twice. So Replay dropped you into a generic skirmish castle at level 0 instead of the castle
you had just beaten. The scene now remembers the level it was entered for (`fightLvl_`, set in
`OnEnter`) and `InitBattle` rebuilds that one, so Replay is a true rematch; the rewards are still
paid once, because the payout path keys off `Game().campaignLevel`, which stays cleared.

Verified with the sim harness, which now has two small hooks for this: `CS_SIM_HOLD=1` keeps the
game alive after the result line so the result panel can be screenshotted, and the fight no longer
exits on a sim timeout while holding. Result panel seen on screen with VICTORY, three stars,
destruction, loot, gold and both buttons; clicking Replay restarts the same level (the sim reports
`level=1` again) with the army restored.

## Dec 19 - hero abilities are charges per battle, not a cooldown

The real game gives a hero a number of ability uses per fight, not a timer (wiki: x1 at hero level 1
up to x4 at level 4). The clone now does the same: a hero starts a battle with `heroLvl + 1` charges
capped at 4, each use spends one, and the slot shows "SKILL!" while a charge is ready, "N left"
between uses and "0 left" once spent. The old 45 second cooldown is now only a half-second guard so
one tap cannot fire twice.

Campaign re-measured afterwards, because a weaker hero would make the late levels harder. It does
not: a fight lasts about as long as the old cooldown, so the sim was already getting roughly one
ability per battle. Mid army (38 units at troop level 3: 9/12/4/2/0/0/0/8/3):

| level | result | stars | lost | garrison left |
|---|---|---|---|---|
| 7 | win | 3 | 1 | 22 |
| 8 | win | 3 | 5 | 27 |
| 9 | win | 3 | 11 | 29 |
| 10 | win | 3 | 23 | 28 |

Strong army at level 10 (56 units at troop level 5: 15/18/8/4/0/0/0/8/3): win, 3 stars,
**18 of 56 lost (32%)** - still the quarter to a third the brief asked for, so no adjustment was
made. Level 10 lost the same 23 men with the mid army as before the change.

## Dec 19 - well water glints moved onto the basin

The well's drifting water highlights were drawn about 20px too high, which put them over the foliage
above the well instead of in the water. Found by temporarily painting them solid red and reading the
screenshot: the marks sat on the leaves. Offset corrected to the basin (`+0.17 * footprint width`
below the cell centre) and tightened so three glints drift inside the pool rather than across it.
Confirmed on screen at 10x zoom: a pale highlight rides the right of the pool. Still subtle at the
1x the game is played at - it fixes a stray artefact more than it adds visible motion.

## Dec 19 - troop sprite sheet tried a third time at true display size, and dropped

The battle units are procedural and were the last "real gap" on the art list. This time the sheet was
judged at the size units are actually drawn (about 20px) instead of at icon size, with 4x supersampled
shading and a keyline. Screenshotted a live battle with archers on the field for the comparison: the
procedural figures read at least as well, so the sheet is not wired in and the item is off the list
until there is hand-painted art. Details and the rule in docs/art-plan.md.

## Dec 19 - Objectives: the real game's goal list, with gold rewards

The clone had no goals at all: a new player opened it onto a castle with no idea what to do first.
The real game pays gold for objectives, three tiers per category (wiki:
age-of-empires-castle-siege.fandom.com/wiki/Objectives), so that page is the source for both the
wording and the rewards.

Six categories, 18 objectives, chosen because the clone has the same thing to build, research or win:

| category | tiers | gold |
|---|---|---|
| Age Up! | Keep to level 2 / 5 / 8 | 2 / 10 / 15 |
| Fortification | Archer Tower to level 4 / 6 / 8 | 2 / 4 / 6 |
| Forester | Mill to level 4 / 6 / 8 | 2 / 4 / 6 |
| Bring in the Cavalry | Stable to level 2, cavalry to level 3 / 6 | 4 / 8 / 15 |
| Scholar | research 3 / 10 / 25 technologies | 2 / 8 / 20 |
| Master Campaigner | win 3 / 6 / 10 campaign battles | 4 / 8 / 12 |

The wiki's multiplayer-only categories (breach the castle, crowns, wall breaker, defend in
multiplayer, loot totals) are left out: there is no PvP, and inventing single-player thresholds for
them would be a different feature, not this one.

Progress is read straight out of the save every time through `CollectCastle` - the same helper the
defence battle uses - so the list cannot drift out of step with the village and there are no separate
counters to keep in sync. Gold is paid the first time an objective is met, checked on returning to
Home because every path leads back there, and the paid set is one bitmask line in the save
(`objectives N`). A save written before this feature simply starts with nothing paid.

Home has a GOALS button in the right-hand column under the resource bars; the screen shows all 18 in
two columns with a tick, the progress ("3 / 6") and the reward.

Verified on screen and against the save: 9 of 18 complete on the current village, the button clear of
the resource bars, and the payout exact - gold 319 -> 368, which is the sum of the nine rewards
(12 + 6 + 27 + 4), with the toast "9 objectives complete  +49 gold". Stripping the `objectives` line
and relaunching pays the same 49 again and writes the same mask (36600), so the persistence path is
exercised in both directions.

## Dec 19 - Objectives, part two: the loot and defence categories

The first six categories only counted things the village already tracked. The wiki's remaining
single-player ones need lifetime totals, so the save gained two counters, both written as their own
lines and both absent from older saves (which read them as zero, the way the nine-number army line
works):

- `looted <food> <wood> <stone>` - every resource banked from a battle, added where the loot is
  actually banked (VillageScene's end-of-battle path, the one-shot write that also pays gold).
- `raidswon N` - incremented in `ApplyRaid` when the castle holds (percent under 50).

That completes the list at 30 objectives in ten categories. New:

| category | tiers | gold |
|---|---|---|
| Plunderer | loot 30,000 / 100,000 / 500,000 food | 3 / 6 / 10 |
| Ransacker | loot 30,000 / 100,000 / 500,000 wood | 3 / 6 / 10 |
| Marauder | loot 10,000 / 60,000 / 100,000 stone | 4 / 8 / 16 |
| Castle Defender | hold off 1 / 10 / 50 raids | 2 / 16 / 30 |

Two deliberate deviations from the wiki, both because the clone is single-player. Castle Defender's
wiki tiers are 10 / 100 / 1,000 holds, which assume constant multiplayer raiding; this clone caps
raids at one per three hours, so those thresholds would be unreachable (1,000 holds is five months of
leaving the game open) and 1 / 10 / 50 is the same shape at a reachable scale. Marauder's third tier
reward is a literal "?" on the wiki; 16 gold continues the page's own progression.

The screen now carries all ten categories as two columns of five blocks, each a heading and three
rows, so the whole list still fits one screen with no scrolling and no paging.

Verified end to end, not just built: fought campaign level 1 through the UI (three squads deployed,
three stars) and the save came back with `looted 21017 54805 25440`; on the next Home entry that paid
"2 objectives complete  +7 gold" (Ransacker tier 1 and Marauder tier 1) and set exactly those two bits
in the mask. Then aged the newest raid past the three-hour gate with a weak raider (`CS_RAID_POWER=0.05`),
the defence held at 0%, `raidswon` went to 1 and Castle Defender's first tier paid on the next entry.
Screen checked at 1280x720: no overlap in the compact rows, and the loot rows show real progress
(21017 / 30000, 54805 / 100000, 25440 / 60000), 12 of 30 complete.

## Dec 19 - the next objective, on Home

Objectives were only reachable by tapping GOALS, so a player who never opened it got no direction
from the feature at all - which is the reason the feature exists. Home now carries a one-line tracker
under the top bar: "NEXT  Advance the Keep to level 2   1 / 2  [2 gold]".

It shows the first objective that is not met, its live progress and its reward, refreshes from the
save every two seconds, and tapping it opens the Objectives screen. Objectives that are already met
but not yet paid are skipped, so the line never shows something the player has already done.

Checked on screen at 1280x720: the line reads cleanly over the castle with no text collision (the
first attempt had the label touching the objective name and the progress running into it - the pill
was widened and the label given room), and clicking it lands on Objectives.
## Dec 19 - first-run audit: a new player's first five minutes

Walked the opening path as someone who has never run the game: launch, title, PLAY, Home, pick a
building, upgrade it, build something, train troops, first campaign battle, back to Home. Two things
broke that path and are fixed here.

The NEXT line on Home was blank for a brand-new player. It read the save file and gave up when there
was no save yet - but a fresh install has no save, which is exactly the player who most needs to be
told what to do first. It now falls back to an empty save (the starting castle) and shows the first
objective, "Advance the Keep to level 2". Confirmed on a wiped save directory.

The upgrade cost in the building panel was written out long - "Cost: 100 food, 100 wood, 50 stone" -
starting at x=560, which ran under the Upgrade button at x=744. It is now laid out as icons and
numbers from the measured label width, so the row is only as wide as it needs to be, and it sits on
its own baseline clear of the level text above and the button to the right. The repair line uses the
same row, so a wrecked building reads the same way.

Checked on screen at 1280x720 on a wiped save: NEXT visible and clickable on a fresh castle, and the
Keep panel reads "Keep / Level 1 / Cost 100 100 50" with nothing overlapping.
## Dec 19 - the peace treaty is real now

The Home HUD has always counted down a "Peace Treaty", and it meant nothing: `MaybeRaid()` looked only
at the gap since the last recorded raid, so a castle with no raid history - a brand-new player - was
attacked on their first visit to Home. The audit run caught it: IronFist_Lars hit a fresh castle for
69% destruction and 13k food on entry, before the player had trained a single troop, while the HUD
over the wreckage still showed 14h 38m of peace.

The countdown is now the rule. Peace is stored in the save (`peace <seconds>`, a new line, so older
saves just read -1) and `MaybeRaid()` returns while it is running. A new castle starts under the same
14h 38m 25s the HUD shows, an existing save picks that up once and then counts down from there, and
once it reaches zero raids resume on the usual three-hour gap.

Verified three ways: a wiped save directory now opens on a clean castle with 500 gold, peace counting
down and no raider; the same save with `peace 0` edited in still gets raided, so the mechanic itself
is untouched; and the working save loads and settles its objectives exactly as before (gold 319 to
368, no new raid on top).
## Dec 19 - the Army Camp says something when the queue is empty

The training panel is a third of the screen and, with nothing queued, it held one grey word: "Idle". A
new player's first look at the Army Camp is exactly that state, so the panel now uses the space: the
idle line, "Tap TRAIN to queue troops", "They train one at a time", the army space as a number and a
bar against the camp's 50, and a line saying the army is what fights in the campaign. Everything is
inside the panel's own width (the first attempt at the closing line ran off both edges at 17px and was
shortened).

Checked on screen at 1280x720 with an empty queue and with a queue running: the idle block reads
cleanly with margins on all four sides, and a queued fight still shows the portrait, name, timer, bar
and NEXT list as before.
## Dec 19 - the Build screen explains itself

The Build list used to fill only the left two-thirds of the canvas and said nothing about what any of
the buildings are for - a new player had to guess the difference between a Mill, a Lumber Camp and a
Quarry from the name and the price. The right-hand third is now a panel, laid out the same way as the
Army Camp's: with nothing under the cursor it says to point at a building; with a row hovered it shows
the name, one line saying what the building does, the price as icons and numbers, the build time, and
whether any copies are already waiting to be placed.

The blurbs are written against what the code actually does, not the real game's wording: the Mill
produces wood here and the Lumber Camp stores it, so the panel says exactly that.

Checked on screen at 1280x720 in all three states - nothing hovered, a paid building (Farm: cost 125
wood, 10s) and the free tutorial Barracks ("Free", 0s). The first pass had the "Cost" label sitting on
top of the first icon, and the free case printed "Free" over the label; both are fixed and re-checked.
## Dec 19 - troops are spent in battle

A campaign attack used to leave the saved army exactly as it was, so the same troops could attack
forever while the result panel reported the losses. Casualties now stick: when a battle banks its loot
it also writes the army back as "the reserve you never deployed, plus everything still standing". Units
that died are gone. Heroes are exempt - the King and the Sultan level through the Hall of Heroes and are
never lost, which is what the real game does.

Because only units that actually died are removed, the cost of a battle is the loss it produced, not a
flat fee: a clean fight costs nothing, a bad one costs what it killed. That also means no separate
"casualty scaling" rule was needed - the numbers already come out of the fight.

Verified both directions on real UI battles. Clean fight: campaign level 1 attacked with 6 infantry and
4 archers, both squads deployed to x0, loot banked (21017/54805/25440, gold +18), save came back
`army 6 4` - all ten survived, which is what the measured curve says level 1 costs. Bloody fight:
the same 3 infantry and 2 archers sent into level 9 came back as `army 0 0 0 0 0 0 0 0 0`. The
empty army then met the NO TROOPS IN YOUR ARMY prompt on the next attack, offering TRAIN TROOPS or
BACK TO CASTLE, so nobody is stranded - the way out is on screen.

The same pass caught a bug in the peace treaty added earlier today: the "this save predates the
field" sentinel was written as -1 and then clamped to 0 when read back, so any older save lost its
protection the first time it was saved. A negative value now stays negative, and a save carrying
`peace -1.000` comes back under a full 14h 38m treaty instead of none.
## Dec 19 - the Shop says which number is the price

A Shop row read "Food Crate, 100 gold, 5,000 food" with no words on it, so the first thing the row asked
a new player was which of the two numbers they were paying. Two labels above the list, "Cost" over the
gold column and "You get" over the resources, settle it without touching the rows.

Checked on screen at 1280x720: the labels sit above the panel, clear of the title and of every row.
The University screen was checked in the same pass and needs nothing - each line already carries its
effect, its level, its gold cost, its time and a footer saying research runs while you play.

## 2026-12-19 12:30 IST - Battle Log audit: no invented raid history
- Audited the Battle Log (both tabs) on a real save and on a wiped save.
- Found: with no real raids the Defense Log fell back to three fabricated entries ("Your defense lost!", 50,001 food taken, 15m ago). A brand-new player was being told strangers had already looted the castle. Removed the sample set; the tab now shows "No raids yet - nobody has attacked your castle".
- Added a "drag the list to scroll" strip when more rows exist than fit (the list was already drag-scrollable, but nothing said so and the third row was silently clipped). First placement overlaid the third row's troop labels; it now sits on its own dark strip and reads cleanly (/downloads/lgJ.png).
- Verified on screen: fresh save shows the empty state (/downloads/lgG.png); Attack Log empty state on the same save.

## 2026-12-19 12:31 IST - Move mode banner no longer sits on the NEXT tracker
- Move mode works: MOVE turns to DONE (green), dragging a piece shows the footprint, a bad drop says "Can't place it there", and the layout is kept on leaving the mode.
- The "MOVE MODE - drag to rearrange" banner was drawn at y=96, straight through the NEXT strip's text. It now has its own dark strip just below the tracker (/downloads/mv3.png).

## 2026-12-19 12:37 IST - arm64 APK rebuilt from HEAD and republished
- The APK on the release was from 4eb55e0 (09:49) and did not carry today's work. Rebuilt arm64 from b52397a with scripts/build_android_apk.sh (clean build-android first, since the CMake cache pins the ABI), verified apksigner, verified the APK holds only lib/arm64-v8a, then replaced the release asset under the same filename so the download link is unchanged.
- sha256 8a45b67b77a80346b42e99566a1e1bf77fb0e81943fa48e6cecc4c1398a68e6a, 13,040,291 bytes; the downloaded file from the release matches it byte for byte.

## 2026-12-19 12:44 IST - Launcher icon: the real Castle Siege art, all densities
- Source: the official cover art in his reference pack (`aoe-castle-siege-images`, `aoe_wiki_category/AoE_Castle_Siege_cover_art.jpeg`, 480x480). The top 82px is the green Xbox store band, not artwork, so `scripts/gen_launcher_icon.py` crops it off and squares up what remains (king, sword, AGE OF EMPIRES wordmark).
- Wired as a real launcher icon: adaptive icon (foreground art at 88% of the 108dp canvas + flat background colour sampled from the art) for Android 8+, and legacy square plus masked round mipmaps at 48/72/96/144/192 for older devices. Checked the 88% scale against both a circle and a squircle mask: the wordmark stays whole in each.
- Build script now compiles and links `android/app/src/main/res` (`aapt2 compile` + `-R`), which it never did before - that is why the launcher showed the default Android robot.
- Verified: `aapt2 dump badging` reports label "Castle Siege" and the adaptive icon; on the API 24 x86_64 emulator the app drawer shows the real icon and the app launches to the title screen (/downloads/android_drawer2.png, /downloads/android_launch_icon.png).
- Signing: builds used to generate a throwaway debug key inside the throwaway work dir, so every rebuild was signed with a different key and could not install over the last one. `android/debug.keystore` is now committed and the script uses it, so updates install over each other from this build on. The APK he already has was signed with one of the old keys, so this one still needs one uninstall first.

## 2026-12-19 12:58 IST - Touch work item 1: edge-to-edge canvas (in progress)
- Renderers no longer letterbox to 16:9: the canvas keeps height 720 and widens to the screen's real aspect (`CanvasSize().x`), set in Init as well as Resize because Android never sends a resize.
- Design space stays 1280 wide; `Services::uiShift` and `Painter::shiftX` move every scene's drawing into place, and full-canvas backdrops (x<=0, w>=1280) are stretched over the whole canvas instead of being shifted, so no bare strip is left at an edge. Input is converted back to design space in `Application::OnMouse`.
- MainActivity: immersive sticky (status + nav bars hidden, return on an edge swipe), draw into the display cutout, keep screen on. Settings prints "Pinch to zoom, drag to pan the village" on Android instead of the F11 line.
- Verified on the desktop build at 1600x720: the grass, HUD and village fill the whole width with no side bars (/downloads/wide_1600.png).
- NOT verified yet: the Android side. The emulator run at 12:56 still showed the status bar and side bars because that APK was built before the Init fix; the rebuild and re-check are next.
- Follow-up: the first Android attempt still showed the status bar because SDLActivity re-applies its own system-UI flags on resume. Re-applying in `onResume` plus a 400ms post on the decor view fixed it. Verified on the emulator (no policy_control override): status bar gone, title art fills all 1280x720 with no side bars (/downloads/android_edge6.png). The wide canvas is proven separately on the desktop build at 1600x720 (/downloads/wide_1600.png); a 20:9 phone is still untested.

## 2026-12-19 13:33 - touch: one-finger pan (item 2) working on the emulator
- `HomeScene::UpdateTouch` now pans from frame-to-frame pointer deltas instead of relying on a stable
  pointer id, so it works whether the platform reports fingers, the mouse, or touches-as-mouse.
  Two fingers still pinch (zoom 0.85-1.75, camera follows the pinch midpoint); a single held pointer
  pans the village; a pan over 12px swallows the tap so panning never selects a building.
- Verified on the x86_64 emulator with `adb shell input swipe 750 470 470 360 500`: the village
  shifted by exactly (-150, -75) px, which is the clamp limit (`kCamMaxX/kCamMaxY`), and no
  selection card appeared. Pinch zoom is implemented but could not be verified on the emulator -
  `adb shell input` cannot inject two fingers.

## 2026-12-19 13:58 - touch items 3 and 4, private signing key, one release build
- Item 3 (moving a building): the carried piece keeps the grab offset, so it no longer jumps to the
  finger or its centre; it snaps to the tile grid, the sprite follows the finger smoothly between
  tiles (fractional offset, clamped to half a tile) while the placement tile stays on the grid, and
  the target tile is tinted green with a green outline when valid, red when not, drawn over the
  sprite so it always reads. Dragging no longer pans the camera at the same time (that bug made the
  building look like it was not moving).
- Item 4 (map boundary): the world is now water with a sand shore, a ring of meadow and the 8x8
  buildable square in the middle, with a darker lip along the square's four edges. Placement is
  refused outside the square: the target tile is not clamped any more, it is marked invalid, drawn
  red and refused on drop with "Can't place it there".
- Signing: scripts/build_android_apk.sh now signs with the user's private key kept outside the repo
  (/home/sandbox/.vault/castle-release/), never with a repo keystore, and prints the certificate it
  signed with. Verified: cert SHA-256 99e63b9c...0914322. A vault entry records the path and
  fingerprint, no secret.
- Verified on the x86_64 emulator with touch (adb shell input swipe): a building dragged from the
  village into the courtyard moved there, and a drag out over the water was refused with the toast.
  Verified on the desktop build with the mouse: the green valid preview and the red invalid preview.
  NOT verified: pinch zoom (adb cannot inject two fingers), and the arm64 APK has still never run on
  a real phone.
- 2026-12-19 14:45 Launcher icon: the adaptive foreground cropped the store cover to fill a square, so the launcher showed the king filling the frame with the AGE OF EMPIRES wordmark cut off. `scripts/gen_launcher_icon.py` now builds the icon from the game's own title art (`Age_of_Empires_Castle_Siege_logo.png`, the complete AGE OF EMPIRES / Castle Siege mark) fitted, never cropped, on the cover art's own top-edge colour `#47BCD9`. Each variant is scaled to its own rule: legacy square 90% of the tile (nothing masks it), legacy round and the adaptive foreground sized by `fit_in_circle()` to the largest scale at which every visible pixel stays inside the mask circle (legacy round: the full tile circle; adaptive: the 66dp safe circle, 33dp radius), so no mask cuts the mark. All five densities, both legacy variants, the adaptive foreground and the anydpi-v26 XML are regenerated from that one source. Checked visually in the emulator app drawer (API 24 draws the legacy icon, launcher-masked to a squircle) at commit 7596d6c and again after the per-variant scaling. Release asset replaced under the same name, sha256 `d959a8831cb0962a2d3f9d91faa8fdbe2bf2d1e76189b139c10e5e2e0ae3bed7`. Not verified: the adaptive icon path cannot render on an API 24 emulator, so the circle/squircle mask on Android 8+ is computed, not seen; no installer dialog on the emulator (adb installs directly).
- 2026-12-19 14:46 Icon scaling measured rather than eyeballed (`scripts/measure_launcher_icon.py`, which reads the generated mipmaps back and reports the visible mark's bounding box). Source art `Age_of_Empires_Castle_Siege_logo.png` is already tight: its non-transparent bbox is (4,6,348,290) of 353x296 and does not change between alpha thresholds 8 and 240, so there is no margin to autocrop. Measured widths of the visible mark: legacy square 89.6% (mdpi) / 89.6% (xhdpi) / 90.1% (xxxhdpi) of the tile; legacy round 75.0 / 76.0 / 76.0% (the circle mask is the limit, the banner tips sit on it); adaptive foreground 70.8% of the visible 72dp tile, which is 77.3% of the 66dp safe width (the diagonal to the flag tip is the limit). Nothing is cut in any of the three masks. Verified that the published APK carries these exact files: every `mipmap-*dpi-v4/ic_launcher*.png` in the APK is pixel-identical to the source PNG (aapt2 re-encodes the bytes, so the comparison is on pixels). Earlier preview drew the adaptive mask over the full 108dp bleed canvas instead of the 72dp visible area, which is why it looked small.
- 2026-12-19 14:57 Save export/import on Android, both directions proved on the API 24 emulator. `MainActivity.exportSave()` copies `files/save/castle.sav` out: on API 29+ through `MediaStore.Downloads` with DISPLAY_NAME `castle-siege-YYYYMMDD-HHMM.sav`, MIME `text/plain` and RELATIVE_PATH Downloads; on older releases to `getExternalFilesDir()/castle-siege-*.sav`. `MainActivity.importSave()` opens `ACTION_OPEN_DOCUMENT` (`*/*`, CATEGORY_OPENABLE), and `onActivityResult` copies the chosen bytes to `save/castle.sav.incoming`, deletes the old save and its `.bak`, renames the incoming file into place, then restarts the activity so the game reloads. Settings gains EXPORT SAVE / IMPORT SAVE in the Android build only, plus a shrink-to-fit message line (`SettingsScene.cpp`). Proof: export wrote `castle-siege-20261219-1454.sav` (2246 bytes, resources 45222/47325/17337) which pulled back and parsed as a valid v2 save; then a test save with resources 111111/222222/333333 was picked through the system picker, the app restarted, and the Home HUD showed 111,638 / 222,442 / 333,448 (the three values plus ~1 minute of trickle). Screenshots `/downloads/imp19.png` (HUD after import), `/downloads/imp16.png` (picker row highlighted), `/downloads/imp2.png` (Settings with both buttons). Caveat: on API 24 `MediaStore` does not index the `.sav` extension, so the test picked a `.png` whose bytes are identical to the `.sav` (md5 match); the import path itself does not look at the extension or MIME. On Android 10+ the export is indexed with MIME `text/plain`, which the picker's `*/*` filter shows. The save still lives in app-private storage, so an uninstall wipes the village; export is what makes a reinstall survivable.
- 2026-12-19 15:27 Move mode: every movable piece is now outlined. The old pass drew a white wash at alpha 0.10 under each sprite, which was invisible over a busy village, so the mode did not say what could be moved. Each piece now gets a cream outline (2px, alpha 0.62, 3px and alpha 0.95 under the finger) drawn over its sprite, with a light 0.13 wash. Verified on the x86_64 emulator with touch: the whole layout reads as outlined, and dragging a round tower from the left edge into the courtyard still picks, carries and drops correctly (/downloads/mv4.png before the drag, /downloads/mv5.png after it). Not published on its own; it rides with the next build.
- 2026-12-19 16:58 Cavalry now goes for the garrison. The wiki gives Cavalry the preferred target
  "foot soldiers", and the only foot soldiers on the field are the defenders, so a cavalryman
  crosses to the nearest live defender instead of ploughing into the nearest building. The rule
  lives in `UpdateUnits` (VillageScene.cpp): after the in-reach defender check it seeks the nearest
  live defender anywhere on the field, skipping men who are routing so a chase after a fleeing
  guard cannot drag the squad to the map edge, and a squad the player has ordered onto a building
  keeps that order. A first cut leashed the chase to 12 tiles; that was wrong and is gone - on the
  big castles the garrison stands deep inside, so the leash never fired and the change was inert.
  Verified: it compiles, the level-10 harness runs, and `CS_DEBUG_CAV=1` prints each chase it takes
  (from, to, distance). Still to re-measure: the campaign curve, because this changes battle
  outcomes - the documented figures to compare against are level 8 costing 10 men and level 9
  costing 28 in 111s. `CS_SIM_LEVEL` is slow in this container (a level at `CS_SIM_STEPS=25` takes
  minutes of wall clock per ten seconds of battle), so that run needs to be started early and left
  alone. A `CS_SIM_NORENDER` fast path was tried and stalls the fight instead of speeding it up,
  probably because asset upload happens in the render pass; it was reverted.
- 2026-12-19 16:27 Published. The arm64 build carries both of today's steps: the move-mode
  outlines (381e367) and the cavalry preferred target (4d2ccc1). Release asset replaced under the
  same name, sha256 6859b61cc4b8a19f06d0122d32be1ec61de605d22dd87800c12e3183247e5488, 13,389,922
  bytes, verified by downloading the asset back and comparing the hash. The same tree was built for
  x86_64, installed on the API 24 emulator and played: the title screen, Home, the campaign list and
  two level-1 battles all ran, with the 27/24/12 army deploying and the fight ending in a 3-star
  victory. What that run did not isolate is a clean frame of the cavalry crossing to the garrison -
  level 1's garrison dies too fast to catch it - so the cavalry change is proven to compile, run and
  fight, not yet proven to change the fight in the way it was written to.
- 2026-12-19 17:03 Two corrections to the entry above. First, the published APK (16:27, sha256
  6859b61c...) still carries the 12-tile leash version, because that is the build that was installed
  and played on the emulator; the source now has the better rule (any live defender, routed men
  skipped), so the next publish carries it. Do not describe the download as having the chase rule
  until that publish lands. Second, the harness is not usable in this container today: every
  `CS_SIM_LEVEL` run under `xvfb-run` produced no `[sim]` line at all - not level 10, not level 1
  with a 9/8/6 army, not with the debug hook on - so the fight never progresses there, most likely
  because Xvfb offers no GLX and the renderer never comes up. That is why the curve was not
  re-measured. Measuring it needs either a real GL context, a headless path that does not create a
  window, or a fight driven on the emulator, and it should be settled before the next publish.
- 2026-12-19 17:35 The box stalled at 17:21 (a Gradle build and the TCG emulator on two cores, load
  average 9) and nothing could be checked for a while; it recovered once the emulator, Gradle and
  the leftover harness runs were killed, and the tree is clean at 442d043 with the chase log back
  behind `CS_DEBUG_CAV` (the unconditional version used for one emulator build is gone, nothing
  uncommitted). What the emulator showed of the new chase rule before the stall: with an army of
  cavalry alone on The Citadel, one squad deployed outside the south wall and by the next look the
  squad was gone from the field with destruction still at 0% - cavalry crossing the courtyard
  towards the garrison instead of stopping at the first building, and dying to the towers and the
  garrison on the way. That is the intended behaviour and it is also a real balance cost, which is
  why the curve needs measuring before the next publish. It is not visual proof: a still frame
  cannot show a unit that has already died, and I did not catch the squad mid-cross.
- 2026-12-19 17:53 How to verify battle behaviour on Android, since two routes are dead ends: the
  xvfb harness prints nothing in this container, and the app's own stderr does NOT reach logcat (a
  build with an unconditional `fprintf` in the chase path logged nothing, while SDL's own messages
  still appeared under the `SDL/APP` tag), so a debug print cannot be read off the emulator. What
  does work is drawing the evidence on the canvas - a counter or marker in the HUD shows up in a
  screenshot. Reverted the temporary unconditional print afterwards; the tree is clean and the log
  is back behind `CS_DEBUG_CAV`.
- 2026-12-19 18:24 The cavalry chase is proved on the emulator, and published. Since neither the
  harness nor logcat can show it, the evidence was drawn on the canvas for one build: a temporary
  HUD line `CAV CHASE n  GUARDS m` in DrawHud, plus a counter incremented in the chase path. With an
  army of cavalry alone attacking The Citadel it read **CAV CHASE 314  GUARDS 45** seconds after the
  first squad landed, so the rule fires in a real fight and the garrison is what it is chasing
  (/downloads/p2.png, header cropped at /downloads/p2_h.png). The temporary HUD line and counter are
  reverted; the tree is clean at 7bb3422 with nothing debug-only left in it.
  Published the corrected rule: same asset name, sha256
  1aa192de4590407bd56f15635c522fd8a25a66d3785ff0b1d1488d263ff1845d, 13,389,922 bytes, download-back
  verified. Still unmeasured: what the chase costs on the campaign curve. Cavalry now trade
  themselves against the garrison rather than grinding buildings, so levels 8-10 are probably
  harder than the documented 10 and 28 men lost; that measurement is the next step and it should be
  done on the emulator by comparing the save's `army` line before and after a fight.

## Dec 19, 19:05 - Emulator attempt at pricing the chase on the curve (inconclusive, and why)

Tried to measure the cavalry chase's cost on the campaign curve by fighting level 9 on the
emulator and reading the save's `army` line before and after. Two runs, same castle, same saved
army (27 infantry / 24 archers / 12 cavalry):

- Run A: deployed 18 infantry + 16 archers + 18 cavalry. DEFEAT, **5% destruction**, 0 stars,
  clock ran out. All 40 garrison guards died (CAV CHASE 1007 / GUARDS 0 at the end). Lost 18
  infantry and 18 cavalry; 16 archers survived.
- Run B: same castle, army line rewritten, deployed 18 infantry + 24 archers, and the two cavalry
  taps landed inside the wall and were rejected, so the 12 cavalry stayed in camp. DEFEAT,
  **1% destruction**, 28 of the 40 guards still alive. Lost 18 infantry and all 24 archers; 9
  infantry survived.

What this actually says: at level 9 the garrison is the whole fight. In run A the cavalry cleared
every guard in the castle and the foot still could not dent it (5%); in run B, with no cavalry,
the foot did not even dent the garrison (1%, 28 guards alive). Neither composition came close to
taking the castle, so level 9 is unwinnable for this army with or without the chase - the chase is
not what breaks it, and nothing here justifies a balance change.

Why it is not a like-for-like comparison, and must not be quoted as one: the documented reference
comes from `CS_SIM_LEVEL` with a 51-unit troop-level-3 army (20 infantry / 20 archer / 6 cavalry /
2 templar / 1 catapult / both heroes), where levels 1-9 all come out 3 stars and level 9 costs
nothing at all (clock 76s, lost 0) while level 10 costs 7, and this emulator army is 63 units at an unverified troop level. The
troop bar showed badges 9/8/6 on both runs, and rewriting the save's `built` line to `3 3 3 ...`
did not change them, so troop level cannot be set from the save as hoped (the level the sim uses
comes from the barracks/archery levels at load, but the save's `built` line is evidently not the
one that feeds it on an existing village).

Re-running the reference in this environment is not possible as things stand, so the chase's cost on
the curve stays **unmeasured** rather than measured-and-fine. The harness needs a real GL context:
`SDL_VIDEODRIVER=dummy` stops at "OpenGL support is either not configured in SDL or not available in
current SDL video driver (dummy)", and the earlier `xvfb-run` attempt produced no `[sim]` line at all
(Dec 19, earlier entry). The Android build cannot report the sim's line either, because the app's
stdout/stderr do not reach logcat - only SDL's own lines appear. So there are three routes and all
three are shut here: emulator (troop level cannot be pinned), dummy driver (no GL), xvfb (no sim line).

What is left that is honest: the rule is proved to work (chase rule, `[cav]` log, and the emulator
run A above where 18 cavalry cleared all 40 guards), the curve cost is unmeasured, and no balance
change follows. If it ever needs pricing, the cheapest route is a machine with working GL so
`CS_SIM_LEVEL=9 CS_SIM_TROOPLVL=3` with the 51-unit army above can be compared against lost=0.

Correction to `docs/gaps.md`: that file said level 8 costs 10 men and level 9 costs 23, which does
not match the measured table (level 8 costs 2, level 9 costs 0, level 10 costs 7). Fixed there.

## Dec 19, 19:30 - Screenshots without a device: `CS_SHOT` and `CS_SHOT_SCENE`

Verification used to mean building the APK, booting the TCG emulator, installing and clicking
through the UI, which is minutes per look and the reason several visual checks were skipped today.
The engine can photograph itself now:

    CS_SHOT_SCENE=home CS_SHOT=/tmp/home.ppm CS_SHOT_FRAME=240 ./build/CastleSiege

under any X display (an `Xvfb :99 -screen 0 1280x720x24` is enough, no window manager, no GL
driver beyond mesa's software path). At the given frame the GL backend reads the framebuffer with
`glReadPixels` and writes a PPM before the buffer swap, then exits. PPM because the engine has no
image writer and needs none: `ffmpeg -i home.ppm home.png` converts it.

- `CS_SHOT` (path) and `CS_SHOT_FRAME` (default 45) are the trigger; `CS_SHOT_HOLD` keeps the game
  alive after the shot instead of exiting.
- `CS_SHOT_SCENE=home` opens the castle directly instead of the title, so a screen that normally
  needs clicks can be photographed.
- Run it from the repo root, not from `build/`: the asset root is resolved from the working
  directory, and from `build/` the atlas does not load (the screenshot comes out with "LOADING ART"
  over an empty field - that was the first attempt).

Verified: the home village renders complete with atlas art, HUD and villagers, one screenshot in
about 15 seconds end to end. This does not make the battle harness (`CS_SIM_LEVEL`) work - that
needs the game loop to run a full fight and still dies here - but every visual check is now cheap,
which is what the art pass needs.

## Dec 19, 19:45 - Screen sweep with the new camera, and one real defect

With `CS_SHOT`/`CS_SHOT_SCENE` in place every screen can be photographed in seconds, so all six
screens that do not need a click were walked: ARMY CAMP, SHOP, UNIVERSITY, CAMPAIGN, UPGRADE and
GOALS (screenshots `sc_army`, `sc_shop`, `sc_research`, `sc_campaign`, `sc_upgrade`, `sc_goals`).
Five of them are clean - no clipped text, no overlapping labels, costs and rewards lined up.

**First finding was a bug in the camera, not in the game.** The first pass of GOALS looked wrong:
the bottom-right objective ("Hold off 50 raids", 0 / 50) had its tick box, its progress and its gold
diamond but no reward number, and both footer lines were missing. Three experiments said it was not
the screen's maths - a debug print showed the row at `i=29 gold=30 x=1202 y=618 w=572`, well inside
the panel; moving that number 40px left still painted nothing; drawing the rows in reverse order made
it appear. That last result was the clue: the missing pieces were whatever was still sitting in the
renderer's vertex batch when the shot was taken, because `CS_SHOT` reads the framebuffer *before*
`EndFrame()`, and `EndFrame()` is what flushes the batch and swaps.

Fix: `IRenderDevice::FlushBatch()` (a no-op by default, `Flush()` in the GL backend) is called by the
harness before `glReadPixels`. Re-shot, GOALS is complete: every reward number paints, the footer
reads "Objectives pay gold the first time they are met." and "9 / 30 complete". ARMY CAMP also
gained its "NEXT 1. Battering Ram" line, which the first pass had cut off the same way.

So: no defect in the game, but the first sweep's screenshots were each missing their last few draws.
All six were re-taken with the fix (`sc2_army`, `sc2_shop`, `sc2_research`, `sc2_campaign`,
`sc2_upgrade`, `sc_goals2`) and are clean - no clipped text, no overlapping labels, costs and rewards
lined up, no missing numbers. Any future screenshot from this harness is trustworthy now; one taken
without `FlushBatch` is not.

## Dec 19, 20:00 - The locked-hero padlock reads as a padlock

Sweeping the remaining screens with `CS_SHOT` (BUILD, HERO SELECT, BATTLE LOG, SETTINGS, and battle
castles) turned up one thing worth changing. In HERO SELECT the locked cells drew their padlock
as an 18x13 gold rectangle with a 3px dark arc above it, sitting on the portrait's face: at cell size
it read as a plain gold square, which is what it looked like in the first screenshot of that screen.

Redrawn as a badge: a soft dark disc for contrast, a shackle drawn twice (a 5px dark stroke with a
2.6px metal stroke on top, so it keeps an outline at any size), a body with a top highlight and a
bottom shade, and a keyhole. Checked at cell size and at 3x zoom in `sc4_hero.png` - it now reads as a
lock at the 100px cell the screen uses, and it no longer looks like a missing icon.

Everything else on those screens was clean: BUILD's right-hand panel already skips zero costs and
shows only what the selected building actually needs, the battle HUD and troop bar are aligned, the
log and settings screens have no clipped or overlapping text.

Correction to the line above, found while photographing battle castles properly: `CS_TEST_LEVEL` was
being ignored by the shot harness. That variable is read in `LoadingScene`, which sets
`Game().campaignLevel` before opening the battle, and going straight to the battle scene skipped it -
so the first "level 9" shot was actually the default castle, the same one for every level. The harness
now sets `campaignLevel` itself when `CS_SHOT_SCENE=battle`, and the levels do differ: level 1 is a
single-gate fort with one keep, level 9 is the two-gate "High Walls" castle with crossbow towers,
trebuchets and catapult emplacements. Checked all three (`sc6_battle1`, `sc5_battle5`, `sc6_battle9`).

Still open from the art list, unchanged: painted Crossbowman and Battering Ram portraits (the hue
recolour ships), a painted troop sheet, and building animation frames - all three need hand-painted or
licensed art, which is why they are documented rather than attempted again.

## Dec 19, 20:25 - The title screen's PLAY button is a gold plate now
It was a flat green rectangle sitting under the logo - the weakest thing on the first screen a player sees.
It is now a gold plate inside a bronze bevel: ground shadow, gloss band, top glint, darker lower lip, and a slow
1.2% breath so it reads as the one thing to press. Hover still brightens and grows it 6%.

The hit rect is untouched (`playRect_` 540,610,200,70); only the drawing got bigger than it, so every click that
worked before still works. Verified with the camera (`CS_SHOT_SCENE=title`, frame 150): the plate is centred under
the Castle Siege banner, the text is legible at 720p, and nothing else on the screen moved.

## Dec 19, 20:35 - The result panel now says what the battle cost you
The panel reported loot, gold and stars, but nothing about troops. Losses were already saved and already in the
battle log, so a player could lose his whole squad and the screen in front of him would not mention it. It now
carries a "Lost: Infantry x3, Archer x1" line (green "No troops lost" when the squad came back whole), built from
the same start-vs-standing counts the save uses, and it drops to "+N more" rather than running off the panel.
Heroes are never lost, so they are never listed.

Two things fixed underneath it: the panel's gold line was pinned to absolute y (428/442) and only landed right
because the panel never moved, and the two buttons were positioned from a second copy of the panel's geometry.
Both now come from one set of constants (`kResPW/kResPH/kResPX/kResPY`), and the panel grew 420 -> 480 tall to
hold the new line with room above the buttons.

Verified with the camera on both branches: a 3-star win (No troops lost) and a 4-troop defeat at castle 9
(`Lost: Infantry x3, Archer x1`). Shots: sc8_result.png, sc8_defeat.png.

## Dec 19, 20:52 - The loading screen teaches one control per launch
The loading screen was black with spinning swords and "Loading..." - three seconds on every start doing nothing.
It now carries one control hint under the text, picked from five by the clock so it changes run to run and holds
still for the whole run (a per-frame re-roll strobed, which is how the first version was written and caught).

The five are all true of this build: tap a wall or building to send the next squad; tap a hero slot when it says
SKILL!; move mode drags buildings; gold from battles buys crates in the Shop; a first campaign clear pays 3
pennants. Nothing else on the screen changed.

`CS_SHOT_SCENE=loading` was added to the harness for this, so the loading screen can be photographed too.
Verified with the camera: same tip at frames 12 and 24 of one run, a different tip on the next run.

## Dec 19, 21:00 - A tap that sends no squad now says why
On a phone, a deploy tap that put nothing on the field was completely silent: it only cleared the target marker.
Three things cause it - the spot is not deployable ground, the selected troop type has none left, or the tap
landed on a building (which sets a target instead) - and the player had no way to tell them apart from a dropped
input. It now draws a red mark at the spot for 0.8s plus one line: "Can't send troops there" or "No Infantry
left to send".

Nothing else changed; a tap on a building still sets the target, and a valid deploy still deploys.
`CS_BADTAP=1` holds the marker up so the camera can photograph it (shot: sc11_badtap.png).

## Dec 19, 21:03 - Icons no longer drift off their buttons on a phone-shaped screen
Every shot until now was 16:9, and his phone is not. Adding `CS_WINDOW=WxH` to the dev harness made the difference
visible: at 1600x720 (20:9) the painter shifts its shapes and text to centre the 1280-wide design space, but every
icon drawn as a sprite went through `RenderDevice::DrawSprite` directly and never got the shift. On the home screen
that put the campaign tent, the attack swords, the builder hammer and both currency crowns 160px left of their
buttons - two of the four main buttons looked empty.

Fixed at the source: `Painter::Fill(const Rect&)` was also bypassing the shift (it called the render device
directly), and it now delegates to the float overload, plus a new `Painter::Sprite` does the same shift and zoom for
textured draws. The icon helpers in Home, Army, BattleLog, HeroSelect and the battle troop bar shift their centre by
`uiShift` themselves, since they draw through the render device.

Nothing changes at 16:9, where the shift is zero - confirmed by re-shooting the home screen at both sizes and
comparing the columns side by side (cmp_labels.png). Shots: w20_home.png (before), w21_home.png (after).

## Dec 19, 21:22 - Zero costs are no longer drawn
The Build list printed all three resources for every row, so most read "900 / 0 / 0" and the Barracks read
"0 / 0 / 0" next to BUILT. A zero is not a price; it reads like data that failed to load. Both the Build and
Upgrade lists now draw only the resources a building actually costs, in the same fixed columns, so the numbers
still line up down the list.

Checked at 16:9 and at 1600x720: Build rows now show one or two numbers, Upgrade is unchanged (every level costs
all three). Shots: w24_build.png, w24_upgrade.png.

## Dec 19, 21:52 - Objectives progress reads with commas
The objective rows printed "84142 / 100000" while every other number in the game is grouped ("84,142"). The
progress figures now go through the same formatter, so the loot objectives read at a glance. Nothing else on the
screen moved; the column was already right-aligned against the reward diamond. Shot: w25_goals.png.

## Dec 19, 21:53 - The title art covers the whole screen on a wide phone
The title background was scaled to COVER the 1280-wide design space, not the screen. At 16:9 those are the same
thing; at 1600x720 it left a bare strip down the right side, about a fifth of the screen, where the clear colour
showed through with a hard seam against the art. It now covers the real canvas (and is centred on it), so the
image fills the screen at any aspect.

16:9 is unchanged - re-shot at both sizes to be sure (w26_title_1280x720.png, w26_title_1600x720.png).

## Dec 19, 21:53 - Army Camp says when the army is over capacity
Training past the cap left the bar looking like any other full bar, so nothing explained why the count read
"Army 107/50". The bar now fills red past 100% and carries a small OVER tag at its right end, inside the bevel.
Checked at both sizes (w27_army.png at 1600x720, w27_army_16x9.png at 1280x720); the normal state is unchanged.

## Dec 19, 21:59 - Every screen fills the width on a phone wider than 16:9
The engine grows the canvas sideways on a screen wider than 16:9 and shifts the 1280-wide design space to the
middle of it, and full-canvas backdrops are supposed to stretch over the whole canvas instead of being shifted.
That stretch was wrong: it moved the left edge out and grew the width by the same amount, which put the right
edge at 1280 + shift, so the last 160px of a 1600x720 screen kept the clear colour. The title screen and the
village escaped it (they draw their own cover), so it read as a Shop/Research/Hero/Army-only problem; nine of the
ten screens with a drawn ground had the strip. One line in gfx::Painter::Fill now pins a backdrop to the canvas.

Checked at 1600x720: shop, research, hero, army, goals, build, upgrade, settings, log, campaign, battle, loading,
home all reach both edges (w29_*.png), and shop at 1280x720 is byte-for-byte the same layout as before
(the fix is a no-op when the canvas is 1280 wide).

## Dec 19, 22:02 - The build button has a caption, and RESEARCH fits its button
The right-hand rail on the home screen captions every button except the hammer: GOALS, RESEARCH, SHOP and
UPGRADE all say what they are, and the one button that opens the build menu was an unlabelled picture. It now
reads BUILD, with its icon lifted to sit above the caption like the others. RESEARCH at 16px measured 91px wide
against an 86px button and ran onto both bevels; at 15px it sits inside the face (1160..1245 in a 1160..1246
face). Shots: w31_home_1280.png, w31_home_1600.png.

## Dec 19, 22:03 - A cleared level can always be replayed
The campaign list opened a level only when the one before it was cleared, so a save that holds stars on a level
whose predecessor has none showed three gold stars beside a LOCKED button. Normal play cannot reach that state
(you have to clear 4 to open 5), so this is a guard rather than a bug anyone has hit: the dev save on this box
does hold it, which is how it turned up. A level with stars is now always open and reads REPLAY. Shot:
w32_campaign_1600.png.

## Dec 19, 22:22 - The Windows release could lose a push to a racing build
The Windows workflow publishes its zip by uploading over the same asset name. Two pushes within a minute (which
is what happens when two small fixes go in back to back) started two runs at once, both clobbered the asset, and
the later run failed at "Publish to the windows-latest release" - so the release kept the older zip while the
newer commit looked published. The run for 0e4898f failed exactly that way tonight. The workflow now has a
concurrency group, so a second run waits instead of racing. A push that triggers a fresh run is what proves it.

## Dec 19, 22:26 - Pennants look the same on every screen
The same currency was drawn three ways: a light-blue flag in the shop header, a blue diamond next to a hero's
price, and a red triangle in the campaign header with the count in pink. A player reading "3" beside King had no
way to see it was the same thing as the 12 pennants at the top of the shop. One pennant glyph now (light-blue
flag on a pole, the count in the same blue) in the shop header, the hero prices and the campaign header.
Shots: w33_shop_1600.png, w33_campaign_1600.png, w33_shop_1280.png.

## Dec 19, 22:29 - Deploy hint no longer touches the troop bar
"Tap outside the walls to deploy your troops" sat at y=584 with the bar top at 606, so a selected card (lifted 9px)
had its top edge under the descenders. At 16:9 the text actually overlapped the Infantry card. Lifted to y=570; both
the deploy hint and the "send your next squad" hint. Shots: w35_battle1_1280.png, w35_battle1_1600.png.

## Dec 19, 22:32 - Upgrade and University lists sit in the middle of the screen
Both list screens drew an 840-wide panel from x=24, so at 1280 the right third of the screen was empty grass and
at 1600 it was worse. Panel, rows, scrollbar and the University caption now sit in a centred 840 column
(220..1060). University's panel also hugs its five rows now instead of a 532-tall box that was two thirds empty,
and its rows no longer poke 8px past the panel's right edge.
Shots: w38_upgrade_1280x720.png, w38_upgrade_1600x720.png, w38_research_1280x720.png, w38_research_1600x720.png.

## Dec 19, 22:38 - Gold can finish a build or an upgrade
The real game sells speed-ups. The building panel used to do nothing useful while a timer ran: its button said
Upgrade and tapping it only complained "Already under construction". Now, on a building that is being built or
upgraded, the panel shows "N% built" and the button reads Finish with a gold price (one gold per two real
minutes left, never less than three). Tapping it pays the gold and the timer completes on the next frame, so the
level goes up and the builder is freed exactly as if it had run out. `CS_TEST_FINISH=1` opens the panel on a
building put under construction, and `CS_TEST_FINISH_DO=1` also pays for it and prints the arithmetic.
Proved: Guard House lv 2 -> lv 3, gold 1008 -> 1005, remaining 0.000; panel and button checked at 1280x720
(w39_finish_1280.png, w40_finish_1280x720.png) and 1600x720 (w43_finish_1600.png). The button first read
"Finish now" and ran off its 124px plate, so it now says Finish.

## Dec 19, 22:41 - The same gold speed-up reaches the University
A running study's button said STUDYING and tapping it only complained "One research at a time". It now reads
"Finish 3g" (same price rule as the building panel: one gold per two real minutes left, floor of three) and pays
the gold to complete the study on the next frame. Other lines stay disabled while one study runs, as before.
Proved with `CS_TEST_RESEARCH=1` (starts one study) and `CS_TEST_RESEARCH_DO=1` (also finishes it): cost 3,
gold 855 -> 852, level 0 -> 1, remaining 0.0000. Shots: w44_research_finish_1280.png, w44_research_finish_1600.png.

## Dec 19, 22:53 - Gold finishes the front of the training queue too
Third and last place a timer runs. The TRAINING panel now carries a "Finish now N gold" button under the progress
bar (same price rule: one gold per two real minutes left, floor of three); it pays the gold and the queue tick
completes that unit on the next frame, so the man joins the army and the next order starts, exactly as if it had
trained out. The Army Camp now reads and writes gold with the rest of the save. The "NEXT" label is only drawn
when there is something after the front item - with one order in the queue it used to hang over empty space.
Proved with `CS_TEST_TRAIN=1` (queues two orders) and `CS_TEST_TRAIN_DO=1`: cost 3, gold 549 -> 546, queue 1 -> 0,
infantry 40 -> 41, and the save's army line reads 41. Shots: w46_army_finish_1280x720.png, w46_army_finish_1600x720.png.

## Dec 19, 22:57 - Battle: the X asks before it throws the raid away
The battle screen's close button used to end the raid on a single tap, losing every squad already on the field
with no way back. It now opens a confirm dialog over the dimmed field: "Leave the battle? The troops you have
deployed stay lost, and the raid ends here." KEEP FIGHTING dismisses it (the raid and the clock carry on), LEAVE
ends the raid as the X used to. The first cut set KEEP FIGHTING at 24px in a 200px plate and the label ran over
both bevels, so the label is 20px now and clears them.
Proved by screenshot with `CS_TEST_QUIT=1` at 1280x720 (w49_quit_1280.png) and 1600x720 (w49_quit_1600.png);
the dialog is centred and the copy legible at both. Not proved: the X tap that raises it was exercised by the
hook, not by a click, and the LEAVE path was not run to the result screen.

## Dec 19, 23:02 - Home rail captions belong to their own buttons
Every caption on the left rail sat one button away from it: LOG was drawn 24px above the scroll, which put it
under the settings gear, MOVE under the scroll, and ATTACK under the campaign tent - so the gear read as LOG and
the tent as ATTACK. LOG, MOVE and ATTACK now caption inside their own plates like SHOP, RESEARCH, BUILD and
UPGRADE on the right rail, with the icons raised to make room; CAMPAIGN drops to 10px because "CAMPAIGN" at 12px
ran onto both bevels. Shots: w54_home_1280x720.png, w54_home_1600x720.png, crops z_rail1280.png, z_rail1600b.png.

## Dec 19, 23:02 - The pennant balance on Home is the same pennant as everywhere else
Top centre carried an unlabelled red triangle and a pink count wedged against the peace treaty block, so the
number read as part of that treaty. It is now the shop's and campaign's light-blue pennant with a "Pennants"
caption, and the count is the same light blue those screens use. Shots: crop z_pennant3.png from
w54_home_1600x720.png.

## Dec 19, 23:02 - "Heroes Selected" is centred
The hero page drew the label at a fixed x=500 and the count at x=700, so at 1280 the line sat 75px right of the
scroll's centre. It is one centred string now. Shot: crop z_herosel1280.png from w52_hero_1280x720.png.

## Dec 19, 23:26 - The UPGRADE button's label fits its plate
"UPGRADE" was drawn at 20px on a 92x30 plate and ran over both bevels. It is 16px on the same plate now, sitting
at `btn.y + 9`, and clears the bevel on both sides. Shots: crop z_upgbtn2.png from w56_upgrade_1600.png.

## Dec 19, 23:26 - The Shop's pennant purse matches its gold purse
The Hall of Heroes' pennant balance was a bare icon and number floating above the TRAIN buttons, in a different
shape from the gold purse in the same header. It is now a chip stacked under the gold one - same 246x52 plate,
same 0.72 alpha, icon then label then count - so the two balances read as a pair. The gold chip's alpha was raised
from 0.55 to 0.72 so both chips are the same shade of dark. Shots: w57_shop_1280.png and w58_shop_1600x720.png,
crop z_shopchips3.png.

## Dec 19, 23:26 - The Shop's stock strip sits inside the panel
The "You have Food / Wood / Stone" strip was drawn at y=690 on a 22px band, but the list panel's bottom edge is
682 - so the strip hung 30px below the panel and read as a detached bar floating on the grass. It is inside the
panel now (y=644, 26px band), above the bottom bevel. Shots: w58_shop_1280x720.png, crop z_shopfoot_1280.png.

## Dec 19, 23:26 - The Army Camp says how much room a unit takes
The housing column printed a leading plus ("+1", "+2"), which read as a bonus rather than a cost. It reads
"1 space" / "2 spaces" now. Shot: w56_army_1600.png, crop z_armyspace1600b.png.

## Dec 19, 23:29 - The Settings minus buttons carry a real minus
The volume buttons drew "-" and "+" as 30px text, but the hyphen glyph is short and sits low, so the minus read
as a small dash floating under the plus. The minus is a drawn bar now (18x4, centred in the button) and the two
buttons match. Shots: w60_settings_1280.png and w60_settings_1600.png, crops z_setminus1280.png, z_setminus.png.

## Dec 19, 23:31 - The Campaign's footer line sits inside the panel
"Clear a level to unlock the next one. A first clear pays 3 pennants." was drawn on a 22px strip at y=656, but
the list panel ends at 650 - so the strip hung under the panel with the grass showing between the two. It is
inside the panel now (y=619, 24px), just under the tenth row. Same defect as the Shop's stock strip, fixed the
same way. Shots: w61_campaign_1280x720.png, w61_campaign_1600x720.png, crops z_campfoot_1280.png, z_campfoot_1600.png.

## Dec 19, 23:32 - The University's footer line sits inside the panel
"Each level adds +5% to the listed effect..." was drawn 14px below the list box, on a strip that floated on the
grass. The panel now carries 34px under the last row and the line sits inside it. Shots: w62_research_1280x720.png,
w62_research_1600x720.png, crops z_resfoot_1280.png, z_resfoot_1600.png.

## 2026-12-20 00:00 IST - wide-screen sweep continued: hero count, log badge, two dev hooks
- Hero select: "Heroes Selected: n/1" moved from y=82 (half behind the scroll roll, its descenders crossed the roll's bottom edge) to y=57 inside the roll band. Clear of the title above and the civ labels below at 1280x720 and 1600x720.
- Battle log: the opponent marker was a flat green square with a white disc, which reads as a missing image. Now a framed tile (dark border, green vertical gradient, top light line, shadowed white disc). Legible at both sizes.
- Dev hooks added: CS_TEST_SELECT=n opens the home building panel for a given cell index; CS_TEST_RESULT=1 forces the battle result panel. Screenshots only, no gameplay effect.
- Verified this run: home building panel (Wall L8, upgrade row) centred at 1280x720 and 1600x720; objectives screen at 1280 (all 30 rows, gold counter, "15 / 30 complete"); hero select at both sizes; log row at both sizes.
- Published batch: asset 907196371, sha cc676347 (13,439,074 bytes), built from c04ad3e, signed with the release cert, download-back sha256 matches.

## 2026-12-20 00:10 IST - log badge shows the hero portrait; army queue panel gets a footer
- Battle log: the opponent marker is now the raider's own hero portrait in a small metal frame (drawn from ui/heroes_packed.png using the entry's hero index), replacing the flat green tile. A filled rectangle of any colour read as a missing texture; a face does not. Checked at 1:1 at 1280x720 and at 1600x720.
- Army Camp: the training panel's "Army space used / capacity" bar is drawn as a footer in the busy state too (it was idle-only), so a running queue no longer leaves the lower half of the panel blank. The bar turns red when the army is over capacity, matching the OVER bar at the top of the screen.
- Published batch: asset 907215416, sha 3f5e48cc (13,439,074 bytes), built from 7acdca4, release cert verified, download-back sha256 matches.

## 2026-12-20 00:30 IST - result clock, toast placement, three dev hooks
- Battle result: the "Battle ends in: 4m 40s" clock is no longer drawn once the result panel is up. It used to show a stranded label with the time hidden behind the panel.
- Home: the toast line moved from the top strip (y=158) to mid-field (y=500). A long line such as the move-mode hint ran across the resource bars on the right; over the field it is clear of the HUD, and the raid card still draws over it.
- Dev hooks: CS_TEST_LOGTAB=1 opens the Attack Log tab, CS_TEST_MOVE=1 opens move mode with its hint, CS_TEST_RESULT=win forces a 3-star victory panel. Screenshots only.
- Swept with no defect found this round: Attack Log tab at 1280x720 and 1600x720 (three real entries, scrolling hint, replay buttons), the leave-battle dialog at 1600x720, the victory result panel at 1600x720, move mode at 1600x720.

## 2026-12-20 01:05 IST - the raid report card no longer sits over a garbage HUD
- Real defect found by adding a `CS_TEST_RAID=1` hook (and `=held`) that opens the report card with a fixed
  result, so the screen could finally be photographed: a raid resolves inside `OnEnter` (`MaybeRaid`), which
  sets `raidOpen_` before the first `Update` ever runs, and `Update` returns early for as long as the card is
  up. Every HUD rect (the left and right rails, the NEXT strip, the back and settings buttons) is assigned
  inside `Update`, so with the card open they were still zero: the whole HUD drew piled into the top-left
  corner, ATTACK and CAMPAIGN captions clipped at the screen edge, the NEXT strip over the player's name,
  and the village drawn before the camera had ever been clamped. The rects now live in `LayoutHud()`, called
  from `OnEnter` as well as `Update`.
- Raid card text: a store the raiders never reached is left out instead of printing "Stone -0", and one
  wrecked building reads "1 building wrecked - tap it to repair" instead of "1 buildings".
- Verified: card at 1280x720 and 1600x720, both the raided and the held variant, with the full HUD laid out
  behind it. Shots: w86_raid_fixed_1280x720.png, w87_raidheld_fixed_1600x720.png, w88_raidheld_1600x720.png.
- Dev hooks added this round: CS_TEST_RAID=1 (raided card), CS_TEST_RAID=held (held card). Screenshots only.
- Published batch: asset 907418687, sha e877b2b0 (13,443,170 bytes), built from 581335c, release cert
  99e63b9c verified, download-back sha256 matches. The Windows zip on the same release is rebuilt by GitHub
  Actions on every push (run for 581335c succeeded), so the Windows download carries the same fixes.

## 2026-12-20 01:30 IST - the running study gets a progress bar; two states photographed for the first time
- University: the line being studied now carries a thin progress bar along the bottom of its row. Before, the
  only sign was its button reading "Finish Ng", so a player had to read every row to find the running study.
  Same treatment as a building under construction and the Army Camp's training queue. Verified at 1600x720
  with a study just started (w94_research_bar_1600x720.png).
- Photographed for the first time, both clean: the wrecked-building info panel ("Guard House / Level 4 /
  Repair 120 food 80 wood 40 stone", w90_damaged_1280x720.png and w90_damaged_1600x720.png), and the
  University with gold to spend, which also confirms the enabled green buttons against the greyed ones
  (w92_research_running_1600x720.png, w93_research_running_1600x720.png).
- Dev hook added: CS_TEST_DAMAGE=1 wrecks one building and opens its panel, so the repair state can be
  photographed without waiting for a raid. Screenshots only; the save is restored after the shot.

## 2026-12-20 01:32 IST - gold is a yellow diamond in the battle log too
- Defense Log rows drew the fourth loot chip (gold) as a purple slab, while gold is a yellow diamond in the
  shop, the University header, the home HUD and every cost line. It read as a mystery currency. Now a yellow
  diamond with a gold bar, the same as everywhere else. Verified at 1600x720 (w97_logdef_gold_1600x720.png,
  crop z_logrow_gold.png).
- Photographed with no defect found: the Defense Log at 1600x720 with a real raid row (held, 40%, three grey
  stars, the raider's army, loot chips, Revenge and Watch buttons, w95_logdef_1600x720.png). Revenge is wired
  to roll an opponent and open hero select.

## Loading screen: bigger mark
The spinning-sword ring was drawn at its original size (about 88px radius) with "Loading..." 180px below it, so
the screen read as a speck above a line of text. The whole sword is scaled 1.7x through its local point
transform and the ring centre moved from y=330 to y=300, text from 512 to 500. Verified at 1600x720
(w99_loading_1600x720.png).

## Published batch (b58588e, asset 907589459)
Replaced the APK on the `windows-latest` release with a build from `b58588e` (13,447,266 bytes, sha256
`74ad2862...88dec4b9`, release cert 99e63b9c). Download-back from the public URL hashes identically and
`apksigner verify` shows the same certificate. In it: the battle-log gold diamond, the University study
progress bar, and the bigger loading-screen sword ring. This build has not been installed anywhere; the last
emulator launch proof is at commit 3fc9484, and every changed path here is draw code exercised on the desktop
renderer at 1280x720 and 1600x720.

## Result panel: no "+0" loot, and a five-figure haul fits
The victory/defeat panel printed three resource chips and a gold line even when the fight took nothing, so a
0% defeat read "+0 +0 +0 +0 gold". It now prints only the resources that came home, one line "No loot taken"
when nothing did, and the gold line only when there is gold. The chips were also on fixed slots
(px+90, +260, +430 in a 520-wide panel), so "+54,805" ran past the panel's right edge; they are now laid out
from their measured widths and centred, at 24px with a 20px fallback if the row would overflow. Verified at
1600x720 (w105_win_1600x720.png, crop z_lootrow_win2.png) and 1280x720 (w105_win_1280x720.png), and the
nothing-taken case at 1600x720 (w101_1_1600x720.png). The CS_TEST_RESULT=win hook now fills the loot the way
a real 100% win does, because the HUD only refreshes those numbers while the fight is live.

## A trained hero could never be deployed
Hall of Heroes training writes only `herolvl`; nothing ever set the King's or Sultan's army count, and the
battle bar decides "HERO" vs "NONE" from that count. So a player could spend 3 pennants, watch the hero reach
level 1, and still find the slot reading NONE with the ability unreachable. The battle now derives ownership
from `herolvl`: a trained hero is a hero you own, one unit, which also repairs saves made before this fix.
Verified at 1600x720 and 1280x720 with `herolvl 2 1` in the save: both slots read HERO with lit portraits
(w108_battle_hero_1600x720.png, crop z_heroslots.png) where they read NONE before.

## Army Camp: the hero rows tell the truth
The list sold the King (150F/100W/80S) and the Sultan (200F/120W/100S) for resources as well as levelling them
with pennants at the Hall of Heroes, and it showed "King x 0" for a hero the player had already paid for - which
contradicted the battle bar. The two rows now read "x 1 - Level 2 / 5" (or "not recruited"), "pennants", their
army space, and "TRAIN IN SHOP" instead of a TRAIN button; the button is no longer a hotspot, so a tap cannot
queue them for food. Verified at 1600x720 and 1280x720 (w114_army_1600x720.png, crop z_army_heroes3.png) with
`herolvl 2 0` in the save. The test save had picked up a queued Archer from an earlier CS_TEST_TRAIN run; it is
cleared.

## Published batch (066acca, asset 907622057)
Replaced the APK on the `windows-latest` release with a build from `066acca` (13,455,458 bytes, sha256
`48b63ba7...40f3c70`, release cert 99e63b9c). Download-back hashes identically and `apksigner verify` shows the
same certificate. In it: the deployable-hero fix, the result panel's loot rows, and the Army Camp hero rows.
Still not installed anywhere; the changed paths are draw code plus the hero-ownership derivation, all exercised
on the desktop renderer at 1280x720 and 1600x720.

## Attack Log: "Replay" was not a replay
The Attack Log's button said Replay, but tapping it dropped the player straight into a live battle against a
freshly rolled opponent - not a re-run of the fight in the row. It now says "Fight again" (17px, it fits the
108px plate) and goes to hero select like every other battle, so nothing starts from one tap on a log row. The
defence row is untouched: "Revenge" still rolls the raider, "Watch" still replays the real fight. Verified at
1600x720 and 1280x720 (w116_logattack_1600x720.png, crop z_fightagain.png; the defence tab re-checked in
w117_logdef_1600x720.png, crop z_revenge.png).

## Dec 20, 3:05am - building panel: a requirement is not a button
The panel on the map drew the same green button in three different situations: a real upgrade, an upgrade
you cannot buy yet, and nothing left to buy. Only the first is an action, so the other two now read as
status plates.
- Max level: the plate is grey and says "Max", with no cost line and no hover/press state. Before, it was a
  live green "Upgrade" that only raised "Already at max level", plus a duplicate "Max level" line under the
  name. (w125_maxlevel_1600x720.png, crop z_panel_max.png - Guard House at level 10.)
- Age gate: same grey plate, labelled "Age 5" at 20px so it fits the 124px plate, and the hotspot is off
  (`upgradeHot_` also checks the age requirement), so a tap does nothing instead of toasting. This matches
  the Upgrade list screen, which already draws "AGE N" for a gated building. (w127_gate_1600x720.png and
  w133_gate1280.png, crop z_w127_gate.png / z_w133_gate1280.png - Guard House level 4, Age 4.)
- Cost line: a resource the upgrade does not use is no longer printed as a "0". The Guard House line was
  "0 / 0 / 14,500" and is now the stone icon and 14,500 alone, the same rule the Army Camp's cost string and
  the Build list already follow. Repair costs (all three non-zero) are untouched.
- No regression on the normal path: a level-4 Wall still shows the green "Upgrade" at 24px with all three
  costs (w132_sel1_1600x720.png, crop z_w132_sel1.png), and the damaged Archer Tower still shows green
  "Repair" with its three costs (w128_keep_1600x720.png).
Checked at 1600x720 and 1280x720; the save was restored from /tmp/castle.sav.bakM after every shot.

## Dec 20, 3:10am - published, and the APK was run
Published 6413a95 as asset 907805988 (sha e476b525, 13,455,458 bytes, release-key cert 99e63b9c), downloaded
back and re-hashed, and the Windows zip on the same release rebuilt from the same commit (8,795,358 bytes).
This time the APK was actually booted, not just signed: the x86_64 build of 6413a95 installed on the API 24
emulator, launched to the title screen, PLAY opened the village with its HUD intact, and tapping the Keep
opened its panel with a live green "Upgrade" and its 100/100/50 cost line (emu_6413a95_a.png,
emu_6413a95_home.png, emu_6413a95_panel.png). The arm64 APK that is published is the same source, but it
still has not run on a real phone - no arm64 device here.

## Dec 20, 3:50am - three layout defects, and the first look at the phone's Settings screen
Swept the screens that had no shot from this week at 1600x720 (University, Objectives, Campaign, Shop, Build,
Settings, Army Camp with a live training queue, hero select with a max-level hero, a battle with the hero
bar) and found three real ones.
- Settings (desktop): the WINDOW row was off the grid the two volume rows use - label indented 20px, button
  at x=560 instead of the control column, row at y=430 instead of 450. Now label 360, button 500..914, row
  450, and the F11 hint moved to 530 to keep its gap. (w140_settings_1600.png, w141_settings_1280.png.)
- Settings (Android): EXPORT SAVE / IMPORT SAVE were the only unlabelled controls on the screen and sat at
  y=430 above the row grid. They now carry a SAVE label and sit at 500..914 on row 450. First time this
  branch has been photographed at all (it is `#ifdef __ANDROID__`, so the desktop harness cannot show it):
  emu_settings.png shows the two mystery buttons, emu_export_tap.png proves EXPORT SAVE works (it wrote
  castle-siege-20261220-0339.sav and reported the path).
- Shop: a maxed hero drew "Level 5 / 5", a green "MAX" in the price column and a grey "MAXED" plate. The
  green MAX is gone (w148_shop_max.png, crop z_shop_max.png); the plate carries the state, the same rule the
  building panel follows.
Checked and NOT defects: the University greys every RESEARCH button it cannot afford (gold 95 against costs
of 150+); the Army Camp greys TRAIN when the camp is full; the Campaign list only locks levels whose
predecessor is unplayed and still offers a cleared level for a replay; the battle loss line already fits
itself with "+N more".

Checked on the API 24 emulator after the fix: the phone Settings row now reads SAVE | EXPORT SAVE | IMPORT SAVE,
aligned with MUSIC and SOUND (emu_settings_save_label.png). The first attempt used "SAVE FILE", which at 26px
ran into the EXPORT SAVE button (emu_settings.png shows the collision); "SAVE" is inside the same gap the
WINDOW row uses.

Found a real one on a wide window: the mouse-edge camera only pushed inside the 1280-wide design column.
On a canvas wider than 16:9 the design space runs past 0..1280 by uiShift on each side, and the pan zones
were hard-coded to 112..1152 (home) and 268..1014 (battle), so the strip of open field outside that column
was inert - with the window maximised the view stopped panning while the cursor was still over the village.
Proof at 1920x720 with the cursor parked at the far right pixel: before the fix the frame was the centre
frame (12,432 px changed, all animation); after it the view had moved (665,437 px changed). The battle's
deploy test had the same shape - ValidDeploy rejected anything outside 8..1272 - and its corner-panel test
swallowed the extra strip (x<262 / x>1018 with no upper bound). All three now measure from the window's own
edges in design space. CS_TEST_CURSOR="px,py" was added to the harness to park the mouse for these shots.

Move mode on a real touch screen, checked on the API 24 emulator (x86_64 build of 4920a7e): tapped MOVE, dragged
the left round tower from (275,375) to (470,300) with one finger, tapped DONE, force-stopped and relaunched the
app - the tower was still in its new place and the old spot was empty (emu_d_move.png -> emu_e_dragged.png ->
emu_h_after_restart.png). The village and the HUD did not shift, so the drag picked up the building instead of
panning the camera, and the drop wrote the layout to the save.
Emulator recipe that works on this box (no KVM): ANDROID_I_WANT_MY_TCG=yes ... emulator -avd siege -no-audio
-no-snapshot -no-window -gpu swiftshader_indirect -no-boot-anim -accel off. The env var alone is not enough and
-accel off alone is refused; both together are what starts the software CPU.

Battle on a touch screen, same emulator run: home ATTACK opens hero select (Battle! at the foot), and in the
battle a tap on the field deploys the selected squad - Infantry went 9 -> 0 and the men appeared outside the
wall, then Cavalry went 12 -> 6 for its squad of six, the loot counters dropped and the hint changed to "Tap a
wall or building to send your next squad at it" (emu_j_battle.png -> emu_l_deploy2.png). Troop slots take the
tap that selects them. So the whole touch path in battle works; nothing to fix here.

Also checked on the emulator: pressing HOME and reopening the app comes back to the home village fully drawn,
not to the title screen and not to a black frame (emu_m_before_home.png -> emu_o_resumed.png). Flipping the
phone 180 degrees could not be tested here - this headless emulator keeps its display at 1280x720 for every
user_rotation value and for `adb emu rotate`, so the surface never actually re-orients. Still open.

Added a dev hook for the pinch levels nobody could photograph: CS_TEST_ZOOM=<0.85..1.75> sets the village zoom
before the first frame. Shot at 1600x720 with the camera pushed to the right edge, both extremes hold up - the
village fills the screen, the HUD is untouched, and no bare background shows past the map (w8_zoomout_1600.png,
w11_zoomin_corner.png).

Shop on touch, same emulator run: tapped BUY on the Food Crate and the gold went 602 -> 502 while the food
line went 164,202 -> 169,202, and the Merchant's Cart row greyed itself out the moment 600 gold was no longer
affordable (emu_s_shop.png -> emu_t_buy.png). The purchase path and the live affordability state both work.

Proved the battle-strip deploy fix with a real click instead of reading the code: added CS_TEST_CLICK="px,py"
(press on frame 40, release on frame 46) and clicked canvas (1620,300) on a 1920-wide battle, which is design
x 1300 - past the old kCanvasW-8 = 1272 limit. With the old bound the frame stayed at 0% damage, the hint still
read "Tap outside the walls to deploy your troops" and Infantry stayed at x41; with the fix the same click
deployed a squad (Infantry x41 -> x32, 2% damage, troops on the field) - w16_battle_click_oldbound.png vs
w15_battle_click_strip.png.

Added CS_TEST_CLICKS="f:px,py|f:px,py|..." so a whole flow can be driven by real clicks on the desktop harness
(press on frame f, release on f+6). First flow run at 1280x720: click BUILD on the home rail, click the Mill
row's BUILD button, click the back arrow, click an open tile - the save ends with `built 0 0 0 0 0 ...` (the
queue was consumed), one more `building` line than it started with, and 125 food spent. So buy-in-Build ->
place-on-Home works end to end. Give the clicks ~120 frames apart; 40 frames is too tight and the purchase is
dropped.

The Keep's upgrade plate quoted one price and charged another. Selecting the Keep showed "Cost 100 / 100 / 50"
because the panel asked BuildingUpgradeCost(-1, level) - the generic row of the building table - while
DoUpgrade() takes the Keep's own wood-only path (KeepUpgradeCostWood). At level 1 that is 400 wood and no food
or stone, so the plate under-quoted wood by 4x and invented two resources the upgrade never touches. The plate
now uses the same branch as the Upgrade screen (and as DoUpgrade): wood only, 400 at level 1. Photographed at
1280x720 after repairing the fixture's Keep (the raid test had left it damaged, which swaps the plate for
Repair): the panel reads "Cost 400" with the wood icon and nothing else - w32_keep_upgrade_cost.png.

Live resize: the window was resized mid-run for the first time (new harness hook CS_TEST_RESIZE="WxH:frame",
which calls SDL_SetWindowSize so the real SDL_WINDOWEVENT_SIZE_CHANGED -> OnResize path runs). 1280x720 ->
1600x900 at frame 60: the HUD re-centres, both rails sit on the new edges, the resource bars stay in the
top-right corner and the village fills the extra field (r1_resize_1600x900.png). 1280x720 -> 900x600: the
canvas letterboxes and the whole screen scales down with nothing clipped (r3_resize_900x600.png). So F11 and
a dragged window edge re-lay-out correctly; the keystroke itself was not injected, the resize it triggers was.

The first 900x600 shot looked like a bug - the name plate and the food bar were cut off the top and a black
bar sat at the bottom. It was the capture, not the game: CaptureFramebufferPpm read glReadPixels from (0,0)
but asked for the canvas viewport's width and height, so on a letterboxed window it cropped the wrong region.
It now reads from the viewport origin, and the same window photographs complete. Any earlier shot taken on a
non-16:9 window is worth re-taking if its layout mattered.

Wide-window taps, second pass: on the home screen the right rail is reached by a real click at the window edge
(BUILD opened the Build screen at 1600x900, wa_build_click_1600x900.png; the same click height at 1600x720
opened Upgrade, wb_shop_click_1600x720.png), so the rail hit rects follow uiShift and are not left behind in
the old 1280 column. The Build and Upgrade screens at both sizes fill the window with no bare strip.

A 4:3 window (1024x768) letterboxes and keeps the whole HUD: name plate, both resource rows, both rails and the
NEXT strip all fit (r4_home_1024x768_fixed.png). The earlier 1024x768 shot (w153) was taken before the capture
fix and was cropped 96px too high, so anything read off it about 4:3 was reading the crop, not the layout.

The Shop could sell resources the village had no room for. Its own ceiling was 1,000,000 and Home clamps
resources to the storage cap when it loads, so a crate bought near the cap took the gold and the food, wood
or stone disappeared on the next Home visit - the comment on the old constant even claimed nothing was lost.
The caps now come from one place: HomeScene::RecomputeEconomy publishes resMax_ into Game().storageMax, and
the Shop greys out a crate that will not fit and says why, exactly as it already greyed out one you cannot
afford. Proved on the harness at 1280x720 with the fixture's real caps (food max 292,500): food 290,000 and
gold 500, click BUY on the Food Crate -> refused, gold still 500, food unchanged, the plate greyed and the
line reads "Storage full: 5,000 food won't fit" (u4_shop_storage_full.png); food 285,000, same click ->
gold 400 and food 290,270, so 290,000 fits and 295,000 does not (u2_shop_fits_realcap.png).

Battle loot had the same cap bug in the other direction: the bank clamped to a hard-coded 150,000 / 150,000 /
67,500, which is only right for a castle with no Storehouses. It now clamps to Game().storageMax, so a haul
is no longer cut off at the base numbers on a castle that can hold 292,500.

The result panel quoted the haul, not what reached the storages. With the bank now clamped to the player's
real caps, a nearly full castle would read "+30,239 food" and its stores would move by 2,225. Finish() now
clamps the loot to the room the storages have before it is logged or shown, so the panel and the Battle Log
carry the banked amount, and a line under the chips says "Storage full - the rest was left behind". Gold is
clamped the same way against its 1,000,000 ceiling.

The CS_TEST_RESULT hook now calls Finish() instead of faking the panel, so a harness run exercises the real
end-of-fight path - loot, Battle Log, the bank and the clamp - rather than only the layout. Driven from home
with real clicks (ATTACK at 78,650, then BATTLE at 640,655 on the hero screen), all buildings dead:
- food 200,000 at the start of the fight, 100% win -> stores 230,510 and the panel reads +30,239 food. Under
  the old fixed 150,000 clamp the same win would have left the player at 150,000 - 50,000 food destroyed by
  winning a raid (v1_result_loot_room.png).
- food 290,000 (room 2,500) -> panel reads +2,225 food, +181,500 wood, +82,500 stone, +231 gold, with the
  "Storage full" line; stores end at 292,499 food, 344,805 wood, 156,828 stone, gold 731 - every number the
  panel printed, and no more (v2_result_loot_capped.png).

Build and research timers stopped the moment the window was shut. They were advanced only by the frame
update, so an upgrade you left running came back exactly where you left it, and one you started and then
browsed the Shop through did not move either. The save now carries the time it was written (`saved <epoch>`)
and HomeScene catches the timers up on entry: construction and University research are advanced by the time
the game spent closed, capped at seven days, and the peace treaty counts down the same way. A save written
before the field existed has saved_at = 0 and gets no catch-up rather than a guessed one, and a clock that
jumped backwards gets none either.

Proved on the harness by writing the save directly (Keep, level 1, 30,000 game seconds left):
- saved 200 seconds before launch -> on entry the Keep finished its upgrade, level 2 and 0 seconds left.
  200 real seconds at kTimeScale 144 is 28,800 game seconds, plus the run itself, so it completed
  (x1_offline_gap.png).
- the same save with `saved` set at launch -> 30,000 fell only to 27,710, the 16 seconds the game actually
  ran, so there is no catch-up without a gap (x2_offline_nogap.png).
A shorter run of the same test (600 game seconds left, 120 second gap) also completed, level 1 -> 2.

Troops only trained while the Army screen was open - the queue was ticked in ArmyScene::Update and nowhere
else, so queueing ten troops and going back to the village, or to a battle, left the queue frozen until you
opened that screen again, and closing the game froze it too. The village now carries the queue as well
(HomeScene::TickTraining, real seconds like the Army screen): it advances every frame, adds a finished troop
to the army and writes the queue back at once, and the ten-second autosave now persists the queue and army
counts instead of leaving them to the Army screen.

Proved on the harness by writing the queue into the save directly (one Infantry, the fixture's army[0] = 41):
- 5 seconds left on the troop, save written 60 seconds before launch -> on entry army[0] 41 -> 42 and the
  queue emptied, so the closed time was trained through.
- 60 seconds left, save written at launch -> army unchanged and the queue still held one troop, so there is
  no catch-up without a gap.
- the same 60-second troop with the autosave running -> `trainingentry 0 44.100 60.000` after a 16 second
  run, so the queue now advances while the village screen is the one on screen.

The peace treaty was left out of the closed-time catch-up. The last batch said the treaty counted down the
same way as build and research time; it did not - it was ticked in Update only, so it froze while the game was
shut. It is now advanced by the same elapsed gap on entry. Proved by writing peace 1000 into the save: with
`saved` 60 seconds before launch the treaty came back at 924.1 seconds (60 second gap plus the 16 second run),
and with `saved` at launch at 984.1 (the run alone).

Resources stopped while the game was closed: farms, mills and quarries were only advanced by the village
frame update, so coming back after a night out found the same numbers. The closed-time catch-up now grants
production for the elapsed gap as well, up to the storage caps, so the storages are full when he returns and
never over.

Proved by writing resources 100000 / 100000 / 50000 into the save:
- `saved` 300 seconds before launch -> food 126,913, wood 111,117, stone 55,813 on return.
- the same save with `saved` at launch -> food 101,359, wood 100,560, stone 50,295, which is the ~16 second
  run alone at the village's ~85 food a second. The 300 second gap accounts for the rest.
A missing save still starts a fresh village cleanly (no `saved` line, resources 43,815 / 46,745 / 17,033 after
the run, no error in the log).

The new save and timer code was run on Android, not only on the desktop harness. The x86_64 build of the same
source (857a02d) installed on the API 24 emulator and launched: the village loaded, and a force-stop and
relaunch 47 seconds later came back with food 164,657 -> 168,711, wood 162,684 -> 164,363 and the peace treaty
47 seconds shorter, so the closed-time catch-up runs on Android too (emu_p_newbuild_home.png,
emu_q_relaunch.png).

The first launch of that session showed "Save was damaged - restored from the last backup". That was the
emulator's own save, left half-written by an earlier session that was killed with the process still running -
the backup recovery did its job, and the next launch was clean with the state intact (gold 602, the resources
above, the same village). Nothing in the new code touches the save's atomicity: it is still written to
castle.sav.tmp and renamed. Worth knowing that a hard kill can still cost one autosave interval, which the
backup covers.

Regression pass over the screens the save changes touch, all by real clicks on the desktop harness:
- Shop, Hall of Heroes: TRAIN on the King with 50 pennants -> pennants 47 and herolvl 0 -> 1; with the King
  already at level 5 the same tap charges nothing (pennants stay 50, level stays 5).
- University: RESEARCH on Sharpened Blades with 500 gold -> gold 350 and `researchtimer 0 2575.242 3600.000`,
  so the study started and ticked. With 95 gold the button is grey and nothing is charged.
- Army Camp: TRAIN on Infantry with the army under capacity -> `training 1` / `trainingentry 0 30.000 30.000`
  and 10 food spent. With the fixture's over-capacity army (89 units against a 50 camp) the same tap is
  refused, which is the intended rule.
- Battle Log: opens on the Defense Log with the raid card intact after a battle was fought and recorded.

The raid card over-reported the garrison's losses: the simulation fights the garrison it is handed, so a
castle holding 41 infantry was told "Garrison losses: 50 infantry" while the save lost all 41. SimulateRaid now
clamps the reported loss to the infantry actually in the save, so the card, the Defense Log entry and the army
line agree.

Proved by forcing a real raid (peace 0, raids 0, resources 100,000 / 100,000 / 50,000, army 41 infantry):
- before the fix the card read "Garrison losses: 50 infantry" and the save went to army 0.
- after the fix the same raid reads "Garrison losses: 41 infantry" (rd3_raid_card_clamped.png) and the army
  still ends at 0, so the number and the outcome now match.
The rest of that card checked out against the save: "Food -35000 / Wood -35000 / Stone -17500" matched
100,000 -> 65,000 exactly, and "17 buildings wrecked" matched the 17 damaged building lines.

Wide-window hit tests with a real uiShift, not just a 16:9 canvas. At 2400x1080 the canvas is 1920 wide and
uiShift is 320, so the right rail is drawn well in from the design column - the case the earlier 1600x900 test
did not cover, because there the canvas is still exactly 1280 wide and uiShift is 0. Clicking where the buttons
are actually drawn opened the right screens: SHOP at window (2070,700) -> the Shop (ww1_shop_click_2400.png) and
BUILD at (2070,980) -> Build (ww2_build_click_2400.png). So OnMouse's uiShift subtraction and the scenes' hit
rects agree at a phone-wide aspect.

Delivery integrity of the two downloads on the release link, checked against the published files themselves:
- Windows zip (asset 909495880, 8,800,936 bytes): 31 files - CastleSiege.exe, README.txt and 29 assets. The exe
  is PE32+ x64 and imports only Windows system DLLs (KERNEL32, USER32, GDI32, WINMM, IMM32, ole32, OLEAUT32,
  VERSION, ADVAPI32, SETUPAPI, SHELL32) - no SDL2.dll and no MSVCP140/VCRUNTIME140, so SDL2 and the C++ runtime
  are linked in and the zip runs on a clean Windows machine with nothing installed first. The README tells him
  to keep assets/ next to the exe and that the save lands in save\ beside it.
- APK (asset 909410021): lib/arm64-v8a only (libmain.so, libSDL2.so, libc++_shared.so), 29 assets, manifest and
  classes.dex, so it is an arm64-only package as intended and carries its assets.

A failed save was silent. Every write in the village ignored SaveGame's return value, so if the game could not
write its folder - unzipped into Program Files, a read-only drive, a full disk - the player kept playing and
lost the whole session on the next launch, with nothing on screen to say so. All four village writes now go
through one helper that keeps a red banner up while writes are failing: "Saving failed - move the game to a
folder it can write to, or the next launch loses this session", plus a one-off toast, rate-limited so it does
not repeat every autosave.

Proved by making the save folder read-only (chmod 500 save) and running the village for 26 seconds: the log
shows three "[save] write failed" lines and the banner is on screen (sv4_save_failed_banner.png); the save file
itself was not touched. With the folder writable the same run writes normally and no banner appears.

The save-failure banner was only drawn by the village. Every other screen that writes the save - Shop, Build,
Upgrade, Research, Army Camp, the battle result - still dropped the result, so a purchase or a training could
vanish with nothing on screen. The failure is now a flag set inside SaveGame itself (main save only, so an
export to a folder he picked is not treated as the game failing) and the app draws the banner from it after
whichever scene is on screen. Proved: with the save folder read-only, a training at the Army Camp that could
not be written shows the banner on the Army Camp screen (sb2_army_save_failed.png); the same run with the
folder writable shows no banner on the village (sb3_no_banner.png). The village keeps its one-off toast, which
names the same cause.

A save that could not be read was silent too. If the save file was there but unparseable and the .bak was no
good either, the game quietly started a new village and the next autosave wrote over the file - his castle
gone with nothing on screen. The damaged file is now kept as save/castle.sav.bad (so it can still be looked
at) and the village says so on entry: "Your save could not be read - kept as save/castle.sav.bad, new village
started". Proved with a garbage castle.sav and a garbage .bak: the log line is written, the .bad file holds
the original bytes, and the toast is on screen (un2_save_unreadable.png). A healthy save with a healthy .bak
creates no .bad and shows no toast.

The toast box also had no width limit, so that line ran off both edges and lost its first and last words
(un1_save_unreadable.png); a toast wider than the canvas now shrinks its font until it fits.

The published code was run on the Android emulator, not just on the desktop harness: an x86_64 build of 2144cec
installs, launches, passes the title and draws the village with the HUD and resource bars correct and no
"save" banner (the folder is writable), so the save-failure and unreadable-save changes do not disturb the
phone path. emu_banner_build_home.png. The arm64 libmain.so rebuilt from the same commit hashes identically to
the one in the published APK (18c4e227), so the APK on the release is the code that was exercised.

With all four builders busy, the panel's green Finish button refused: it said "No builders free" and the gold
price it quoted could not be paid, because the builder check ran before the finish-now branch. Finishing for
gold is the builder's work being bought out, so it does not need a free builder; the finish branch now runs
first. Proved with four buildings under construction and the panel open: before the fix the button toasts "No
builders free" and nothing changes (fb7_busy_finish_before.png); after it, the same run charges the 6 gold the
button quoted (95 -> 89), frees the builder (4/4 -> 3/4) and the wall goes Level 4 -> 5 with "Wall upgraded to
level 5" (fb8_busy_finish_after.png). CS_TEST_PANEL_DO=1 presses the selected building's panel button without
a mouse, which is how this was proved - the click harness is useless for a toast, because a software-rendered
frame takes ~140ms, so 50 frames is already 7 seconds of game time and the toast has expired.

Wider-than-16:9 sweep finished for the fixed-layout screens: at CS_WINDOW=2400x1080 the Build, Research,
Settings, Objectives, Campaign and Battle Log screens all draw inside the frame with no cut-off column and no
dead strip (w_build.png, w_research.png, w_settings.png, w2_goals.png, w2_campaign.png, w2_log.png). The battle
log's attacker avatar is still in place on the wide canvas, which is the one place a sprite is shifted by hand.
No change was needed, so nothing here was published on its own.

The save-failure banner was proved on the phone build, not only on the desktop harness: an x86_64 build of
7092335 installed on the emulator, played into the village, then the app's save folder was made read-only
(adb root; chmod 500 /data/data/org.instinct.castlesiege/files/save). The next autosave failed and the red
banner "Saving failed - move the game to a folder it can write to, or the next launch loses this session"
came up across the phone screen exactly as on the desktop (emu_save_banner_phone.png), with the touch HUD and
the immersive layout intact. The folder's permissions were put back and the arm64 build rebuilt from the same
commit hashes identically to the library inside the published APK (fa9193c3), so the APK on the release is
the code that was exercised.

Proved on the phone as well (writable save folder, damaged castle.sav and .bak): the file is moved aside as
castle.sav.bad and the message says so (emu_unreadable_phone_kept.png). Doing that on the emulator also turned
up a false statement: when the save folder itself cannot be written - which is how a save gets damaged in the
first place - the rename to .bad fails, yet the message still promised a kept copy that did not exist. The
message now depends on whether the file was really moved aside: "kept as save/castle.sav.bad" only when it was,
otherwise "Your save could not be read and could not be moved aside - a new village was started"
(uk2_notkept.png). The kept case is unchanged (uk1_kept.png, log line "kept as").

Stability soak: the village ran 100 seconds with a forced raid on entry (CS_TEST_RAID=1, CS_SHOT_HOLD=1) -
villagers, production, the raid card, the damage pass and the 10-second autosaves all ran, no crash, no assert,
and the save on disk was rewritten with its .bak (2423 bytes). The battle screens, Shop, Army, Research,
Settings, Objectives, Campaign and the Battle Log were all opened in this stretch without a crash either.

Two more usability checks with no change needed. A battle resized mid-fight from 1280x720 to 1920x1080 keeps
its HUD, troop bar, deploy hint and field correct (br1_battle_resize.png). A small window (900x600) still shows
the whole 1280x720 design, HUD and both rails included, just smaller (small1_900x600.png) - so shrinking the
window does not push the Shop/Build rail off screen. The campaign's LOCKED rows are also correct: a level with
stars is always open even when an earlier one has none (that is the documented save-written-mid-chain case).

A Windows trap worth a banner: double-clicking the .exe inside the zip (instead of extracting it) makes Windows
run the game out of %TEMP%\Temp1_<name>.zip\, and Windows deletes that later, taking save/ with it. Saving works
there, so the save-failure banner never fires and the player loses everything without a warning. The app now
checks its working directory at startup and, when it is the extracted-into-Temp shape (a Temp folder under
AppData, or a Temp path carrying a .zip name - not merely any folder called Temp, so a copy the player made in
C:\Temp is left alone), keeps an orange banner up on every screen: "This copy is running from inside the zip -
extract the folder first, or Windows will delete your village". Proved by running the same binary from
/tmp/zt/AppData/Local/Temp/Temp1_CastleSiege-windows-x64.zip/game (banner, tz1_zip_warning.png) and from the
repo (no banner, tz2_no_warning.png). The save-failure banner still takes precedence when both apply.

Delivery check after publishing 092aacf: the Windows zip was rebuilt by the Actions run for that commit and
downloaded back - it holds CastleSiege.exe (PE32+ x86-64, GUI), the assets folder and README.txt, and the exe
carries both the new window title "Castle Siege" and the inside-the-zip warning string, so the zip and the APK
are the same code. The zip's README already tells the player to unzip the folder first and run the exe.

Camera, re-checked on the phone aspect (CS_WINDOW=2400x1080) because that was his Dec 15 complaint: both the
battle and the village pan with the mouse in all four directions. Pixel-diffed pairs of frames, cursor parked at
each edge: battle left vs right mean channel difference 19.6 (cam_L/cam_R), battle top vs bottom 17-23
(cam_U/cam_D), village left vs right 50/32/39 (vcam_L/vcam_R), village top vs bottom 41/27/27
(vcam2_U/vcam2_D). One thing worth knowing for future checks: the push zones are narrow edge bands (the village
only pushes vertically between design y 100 and 592, with 70px of push at each end), so a cursor parked
mid-field does not move the view and looks like a dead camera; the first attempt at this measured zero
difference for exactly that reason.

The Upgrade screen advertised an upgrade it would refuse: a building already going up still had a live green
UPGRADE button and a price, and tapping it answered "Already under construction". The row now says what is
true - "Building - 11m 32s left" where the cost was, and a grey plate with the same countdown instead of the
button - so the list reads at a glance and nothing invites a tap that cannot work (up_before.png / up_after.png,
same save with four buildings under construction). Same family as the Finish button that refused while every
builder was busy.

The Build screen had the same problem one step further along: with all four builders already going, every
row still showed a live green BUILD with its price, and tapping it only answered "No builders free" - even
though the shop itself does not start a build, it queues one to place. Those rows now show a grey "BUSY 4/4"
plate; rows that are age-locked keep their "AGE n" and a placed-out row keeps "BUILT"
(bz_before.png / bz_after.png on the same save with four builders busy).

Published the Build BUSY 4/4 plate together with the Upgrade row fix (APK asset 910643633, sha256 8a67222b,
libmain 7ff8a1b5, built from 2a2ebe6). Also checked with no change needed: the village home screen at 3840x2160
and 2560x1080 ultrawide, the battle result card at 2560x1080, the Build plates at 1280x720 and the Upgrade rows
at 2400x1080.

Pinch zoom was the last caveat I could not test: the emulator here takes single taps only, so the release page
had to say "pinch is unverified". Added a harness hook that pushes two synthetic fingers through the same
OnPointer path the Android build uses for SDL_FINGER events, spreading 200px apart to 340px over 20 frames.
The village zooms to 1.7x with the HUD unchanged and the camera pulled toward the pinch midpoint
(pz0.png baseline / pz1.png after the gesture), so the gesture code and the pointer plumbing are both proved;
a real two-finger gesture on a physical phone still is not.

Found a real touch bug with the new pinch harness: letting go of a two-finger pinch was treated as a tap at the
first finger's position. Pinch to zoom with a thumb near the right rail and the game opened the Shop under your
finger (pzA.png: the same pinch gesture landing on the SHOP screen). The pinch path now sets the same
"that was a gesture, not a tap" flag a pan sets, so the release is swallowed (pzB.png: the same pinch, still on
the village, zoomed to 1.7x) and an ordinary tap on SHOP still opens the Shop (pzC.png).

Second touch bug, this one in the battle camera. The battlefield is pushed by where the pointer is, which is
right for a mouse: the mouse always sits somewhere. A finger does not - after a tap the last position stayed
put, so on a phone the battle view kept sliding to that edge on its own and stuck there. Once a touch has been
seen, the camera now only moves while something is actually down. Proved with a real touch pointer through
OnPointer (new CS_TEST_TOUCH harness): a one-frame tap at the very left edge leaves the view 62px further right
before the fix (bc2_before.png, camera pushed to the edge and parked) and where the finger left it after
(bc2_after.png), measured by a shift match between the two frames.

Third finger-treated-as-a-mouse case: the deploy preview follows the pointer, and on a phone the pointer is the
last tap, so the pulsing yellow ghost stayed parked on the field after the finger came off - it reads as a squad
that never moved. It now only draws while something is actually down (dq_before.png: ghost cluster at the tap
point with the squad already marching; dq_after.png: same frame, ghost gone, everything else identical).

Checked building movement with a finger rather than a mouse (new CS_TEST_TOUCHDRAG harness, real touch pointer
through OnPointer): in move mode a drag picks the piece up ("pick T at 0,7"), the target tile follows the finger
through the grid, an occupied tile is refused (ok=0) and the piece snaps back on release instead of landing
somewhere wrong (mv1.png). Nothing to change - this already worked; it is now proved on the touch path rather
than assumed.

Release page correction (no code change): two stale lines were still up. It told the reader to uninstall the old
app once because "this build was signed with a different key" - true on 2026-12-19, false since, and following it
wipes the village unless the save was exported. It now says every build since 2026-12-19 uses the same key and
installs over the last one, with the export-then-uninstall path only for a signature mismatch. The pinch bullet
also no longer says pinch "could not be injected on the emulator"; it points at the caveat that says what was
actually proved.

The APK had no version at all (versionCode empty), which makes "which build is on your phone?" unanswerable and
leaves the installer comparing nothing. The manifest now carries versionCode 20261221 and versionName
"0.9 2026-12-21", and the Settings screen shows that same string small at the bottom of the panel (sv1.png), so a
report can be pinned to a build. Build script fix: the package-injection sed matched the old manifest line
exactly and stopped working once the manifest changed - it now inserts package= into any <manifest> tag.
aapt confirms versionCode='20261221' versionName='0.9 2026-12-21' in the built APK.

2026-12-21, Windows first run
-----------------------------
The Windows exe in the zip is unsigned: its PE certificate directory is empty (checked from the published
zip, asset 914057816), and its import table lists only system DLLs (SDL2 is linked statically), so the folder
is self-contained - but SmartScreen will very likely show the blue "Windows protected your PC" wall on the
first run of a browser-downloaded copy. Nobody told him that, and a blue security box reads as "this download
is a virus". The zip's README.txt and the release page now say: More info -> Run anyway, why the box appears
(no code-signing certificate; free tooling only), and that the game makes no network connections.

2026-12-21, the peace treaty that survived its own expiry
---------------------------------------------------------
Found on the emulator: the home screen showed "YOUR CASTLE WAS RAIDED" with "Peace Treaty 8h 05m" ticking
behind the card. Cause: a raid can only fire once the treaty has run out, so peace_ is 0 when MaybeRaid runs;
ApplyRaid writes the file, then Build() reloads it and the file still held the treaty's last written number, so
the expired treaty came back to life - the card and the countdown disagreed, and the leftover treaty really did
protect the castle again (another 8 hours of peace after being raided).
Fix: MaybeRaid keeps the peace value it had when the raid fired and puts it back after Build(); SaveLayout()
then writes 0 to the file. Proved with a save carrying peace 3600 and a 2-hour-old saved stamp: before the fix
the same run showed "Peace Treaty 1h 00m 00s" over the raid card and wrote peace 3600 back (pr_before.png);
after it, "0h 00m 00s" and peace 0.000 in the file (pr_after.png).

2026-12-21, the phone's back button
-----------------------------------
On Android the back button did nothing at all: the activity stayed resumed and the screen did not change, so
the only way out of the game was the home gesture. Now back leaves the screen you are on - the title leaves the
game, the castle goes up to the title, every other screen goes up to the castle - and the battle asks the same
leave-the-fight question its close button asks, so a stray press cannot throw a fight away. IScene gained
OnBack()/IsTitleScreen(); main_sdl maps SDLK_AC_BACK. The first attempt was wrong in a way only the phone
showed: without a Home override, back on the castle re-entered Home and merely cleared the selected building,
which is exactly what a dead key looks like. Proved on the x86_64 emulator: home -> BACK -> title -> BACK ->
launcher (backkeys2.png), the app leaving cleanly. Version bumped to 0.9 2026-12-21b / versionCode 202612212
because two different builds went up on the same day and the string has to tell them apart.

2026-12-21, the result card that counted every troop sent as lost (pending publish)
------------------------------------------------------------------------------------
Found by playing a full battle on the emulator: hero select -> Battle! -> four squads deployed by tapping the
field -> fast-forward -> VICTORY, 3 stars, 100% destruction, loot banked exactly (+33,180 / +86,899 / +39,500
food/wood/stone, +110 gold). The card said "Lost: Infantry x36" and the Battle Log records the same, but the
save's army was still 41 - Finish() banks survivors (counts_ + units still standing), so nothing had been lost.
Cause: both the card and the log computed startCounts_ - counts_, which is the number DEPLOYED, not the number
killed. Fix: standingByType[] once in Finish(), killed(t) = startCounts_[t] - counts_[t] - standingByType[t],
lost_[] member filled from it, the card reads lost_[i], the log uses killed(), and the army write reuses
standingByType. Not published yet (a workspace rebuild took the Android toolchain and the push credential);
the fix is committed in the tree and needs one proof before it goes out.

2026-12-21, "Replay" on the result card pays the loot again (not changed - economy is his call)
----------------------------------------------------------------------------------------------
Measured on the desktop build with the same castle fought twice in one run (CS_TEST_LEVEL=1, four squads each
round, Replay tapped on the card at frame 200): after the first VICTORY the save held looted 21017 / 54805 /
25440 and 150 gold; after tapping Replay and winning again it held 42034 / 103743 / 50722 and 300 gold - exactly
double, with resources clamped at their caps (84664 food, 150000 wood, 67500 stone) and the army down 24 -> 22
(one infantry died in each round). So Replay calls InitBattle() - a fresh fight of the same castle - and Finish()
banks the full loot again; the Campaign screen's own REPLAY button reaches the same place.
That is a loot farm, not a crash: every cleared castle can be fought again for its whole haul. It is NOT fixed
here because the campaign economy was tuned to the curve and he told us to leave it alone; the options are (a)
hide Replay on a win and keep it only after a loss, (b) let Replay run the fight with no loot, or (c) leave it as
a deliberate farm. His call.

2026-12-21, IMPORT SAVE will take any file and replace the village (found by reading; patch written but NOT applied)
-------------------------------------------------------------------------------------------------------------------
Settings -> IMPORT SAVE opens the system picker with type "*/*" and MainActivity.onActivityResult copies whatever
comes back straight over save/castle.sav, then restarts. There is no check that the file is a save at all: pick a
photo, a PDF or a .sav from another game and the village is replaced by it. The damage is not silent - on the next
start LoadGame fails, SaveWasUnreadable() keeps the file as castle.sav.bad and the player gets the "your save could
not be read" toast plus a fresh village - but the old village is gone from the game's point of view unless he finds
the .bad file and knows to import it back.
The save format has a magic header line ("CastleSiegeSave ...", see Save.cpp), so the fix is a guard in
MainActivity.onActivityResult, after the copy into dst+".incoming" and before anything is deleted: read the first
64 bytes of the incoming file, and if they do not contain "castlesiege" (case-insensitive) delete the temp file,
Toast "That file is not a Castle Siege save", and return without touching the current save.
NOT APPLIED: this box lost the Android SDK/JDK in the rebuild, so a Java change could not be compiled or run here,
and an uncompiled change in the bundle would risk breaking the build for whoever pushes it. Apply and compile it
when the toolchain is back.

2026-12-21, the same fight, all three surfaces after the fix
------------------------------------------------------------
Re-ran the fixed build and photographed the Attack Log: the entry for the won castle shows the troop strip with
x1 on the infantry icon and x0 on the rest, matching the card ("Lost: Infantry x1") and the save (army 24 -> 23).
Before the fix the log would have said x24 for a fight where one died. Card, log and army now agree.

2026-12-21, the defeat case, same numbers
----------------------------------------
Castle 6, one squad deployed, clock run out (CS_TEST_LEVEL=6, CS_SIM_STEPS=60, one click): card reads DEFEAT,
0 stars, "Destruction: 0%", "No loot taken", "Lost: Infantry x9", and the save's army went 24 -> 15. One squad of
nine died, nine were reported, the other fifteen were never at risk. Win, loss and no-deploy all agree now.

## 2026-12-21 20:37 IST - arm64 APK 0.9 2026-12-21c built, signed and published

Toolchain rebuilt under /workspace/tc after the 18:00 box rebuild: JDK 17.0.21.1+2, NDK r27c,
build-tools 34.0.0 and platform-34 (sdkmanager is broken on this box, the zips are fetched directly).
The release keystore and its password were materialised from the vault into 0600 files; the build
script's defaults point at them.

The box has two cores and each shell call is capped at two minutes, and a cold CMake configure for
the Android build alone needs 70-120s. Fix: preseed SDL's HAVE_* cache variables for the libc and
math functions bionic really has (see /workspace/cfgflags.txt) and point FetchContent at a local SDL
checkout with FETCHCONTENT_SOURCE_DIR_SDL2. Configure then finishes in ~70s and is cached, and the
native compile resumes across calls.

APK: build-android-apk/CastleSiege.apk, 13,520,994 bytes, sha256 65dbe18deeae73a7bbf806f976dadcb3d2d94c540f2f0a996802f25948bf3ee9,
versionName "0.9 2026-12-21c", versionCode 202612213, cert SHA-256 99:E6:3B:9C:...:43:22 (the release key),
lib/arm64-v8a/{libmain.so,libSDL2.so}. Published as release asset 916417376 on release 480786188 and
verified by downloading it back (same size and sha256, version string read out of the downloaded file).

Contents beyond 21b: the IMPORT SAVE guard in MainActivity.java (copy to <save>.incoming, check the
first 64 bytes for "castlesiege", refuse with a Toast and delete the temp file otherwise) and the
battle-loss fix, which 21b's APK never had. Not proved: this APK running on real hardware.

## 2026-12-21 21:09 IST - watching a raid back wrecked the village; fixed and published as 0.9 2026-12-21d

Found on the desktop harness and proved with a stderr print plus the save file. The battle screen is
only ever a replay: MaybeRaid() applies a raid's real damage when it happens (a handful of buildings
scaled from the percent), and both entry points to the fight - the raid card's "Watch replay" and the
Defense Log's "Watch" - re-run the recorded fight. That re-run copied every building that fell in the
simulation into the LIVE village (HomeScene.cpp, the `if (battleOn_)` branch), so watching one replay
marked the whole castle damaged, walls and grass included, and the next save kept it.

Proof: instrumented run printed 55 lines ("cell 0 (T) fell in the replay -> marked damaged", then one
per cell). From a clean save (0 of 55 damaged) one replay followed by a save left 54 of 55 buildings
damaged. After removing the write, the same scenario leaves 0 of 55 and the replay still plays and
still shows the castle coming down (screenshot /downloads/replay_fixed.png).

APK 0.9 2026-12-21d: versionCode 202612214, 13,520,994 bytes,
sha256 87868788f6be480d6b0a5b6fea0bbd8205c93ccde91fd4e8cdddf315b80e3067, cert 99:E6:3B:9C:...:43:22,
release asset 916561156, verified by downloading it back. Not run on a phone.

Still unfixed and deliberately untouched: the Replay button on the ATTACK result card pays the loot a
second time (measured earlier: 21,017/54,805/25,440 + 150 gold doubled). That is an economy call.

## 2026-12-21 22:04 IST - import gate hardened (21e), camp capacity fixed (21f, 21g)

21e: the import guard was a header sniff. It now runs the game's own strict loader on the candidate
file (cs::SaveFileParses, reached from Android through the JNI call nativeSaveParses), and
SaveImport.install keeps the current village as castle.sav.bak until the new file has been parsed in
place, restoring it if anything fails. Proof and the still-unproven Android plumbing: docs/import-guard.md.

21f/21g: the army camp had a flat capacity of 50 while a played village carries 98 housing, so every
TRAIN button was dead behind a "Camp full" toast. Capacity now grows with the village. 21f shipped
with the capacity line hidden behind the bar; 21g is 21f with the header laid out properly and the
source line under Army space. Details: docs/army-capacity.md.

Also checked tonight with no fault found: the shop (one crate purchase charges exactly 100 gold and
grants 5,000), the Hall of Heroes (one pennant purchase takes exactly the listed pennants and raises
the hero level), save recovery (a torn save recovers from .bak, both files corrupt gives a fresh
village and keeps the bad file), the objectives screen and the defense log rendering.

## 21i - the battle HUD shows the real castle, not fixed numbers (23:20 IST)

Found while taking a raid through to the victory card. `DrawHud` in VillageScene.cpp had its own side of
the panel hard-coded: `ours0 = {12000, 8000, 3200}` filling to `oursMax = {20998, 13342, 6445}`, plus
badges reading 504 trophies / 19 gold and an enemy badge pair of 4,597 / 2,408. A castle actually holding
292,500 food and 601,778 wood therefore read "292,500 / Max: 20,998" - a full bar against a cap four
times too small - and then the victory card banked +115,499 wood on top of it.

- our three bars now start at the resources in save/castle.sav and cap at Game().storageMax (the
  Storehouse-derived caps Home already uses), read once when the battle starts
- our gold badge is the real gold, and the trophy badge shows the same 102 Home's HUD shows
- the enemy's stores, gold and trophies are captured at battle start instead of read live: Finish()
  clears Game().oppValid, so the result screen used to swap the beaten castle for the campaign castle's
  numbers (267,500-cap stores and 4,597 trophies) right after you wrecked it

Proved on the played save (292,500 / 601,778 / 296,091, 349 gold):
- mid-raid screenshot: bars read 292,500/292,500, 606,608/667,500, 298,630/367,500, badges 102 and 363
  (the village's own production had ticked gold up from 349) - docs shot /downloads/hud_real.png
- forced 3-star win: panel keeps the opponent (stores drained to 0, 3,007 trophies, 120 gold), card pays
  +14,544 stone and +120 gold because food and wood were at cap, and the save moves 606,608 -> 667,500
  wood, 298,630 -> 351,909 stone, 363 -> 510 gold, i.e. exactly the card - docs shot
  /downloads/hud_win2.png
- the whole real-battle path (enter from Home ATTACK, deploy two squads, destroy buildings) runs: the
  deployed infantry left the camp 23 -> 5 and the enemy stores drained as buildings fell

Not fixed here: the player's trophy count has no persisted home (Home's HUD prints 102, the battle badge
now prints the same 102 rather than a different constant).

## 21j - winning a battle can no longer eat the castle's stock (23:45 IST)

Found while checking the campaign path. `Finish()` clamps the loot against `Game().storageMax`, and that
field is only filled in by HomeScene. A fight that ends before Home has computed it - the campaign harness
path does exactly that - saw the default 150,000 / 150,000 / 67,500 and clamped the *total* against it, so a
castle holding 292,500 food, 667,500 wood and 367,500 stone came out of a victory holding the default caps:
142,500 food, 517,500 wood and 300,000 stone destroyed by winning.

- the cap now limits only what the haul can add (`max(storageMax, current)`), both when the loot is measured
  and when it is banked, so a stale or shrunken cap can never reduce what the castle already holds
- the battle HUD's own bars use the same rule, so a stale cap can no longer draw a bar whose max sits under
  the amount the castle holds

Proved on the desktop build:
- played save (292,500 / 667,500 / 367,500, 646 gold), campaign level 1 won with no Home visit in between:
  the save comes out at 292,500 / 667,500 / 367,500, exactly as it went in; before the fix the same run left
  150,000 / 150,000 / 67,500. Card reads "Storage full - the rest was left behind" and pays only the 150 gold.
  Shot /downloads/camp_win_fixed.png
- normal path (Home -> ATTACK -> win) from a save deliberately below the caps (250,000 / 500,000 / 250,000,
  200 gold): card pays +28,147 food, +93,500 wood, +42,500 stone and +119 gold, and the save lands on
  292,499 / 600,266 / 295,606 with 319 gold - the card plus the village's own production over the run, with
  food stopping exactly at its 292,500 cap. Shot /downloads/loot_below_cap.png

Also closed the open question from 21i: buying a Mill on the Build screen is not a dead end. `built[4]`
goes to 1 and the save's building count stays put until Home next opens, which is by design; opening Home
places it on the first free tile, writes `building 1 4 1 0 4 0.000 10.000 0 0` (type 4 = Mill, 10 s build),
takes a builder and clears `built`. Count 54 -> 55. Not a bug.

## Held build 21k (not published - main asked for one build in the morning)

Publishing stopped at 21j (asset 917220062, remote head 3e6ad12). Everything below is in the working
tree and the local build only; see /workspace/held-build-notes.md for the running list.

### The raid card left the gold out (23:50 IST)

Taking a real offline raid through: the castle held at 2%, and the Defense Log and the save agreed on every
number (food 2,632, wood 6,007, stone 3,307, gold 2, 23 infantry lost). The card on the castle screen showed
the three stores and the garrison but no gold line at all, even though ApplyRaid really does take the gold -
it said "Taken from your stores" and dropped a whole column the log was showing.

- the card's rows now flow: the stores the raiders reached, then the gold, then the garrison, then the
  wrecked buildings, with tighter leading only when a raid fills all six lines

Proved with the same fixture (peace expired, last raid 5 h ago, gold 500,000): card reads Food -2632,
Wood -6007, Stone -3307, Gold -2250, "Garrison losses: 23 infantry", "1 building wrecked", and the save comes
out at gold 497,752 (500,000 - 2,250 plus the village's own tax over the run) with the raid record carrying
2250. Shot /downloads/raid_gold_big.png. Earlier shot /downloads/raid_card_gold.png shows the same card with
a 2-gold raid.

Checked and sound while doing it: the offline raid fires only after the three-hour gap and only with the
treaty expired; resources and the garrison are deducted exactly as the card and the Defense Log report; the
Defense Log entry matches the card line for line; raidsHeld increments on a held castle.

Balance note, not a bug: a 2%-destroyed raid that the castle held still cost the whole 23-man infantry
garrison. The simulation fights the garrison it was given, so this is the raid model's own weighting, not a
reporting error - the card, the log and the save all say 23.

## 2026-12-22 - Watch replay and a camp that is already over capacity: checked, no change needed

Two areas that were still unproved on the desktop build, both now checked end to end and both sound. No
code change, so the held build (0.9 2026-12-21k) stands.

- Watch replay of a defence raid: with CS_TEST_REPLAY the Defence replay plays the recorded fight - header
  "Defence replay - Baron_Voss is attacking", the garrison against the raiders, a running "Castle destroyed"
  counter and a live "Raiders still in the castle" count - and when it ends it drops back onto the report card
  with the recorded numbers intact ("YOUR DEFENCE HELD", 2%, Food -2632, Wood -6007, Stone -3307, Gold -2,
  "Garrison losses: 23 infantry"). The save comes out unchanged apart from `saved`: no wrecked flags, no
  resource moves, so the replay does not touch the live village. Shots /downloads/defence_replay6.png and
  /downloads/defence_replay5.png. The counter starting at 0% is the fight's own progress, not a stale record.
- Army camp already over capacity: a save carrying 421 housing against a capacity of 270 opens the Army
  screen at "Army 421/270" with a red bar and "OVER by 151", the queue panel repeating "421 / 270" and the
  provenance line "Keep 1 + Barracks 5 + Archery 7 + Stable 7". Tapping TRAIN then answers with "Camp full -
  upgrade the Keep or a Barracks for more room", the army line is untouched and nothing is charged.
  Shot /downloads/army_over_f70.png.

## 2026-12-22 - Campaign levels 5-10: generated castles, wins, losses and stars

Levels 1-4 are hand-authored and were proved earlier; 5-10 come from the per-level generator, so they had
never been played. All six open as real castles - curtain walls, a gate, towers of every kind, a Keep at the
centre and a garrison walking the yard - and the defence count climbs with the level (5: 19, 7: 23, 10: 51
defences). Shot /downloads/level7_castle.png.

The settle is the same code path as level 1 and it behaves:

- a win writes the stars into that level's own slot and pays the first-clear bonus once - level 5 put 3 in
  campaign[4], level 7 in campaign[6], level 10 in campaign[9], and pennants went 3 -> 6;
- a loss writes nothing at all: `[sim] result=lose pct=0.0 stars=0`, the campaign line unchanged, pennants
  unchanged;
- the army that comes home matches the card: the level-10 win with the save's own army left 23/16/7 infantry,
  archers and crossbows, exactly the two the result line reported dead.

Balance observation, not a fault, and deliberately not changed: with the save's own army pinned to troop
level 1 the level-10 castle still falls at three stars, costing 37 of 77 troops; at the save's real troop
levels (6-9, from its Barracks 5 / Archery 7 / Stable 7) it costs 2. The difficulty ramp is real but shallow,
and how steep the campaign should feel is the user's call, not something to change under a held build.

## 2026-12-22 - A five-deep training queue, Finish now, and pennant levelling at the Hall of Heroes

Two more loops checked end to end on the desktop build, both sound, no code change (the held build stands).

Training queue: five taps on the Army Camp (three Infantry, two Archers) queued five entries in order -
`training 5`, the front running while the panel listed NEXT 1. Infantry, 2. Infantry, 3. Archer, 4. Archer -
and the army-space bar read 103 / 270, which is the 98 the troops take plus the 5 the queued men will
(/downloads/queue5.png). "Finish now 3 gold" then completed the front entry at once: the save came out
`army 24 16 ...`, `training 4`, `gold 646 -> 643`, and the next entry took the front with a fresh timer
(/downloads/queue_finish.png). The 3 gold is FinishGold = max(3, ceil(remaining / 120)) on a 27s entry.

Hall of Heroes: the King at level 0 costs 3 pennants (the ladder is 3, 5, 7, 9, 11 to the level-5 cap). One
tap took pennants 3 -> 0 and wrote `herolvl 1 0`, the panel moving to "King Level 1 / 5" with the next price
at 5 (/downloads/hero_level1.png); a second tap with no pennants answered "Not enough pennants" and charged
nothing (/downloads/hero_nopennants.png). The Army Camp then reads "King x 1 - Level 1 / 5" while the Sultan
still reads "x 0 - not recruited" (/downloads/army_hero_lvl1.png), so the level reaches every screen that
shows the hero.

Small cosmetic note, not changed: the hero rows still print "8 spaces" / "10 spaces" in the troop column even
though a hero never takes camp space - the army-space bar correctly leaves them out (98 / 270 with the King
recruited). Worth tidying only if a build is going out anyway.

## 2026-12-22 - Settings persist, and the heroes really do fight

Settings: with no save/settings.txt the screen starts at music 70% and sound 80%; each tap moves a bar by
10%, the values go to save/settings.txt as `music 0.500` / `sfx 0.900` after two music-down taps and one
sound-up tap, and a fresh process reads them back unchanged. Shots /downloads/settings_after.png,
/downloads/settings_restart.png.

Also caught while shooting it: the desktop binary in build/ still carried the 21j version string because it
was linked before the 21k bump, so every harness run tonight was reporting a stale build number even though
the code was 21k. Rebuilt; the screen now reads "0.9 2026-12-21k", matching the held APK
(/downloads/settings_rebuilt.png).

Heroes in battle, measured rather than assumed. A 10-infantry army alone takes the level-1 castle in 159
simulated seconds; the same ten men with the King and the Sultan at level 5 take it in 30, both at three
stars and with no losses:

    level 1, 10 infantry, herolvl 0 0   [sim] result=win pct=100.0 stars=3 clock=159
    level 1, 10 infantry, herolvl 5 5   [sim] result=win pct=100.0 stars=3 clock=30

So the +18%-a-level the Hall of Heroes sells is real and lands in the fight. In a big army it is simply
drowned out: at level 10 with the played 77-troop army, heroes at 5 changed the clear from 34 s to 35 s.

## 2026-12-22 - The save said a finished upgrade was still running (21l)

Both construction completions - HomeScene::TickTimers and the Upgrade screen's own timer - bumped the
level and left `is_upgrade` set, so every finished upgrade was written back as `is_upgrade 1` with a zero
timer. Nothing visible broke, because every gate in the game reads `remaining > 0` rather than the flag, but
the save lied about the village and a cell in that state can never complete again: the timer only ticks
while it is above zero, so a hand-edited or imported save carrying `is_upgrade 1 / 0.000` stays "under
construction" for ever with no way out.

- both completion paths now clear the flag before they save, and HomeScene keeps the toast behaviour by
  remembering which kind of completion it was

Proved two ways. Through the Finish-now hook: the Mill went 1 -> 2 for 3 gold and the save line became
`building 1 4 2 0 4 0.000 120.000 0 0` - the last-but-one field is the flag, now 0; the same run before the
fix wrote `... 120.000 1 0`. Through the real timer: an Archer Tower L8 upgrade started on the Upgrade
screen (1 h of spec time, 25 real seconds at 144x) finished while the castle screen was open and came out
`building 0 0 9 0 -1 0.000 3600.000 0 0`, level 9 with the flag clear. Shot /downloads/upgrade_natural.png.

## 2026-12-22 - A raid can now arrive while the game is open (21m)

The raid check ran exactly once, when the castle screen first opened: `static bool done` in MaybeRaid. So a
raid could only ever land at launch - a session left running, which is most of a real session, was never
raided no matter how long the treaty had been out. The treaty countdown ticked to 0h 00m 00s in front of the
player and then nothing happened until they restarted the app.

- the check now runs again every 30 s of play, with the same gates (no treaty, the three-hour gap since the
  last raid, no raid card already open, not in a defence replay), and it clears any open building panel first
  because it rebuilds the castle cells

Proved with a fixture whose last raid was 18 s short of the three-hour gap and whose treaty had run out:
18 s into the session the card came up on its own - "YOUR DEFENCE HELD", LadyMorgana, 1% destroyed, Food
-1316, Wood -3003, Stone -1653, Gold -1, "1 building wrecked - tap it to repair" - with the HUD already
showing the raided stores, and the save going from `raids 1` to `raids 2` / `raidswon 1`
(/downloads/raid_in_session.png). Before this the same session ended with `raids 1`.

## 2026-12-22 - Objectives, the shop at full stores, and the title screen

Three more checked, no code change.

Objectives: with the University set to three technologies bought and that goal still unpaid, the castle screen
paid it on entry - gold 646 -> 648 and `objectives 123735800 -> 123739896` (bit 12) - and the GOALS screen then
reads "Research 3 technologies 3/3, 2 gold", 14 / 30 complete, with the reward gold on every row and the
progress bars matching the save (/downloads/goals_paid.png). The list is read straight out of the village, so
a goal cannot complete on a number the player cannot see.

Shop at full stores: with food, wood and stone all at their caps, BUY on the Food Crate answers "Storage full:
5,000 food won't fit" and takes nothing - gold 646 before and after, resources untouched
(/downloads/shop_storage_full.png). No way to burn gold on a crate that would overflow.

Title screen: it is the original key art with one PLAY plate and the settings gear - there is no separate
continue/new-game, PLAY opens the saved village and a first run with no save file builds one (already proved
end to end). Shot /downloads/title_screen.png.

## 2026-12-22 - Leaving a battle, and a full crew of builders

Leaving a fight: the leave question now has a face - "Leave the battle? / The troops you have deployed stay
lost, and the raid ends here." with KEEP FIGHTING and LEAVE (/downloads/battle_leave_dialog.png). LEAVE runs
the real settle: the result panel reads "DEFEAT, Destruction 0%, No loot taken, No troops lost", the army
line is untouched because nothing had been deployed, and the campaign line is unchanged, which is what a
zero-star finish should do (/downloads/battle_after_leave.png).

Builders: with four buildings already under construction the Upgrade list marks those rows "Building - 21s
left" and a fifth UPGRADE answers "No builders free" and charges nothing - resources 292,500 / 667,500 /
367,500 before and after (/downloads/builders_busy.png).

Not proved, and why: turning a wall in Move mode. The code path is a tap that flips the tile and toasts
"Turned", and the flip is written by the next SaveLayout, but the harness has no wall tile-to-pixel map (the
only known anchor is the farm at 2,1 from the drag test) and two attempts at computing a wall's screen point
missed the tile. Worth a phone check rather than more guessing here.

## 2026-12-22 - The Attack Log records what was actually banked

Fought level 3 with the sim and then opened the log's second tab: the entry reads "Victory!, 100%, three
stars, +35 trophies", the opponent and their trophies, the loot bars and the time, with "Fight again" on the
right (/downloads/attack_log2.png). The numbers match the save exactly - stores at 1,000 each went to 22,017 /
55,805 / 26,440 and the log line carries 21017 / 54805 / 25440 / 150 gold.

Worth knowing because of the other half of the check: with the stores already full the same fight logged
0 / 0 / 0 / 150, which is right - the win clamps the haul to the room the castle has and the log shows what
was banked, not what was on offer (/downloads/attack_log.png). No fault either way; the log and the save
agree in both cases.

## 2026-12-22 - An older save loads, and the Age gates open in order

An old-format save - header "CastleSiegeSave v1", building lines with only gx/gy/level/flip and a seven-number
army line, none of the newer keys - loads cleanly and is upgraded in place: the village comes up with its 55
buildings, resources 5,000 / 6,000 / 7,000 (5,381 / 6,157 / 7,082 after a few seconds of production), gold
300 -> 345, pennants 0 and a fresh 14h 38m treaty as the defaults for the keys it never had, and the file is
written back as v2 with the army padded to nine numbers. No .bad file, no fall back to a fresh village
(/downloads/old_format_save.png).

Age gates at Age 3 (Keep level 3): the Build list opens the Storehouse (2,500 wood) and the Church (3,600
food) while the Quarry still reads AGE 4 and the Stable AGE 5, and Barracks reads BUILT because the village
already has its one (/downloads/build_age3.png). Together with the Age-2 run this shows the ladder opening in
order rather than all at once.

## 2026-12-22 - Home ATTACK: the hero screen and a matched opponent you can reroll

ATTACK from the castle opens "Select your heroes for battle!" - the hero cards by civilization with the locked
ones marked I / II / III, one hero selected (Heroes Selected: 1/1), and a footer that names the next raid and
what is in it: "Next raid: LadyMorgana, 2,577 trophies, stores 47,880 food / 125,400 wood / 57,000 stone / 159
gold" (/downloads/attack_opponent.png). Those stores are not the campaign's fixed 46,705 / 121,789 / 56,535, so
this is a generated opponent rather than a campaign castle.

"Find another" rerolls it on the spot, free: the next frame reads "Next raid: Baron_Voss, 2,065 trophies,
stores 50,820 food / 133,100 wood / 60,500 stone / 169 gold" (/downloads/attack_findanother.png). So the player
sees who he is about to hit and what he can carry off before committing, and can look for a fatter castle.

## 2026-12-22 - University at its top level

With Sharpened Blades at level 4 and 5,000 gold, the list offers the last level for 750 gold (150 x (4+1)) and
25 real seconds; buying it took the gold to 4,250 and finishing it cost 3 more (4,247), with the save landing on
`research 5 0 0 0 0`. At level 5 the row reads "Lv 5/5, MAX LEVEL" with a grey MAX button and a click charges
nothing (/downloads/research_max.png), while the other four lines still show their own prices and times
(150 / 25s, 200 / 50s, 200 / 50s, 250 / 1m 15s). So the ladder is capped where it says it is and a maxed line
cannot eat gold.

## 2026-12-22 - Heroes at their cap

With both heroes at level 5 and 20 pennants in hand, the Hall of Heroes reads "Level 5 / 5" on both rows with
grey MAXED buttons, and tapping the King answers "King is fully trained" without spending a pennant - 20
before and after (/downloads/hero_max.png). The cap matches the +18%-a-level promise the line sells: five
levels is where it stops.

## 2026-12-22 - A wrecked building stops producing (21n)

RecomputeEconomy added up every cell's production without looking at the damage flag, so a farm the raiders
had wrecked - drawn as rubble, with a repair bill on its panel - went on filling the stores. The fix skips
damaged cells for production only; their storage still counts, so a wrecked Storehouse can never cut the stock
the castle already holds (the same rule as the 21j banking fix).

Proved with a save at 1,000 / 1,000 / 1,000: intact, it fills to 292,500 / 667,500 / 367,500 within seconds;
with the damage flag set on every farm, mill, lumberyard and quarry in the base layout, food and stone stay at
1,000 / 1,000 while wood still climbs to 167,246 from the one Mill the fixture bought later and did not mark
(building 1 4, type 4) - so production now follows the buildings that are actually standing, one at a time.

## 2026-12-22 - Repairing a wrecked building restarts its production (21o)

The 21n change stopped wrecked buildings producing, but repairing one did not recompute the economy: the
building looked fixed and stayed silent until the app was restarted. DoRepair now calls RecomputeEconomy on the
spot.

Proved with every producer wrecked and the stores at 1,000: repairing the farm at 1,1 charges 210 / 140 / 70 and
food goes 1,000 -> 790 (the cost) and then climbs again, 1,021.995 by the time the run ends, while stone stays
at 930 and the untouched Mill keeps adding wood (/downloads/repair_restarts.png). Before this the same run sat
at exactly 790.

## 2026-12-22 - The raid's own wreckage has to stop earning too (21p)

21o made a repair recompute production, but a raid marks its damage after Build() has already summed the
economy, so the buildings that raid just wrecked kept earning for the rest of the session. MaybeRaid now
recomputes once the damage is in place.

Evidence: a new dev hook (CS_DEBUG_PROD=1) prints the production sum, the caps and the damaged count at every
recompute. With a raid due on entry the log reads `[prod] food 85.200 wood 40.200 stone 18.400 ... damaged 0`
twice and then `... damaged 1` after the raid - the recompute now runs with the wreckage counted. That run
wrecked the Archer Tower at 0,0, which produces nothing, so the rates legitimately stay the same; the repair
case above is the demonstration of the same mechanism on a producer.

## 2026-12-22 - Repairing a high-level building, and the refusal when the stores are bare

An Archer Tower at level 10 costs 300 food / 200 wood / 100 stone to repair - the same 30 / 20 / 10 per level
rule, at the top of the ladder - and the repair clears the damage flag in the save
(`building 0 0 10 0 -1 0.000 0.000 0 1` -> `... 0 0`). With the stores emptied and the save stamped as current
so no offline catch-up could fill them, the same repair is refused: the panel still reads "Archer Tower Level
10, Repair 300 / 200 / 100", the stores are not touched, and the building stays wrecked in the file
(/downloads/repair_no_resources.png). So a wrecked building cannot be repaired for free, and a failed attempt
does not eat what it could not pay.

## 2026-12-22 - A brand-new village opened at levels 3-9, and paid itself 45 gold on the second launch

Found while checking the NEXT tracker in the castle header. `HomeScene::Build()` fills every base-layout
cell from one aggregate initialiser, and a per-tile hash - `3 + Hash01(gx * 17 + gy * 5) * 7` - was landing
in the `level` field instead of the depth jitter it reads like. The Keep was the only piece the layout
reset (`case 'K': k.level = 1`), so a first-run village had a level-1 Keep (Age 1) and every other
building at level 3-9: the farm panel opened on "Farm / Level 7 / Cost 825,000", the store house alone put
the food cap at 292,500, and the walls and towers a new player raids with were level 3-9 too.

The objective check reads levels out of the save, so the first launch (no save yet, so levels 1) paid
nothing, and the second launch paid eight objectives at once - Fortification x3, Forester x2, Cavalry x3,
45 gold - for buildings the player never touched: gold 500 -> 545, objectives 0 -> 3832
(/downloads/fresh_village_farm2.png, and the farm panel in that same shot still reads Level 7).

Fixed by giving the base layout level 1 and keeping depth as it was (`gx + gy + 1.f`), so nothing about
draw order changes. Rebuilt and re-ran a village from no save at all: the farm panel now reads
"Farm / Level 1 / Cost 400", the caps are 150,800 / 151,600 / 79,500, and on the relaunch gold stays 500
and objectives stay 0 (/downloads/fresh_village_level1.png). Nothing else in the code selects a sprite or
a rule by level, so the change moves numbers only - production, storage, upgrade costs and the defence
that a raid resolves against.

## 2026-12-22 - 21q published: a new village starts at level 1

Asset 919821216, CastleSiege-android-arm64-0.9-2026-12-21q.apk, versionCode 202612227, 13,553,762 bytes,
sha256 c552b49560abfe55d3d0b9b0e280af1e55bf957ec5998471fd4ff2addad5b2de, certificate 99E63B9C, libmain.so
reads "0.9  2026-12-21q". Verified by downloading the asset back and hashing it (the local build and the
download match) and by reading the version string out of the downloaded library. The page now opens with 21q
and 21p is marked superseded; all fourteen older assets are untouched.

Housekeeping: the local clone's git pack went unreadable partway through this step (`git add` reported
"nothing to commit" while the file on disk was changed). The tree was re-cloned from clone-build at 25bd681,
the two version edits re-applied and committed as 21627ec, and the branch pushed. Nothing in the source moved
with it: the fix itself was already on the branch.

## 2026-12-22 - The goal list checked end to end, and two goals relabelled to what they count

The Objectives screen was the one goal-list surface never looked at on its own. Two runs, both photographed:
a brand-new village (no save) reads 0 / 30 complete with every row unticked and every progress at 1 / 2,
1 / 4, 1 / 8, 1 / 6, 1 / 2 - the starting levels, once, as they should be (/downloads/goals_fresh2.png);
a played save reads 13 / 30 complete, and every tick agrees with the file: the Archer Tower at 9 ticks all
three Fortification tiers, the Mill at 7 ticks the first two and leaves 7 / 8 open, the Stable at 7 ticks all
three Cavalry tiers, the campaign line's three stars count as one win (1 / 3), looted 21,017 / 229,726 /
144,982 ticks the wood and stone tiers it has passed and none of the food ones, raids held at 0 ticks nothing,
gold reads 646 off the save, and progress stops at the number needed (30,000 / 30,000) rather than running
past it (/downloads/goals_played2.png).

One thing the screen showed that the code had wrong: the two "Bring in the Cavalry" tiers below "Raise the
Stable to level 2" read "Train cavalry to level 3" and "Train cavalry to level 6", but they measure the
Stable's level (kStableLevel) - this clone has no per-troop levels to measure, troops are counts. A player
upgrading his Stable would have watched "Train cavalry" tick itself. The wording now matches the measurement:
"Raise the Stable to level 3" and "Raise the Stable to level 6". Nothing about when they pay changed.

## 2026-12-22 - A goal met on the castle screen paid nothing until the player left it

The goal list pays the first time a goal is met, but the check only ran when the castle screen opened
(`SettleObjectives()` in `OnEnter`). A goal met while standing there - the Keep finishing its upgrade, a raid
being held off - was skipped by the next-goal line, which only shows goals still open, and the gold waited
until the player left the screen and came back. The first thing a new player does is upgrade the Keep, and
level 1 -> 2 is 45 game seconds (0.3 real), so this is the very first goal they meet: the Keep reached level 2,
the line jumped straight to "Advance the Keep to level 5  2 / 5", and the 2 gold for level 2 never arrived
(/downloads/keep_goal_before_fix.png: Keep Level 2, gold 500; the save after that run had `objectives 0`).

Fixed by settling on the same two-second tick that refreshes the next-goal line, skipped while a building is
being dragged so a settle cannot write the layout out from under a drag. Same run after the fix: gold 500 ->
502, `objectives 1` in the save, Keep Level 2, and the line on "Advance the Keep to level 5  2 / 5"
(/downloads/keep_goal_after_fix.png). The gold is paid the moment the goal is met, on the screen where it is
met.

## 2026-12-22 - The Upgrade screen on a brand-new village

Checked right after the level-1 fix, because the screen lists levels and costs straight off the save. A village
from no save at all opens it on rows that all read Lv 1 with a live UPGRADE button and 100 / 100 / 50 for the
base-layout pieces (Archer Tower, Wall, Gate, Farm) - no stale level-7 rows, no 825,000 costs, and nothing on
the list is gated away from a player at Age 1 (/downloads/upgrade_screen_fresh.png). Base-layout pieces carry
no type index, so their price is the legacy estimate (100 x level food and wood, 50 x level stone); pieces with
a type - Farm, Mill, Lumber Camp, Quarry, Storehouse - use the real wiki table.

Worth knowing, not a bug: every wall is its own row on that screen (the layout has thirty of them), so the list
is wall-heavy at the top and the real buildings are further down. The real game groups walls.

## 2026-12-22 - The result card's loot, against the save, on a won campaign battle

One controlled run: a played castle with its stores knocked down to 5,000 / 5,000 / 5,000, campaign level 1
(already three-starred), fought with CS_TEST_LEVEL=1 CS_SIM_STEPS=20 through the usual deploy clicks. The card
read VICTORY, three stars, Destruction 100%, +21,017 food, +54,805 wood, +25,440 stone, +150 gold, "No troops
lost"; the castle's own bars behind it read 26,017 / 59,805 / 30,440 and 796 gold, and the enemy's bars read
25,687 / 66,983 / 31,094 (/downloads/loot_card.png).

The save agrees to the unit: resources 5,000 / 5,000 / 5,000 -> 26,017 / 59,805 / 30,440, `looted` 21,017 /
229,726 / 144,982 -> 42,034 / 284,531 / 170,422, gold 646 -> 796. The enemy's remaining bars are their stores
minus exactly what the card took (46,705 - 21,017 = 25,688, 121,789 - 54,805 = 66,984, 56,535 - 25,440 =
31,095, each a unit off from the truncation). The campaign line stays at three stars and the pennants stay at
three, so re-clearing a cleared level pays no second first-clear bonus.

Worth knowing: while the fight is running the panel's loot is an estimate (45% of the castle's stores times the
destruction percentage) and the card replaces it with what the storage-based share actually banks when the
fight ends. At 100% destruction, as here, the two agree; below that the live numbers can move when the card
appears.

## 2026-12-22 - A walk through the screens on the current tree, after the goal-settle change

The settle change touched the castle screen's update loop, so a plain walk: a village from no save, GOALS, back,
UPGRADE, back, SHOP, back. Every screen opened and came back to the castle with the village and the save
untouched - gold 500, objectives 0, the next-goal line still on "Advance the Keep to level 2  1 / 2", stores
still producing (/downloads/smoke_tree.png). No crash, no lost state.

Also tried, and not proved: a battle stopped part-way to compare the live loot estimate with the final card.
Level 6 with one infantry squad deployed is a DEFEAT at 0% destruction before anything lands (the squad dies
first: "Lost: Infantry x3"), so there was nothing partial to measure (/downloads/loot_partial.png). The
estimate-versus-card question stands as written above: the panel's mid-fight numbers are an estimate the card
replaces, and at anything below 100% destruction they can differ.

## 2026-12-22 - Attacking with an empty army, and the way back out

The first thing a new player can do wrong is tap ATTACK before training anything, and the game already handles
it: the battle screen comes up with "NO TROOPS IN YOUR ARMY - You cannot attack without troops. Train them on the
Army page, then load them here and pick your target.", with TRAIN TROOPS and BACK TO CASTLE
(/downloads/attack_no_troops.png). TRAIN TROOPS opens the Army Camp, which reads "Army 0/110" with every TRAIN
button live and the capacity line "Keep 1 + Barracks 1 + Archery 1 + Stable 1" - so the level-1 village can
still train its full starting 110 troops and nothing about the level-1 fix closed that door
(/downloads/attack_no_troops_train.png).

The click path was Home ATTACK -> hero select -> BATTLE -> the dialog, so the guard sits where a player meets it
rather than at the door of the hero page.

## 2026-12-22 - The Army button had no label, and the Campaign screen

Looking for the campaign screen, a click on the plate that reads "CAMPAIGN" opened the Army Camp instead. The
cause: the left rail stacks back, LOG, MOVE, ARMY, CAMPAIGN, ATTACK, and the ARMY plate is drawn with its icon
only - no caption - while the CAMPAIGN plate sits directly beneath it with a small caption inside its own plate.
So the icon plate at the top read as the button the caption under it named. The BUILD plate had exactly this
problem once and was captioned for the same reason ("the one button that starts a build was the only one you
had to guess at"); the Army plate had been missed.

Fixed by captioning it the way the rest of the rail is captioned: the icon moves up to y + 30 at 44px and "ARMY"
sits at y + 60 inside the plate (/downloads/rail_army_label.png). The rail now reads LOG, MOVE, ARMY, CAMPAIGN,
ATTACK with a label on every plate.

The Campaign screen itself, reached through the real button: ten levels by name - Border Raid (three stars,
REPLAY), River Crossing (ATTACK), Stone Watch through The Citadel (LOCKED) - with gold 646 and pennants 3 in the
header and the footer "Clear a level to unlock the next one. A first clear pays 3 pennants."
(/downloads/campaign_screen.png).

## 2026-12-22 - The campaign loop through the real buttons

The campaign had only ever been driven by CS_TEST_LEVEL, which jumps straight into a battle. This run used the
buttons: castle, CAMPAIGN, ATTACK on row 2 (River Crossing), hero select, BATTLE, deploy four squads.

- The card: VICTORY, three stars, Destruction 100%, "Storage full - the rest was left behind" over +150 gold and
  "No troops lost" - the honest message for a castle already sitting at 292,500 / 667,500 / 367,500
  (/downloads/campaign_level2_card.png).
- The save: gold 646 -> 796, campaign 3 0 -> 3 3, pennants 3 -> 6 (the first clear's three). `looted` did not move,
  which is right: the stores were full, so nothing was banked, and that line counts what was banked.
- Back on the Campaign screen: level 2 now reads three stars and REPLAY, level 3 (Stone Watch) has become
  ATTACK, 4-10 stay LOCKED, and the header reads gold 796 / pennants 6 (/downloads/campaign_after_win.png).

## 2026-12-22 - A save that cannot be written says so, instead of losing the session

The one failure mode that costs a player a whole evening is a game that cannot write its save folder and never
mentions it - an unzipped copy under Program Files, a read-only drive, a full disk. Proved here by making the
save path impossible to create (the save directory replaced by a plain file, so every write fails): the castle
screen comes up with a red banner across the top reading "Saving failed - move the game to a folder it can write
to, or the next launch loses this session", the toast "Could not save - the game can't write to its save
folder", and the build's own log line `[save] write failed` (/downloads/save_write_failed.png). The game keeps
playing; it just tells the truth about the session.

The write path itself is two-generation safe: the save is written to a temp file and closed, the previous save is
copied to castle.sav.bak, then the old file is removed and the temp renamed into place - so a run that dies
between the remove and the rename still loads from the .bak (recovery from .bak was proved earlier today).

## 2026-12-22 - 110 seconds left alone on the castle screen

The castle screen with nothing touched, a played save (stores at 292,500 / 667,500 / 367,500, gold 646, army
98/270, treaty out), run for one minute fifty. The save afterwards differs in exactly two lines: `peace`
52,670.000 -> 52,563.703 (the 106 seconds that passed) and `saved` (the new timestamp). Resources, gold, army,
buildings, campaign stars, objectives, looted totals and the raid list are byte-identical.

So the idle loop is quiet: production clamps at the caps instead of drifting past them, no phantom raid fires
with the treaty out, no timer creeps into the save, and nothing rewrites the fields it has no business in.

## 2026-12-22 - Buying a crate in the Shop, through the buttons

A castle with 5,000 / 5,000 / 5,000 in the stores and 646 gold: castle, SHOP, BUY on the Food Crate row. The save
afterwards reads gold 646 -> 546 and food 5,000 -> 11,816 (the 5,000 crate plus the production of the run), wood
5,000 -> 5,856 and stone 5,000 -> 5,392 from production alone - so the crate cost exactly its 100 gold and put
exactly its 5,000 food in.

The screen itself agrees: the header reads Gold 546, the footer "You have Food 11,816 / Wood 5,856 / Stone 5,392"
matches the save to the unit, and Merchant's Cart at 600 gold has its BUY plate dimmed because 546 will not cover
it (/downloads/shop_food_crate.png).

## 2026-12-22 - Research started, carried across a restart, and finished

The University driven by its own buttons: castle, RESEARCH, RESEARCH on the Sharpened Blades row. The screen
lists the five lines with their levels, gold costs and times - Lv 0/5, 150 gold, 25s for the first two, 50s for
the harvest and milling lines, 1m 15s for Stonecutting - over the footer "Each level adds +5% to the listed
effect. Research runs while you play." (/downloads/research_done.png).

The purchase: gold 646 -> 496 (the 150 the row asked) and the save's research timer line becomes
`researchtimer 0 2282.454 3600.000` - line 0 running, 2282 of its 3600 spec seconds left after the seconds the
run had used. Closing the game there and opening it again: the research carried on by itself and the save came
back as `research 1 0 0 0 0` with `researchtimer -1` and gold still 496 - so the timer survives a restart, the
level lands once, and nothing is charged twice.

## 2026-12-22 - The Defense Log against the save

The log reached through its own plate (LOG): two tabs, Defense Log selected, and one row for the raid in the
fixture - "Your defense lost! 34%" with two of three stars lit, the attacker VagueCrib69147, x5 infantry lost,
food 1,280 / wood 860 / stone 0 / gold 40, and Revenge and Watch on the right (/downloads/defense_log.png). The
save's raid line is `raid 1766000000 34 2 0 1280 860 0 40 2 3 5 ...`, so percent 34, stars 2, and all four loot
figures match to the unit.

(The row reads "369d 17h ago" because the fixture's raid timestamp is a made-up one from last year, not because
of anything in the game.) Revenge is wired: it rolls an opponent under the raider's name and goes through hero
select like any other attack; Watch replays that raid back, which was proved earlier.

## 2026-12-22 - Trophies: the log kept announcing them and nothing ever counted them

The Attack Log has always shown a trophy change on every battle (+35 for a three-star win, minus 15 to 25 for a
loss) and an opponent's trophy count. The player's own count next to the crown was the literal string "102" in
the castle HUD and the same literal in the battle HUD, and the save had no trophy field at all - so winning
battles moved a number that never moved. Nothing in the game disagreed with itself loudly enough to notice until
the log was read against the save.

Fixed: `SaveData` carries `trophies` (102 for a save written before it existed, which is the number the old HUD
showed anyway), written as its own line and read back with the same tolerance as `gold`; `Finish()` banks
`r.delta` with the loot; the castle HUD and the battle HUD both draw the real count, the battle one adding the
battle's own delta while the card is up.

Proved: a save with no trophy line (so 102) fought campaign level 2 through the real buttons to a three-star
win - the card's crown badge read 137, the save came back as `trophies 137`, and the next launch's castle HUD
read 137 (/downloads/trophies_won.png, /downloads/trophies_home.png). Gold read 799 on that launch rather than
796 because the win took `looted` food past 30,000 and the "Loot 30,000 food" goal paid its 3 gold on entry.

## 2026-12-22 - 21r published

Asset 921763953, CastleSiege-android-arm64-0.9-2026-12-21r.apk, versionCode 202612228, 13,553,762 bytes,
sha256 13e4add4f82c6cfb270a9f4a332a5bd5098b13bb9debadb15da5cafaf2a0f8ee, certificate 99E63B9C, libmain.so
reads "0.9  2026-12-21r"; the staged file and the download hash the same. The page opens with 21r, 21q is marked
superseded, 16 assets with every older one untouched, and the Windows zip the workflow rebuilt on the push also
reads "0.9  2026-12-21r" (checked by downloading it and reading the exe).

In it: goals settle on the two-second tick so a goal met on the castle screen pays at once; trophies are counted
(the save carries `trophies`, the battle banks the log's delta, both HUDs draw it); the ARMY plate is captioned;
the two Cavalry goals say what they measure.

## 2026-12-22 - Build capacity: the castle could run more builders than the HUD allows

The HUD says "Build Capacity n/4", and every screen that starts a build checks for four. The Build screen's
check only counted buildings already under construction, and a building bought there is not under construction
until the castle places it - which happens on the next visit to the castle screen. So a player with nothing
building could buy row after row in one visit (each purchase saw zero busy builders), come back to the castle,
and watch all of them start at once: five long builds going up against a HUD that says 4. Old saves can already
hold more than four waiting, so the placement side needs the cap too, not only the shop.

Fixed: `kBuilderCap` lives in `BuildingData.h` and every check reads it. The Build screen counts waiting
buildings with the busy ones (`BuildersUsed()`), refuses the fifth purchase with "No builders free (4/4) - place
what you have bought first", and greys the rows to "BUSY n/4". The castle places only as many as there are
builders free and leaves the rest waiting in the save ("New building placed - the rest wait for a free builder").
The castle HUD's "/4" and the upgrade screen's check read the same constant.

Proved, before and after, on a copy of the played fixture with the Keep raised to level 5 so five long builds
(Archery 1h, Stable 30h, Church 3h, Quarry 12h, Storehouse 2h30m) were on offer:

- before: five purchases in one visit were all accepted (every row back to a green BUILD with "x1" beside it,
  /downloads/cap6_hud.png), the castle then placed all five, the HUD read "Build Capacity 5/4"
  (/downloads/cap5of4_home.png) and the save carried five construction timers at once.
- after: the fifth purchase is refused with the message above and every row reads "BUSY 4/4"
  (/downloads/cap_fixed_build.png); the castle places four and the save keeps none waiting
  (`built 0 0 0 0 0 0 0 0 0 0`, four timers). A save that already holds six waiting (the legacy case) places
  four and leaves `built 0 0 0 0 0 1 0 1 0 0` - the Farm and Quarry wait for a free builder - with the HUD
  reading 4/4 (/downloads/cap_fixed_legacy.png).

## 2026-12-22 - A save with fewer buildings than the layout opened at level 1

The castle screen restores the save's buildings by index, and it only did that when the save held at
least as many pieces as today's layout (54). A save with fewer - an export from an older build, or any
file whose building list is short - skipped the restore entirely: the castle opened on the default
layout at level 1 with every upgrade gone (Max 150,800 food instead of 292,500), and the first save
wrote that over the player's file. Nothing said anything, so the loss was silent.

Fixed: when the save holds fewer pieces than the layout, its buildings are matched to the map by grid
position instead of by index, so the levels, flips, damage and running timers it does hold come back;
pieces it never had stay at level 1, and the player is told once ("Save from an older build - your
buildings were restored by position"). Bought-but-unplaced buildings now go through one shared
`PlaceBoughtBuildings()` used by both paths. The normal path (save at least as long as the layout) is
untouched.

Proved with a copy of the played save cut down to its first 40 building lines:

- before: Age 1, Max 150,800 / 151,600 / 79,500 - every saved level ignored (/downloads/short_save.png).
- after: Max 167,900 / 218,300 / 367,500 (the storage the saved pieces carry), the toast shown
  (/downloads/short_save_fixed.png), and on leaving the castle the file is repaired to 54 pieces with
  the restored levels (sum of levels 238 -> 252, the extra 14 at level 1).
- regressions: a 55-piece save still restores by index (Max 292,500 / 667,500), and buy-then-place still
  places four buildings with four builders busy and nothing left waiting.

## 2026-12-22 - Turning a wall in Move mode, proved headlessly

Move mode's wall turn was on the "cannot be checked on this box" list because there was no tile-to-pixel
map to aim at. There is: the isometric projection is `sx = 640 + (gx-gy)*49`, `sy = 88 + (gx+gy)*33.5` in
design space (the 88 is the clamped camera offset, not kOY=128), and a click in a 1600x720 window is
`design + 160` in x. `CS_DEBUG_DRAG=1` prints what a press picked up, which is how the offset was found
in three probes.

Proved: on the played save, in move mode, a tap on the wall at grid (7,1) - window 1100,400 - logs
`[drag] pick W at 7,1` and a drop on the same tile, and the save's flip for that building goes
`building 7 1 6 1 -1` -> `building 7 1 6 0 -1` once the screen is left (SaveLayout). Four taps in a row
leave it where it started, so the toggle is not sticky in one direction. Note for anyone repeating it:
the toggle only reaches the file on the 10 s autosave or when the castle screen is left, and a click
inside Move mode cannot leave the screen - the MOVE button has to be tapped off first.

## 2026-12-22 - A PvP attack's loot, card against save

The result card's numbers were proved against the save for a campaign battle this evening; the same check
for a Home ATTACK skirmish was only historical. Run again on a save with room in the stores (8,000 food /
9,000 wood / 4,000 stone, `looted` zeroed) so the loot could actually be banked:

- card: +40,067 food, +104,939 wood, +47,699 stone, +133 gold, "No troops lost", 100%, three stars,
  trophies 137 (/downloads/partial_loot2.png)
- save: `looted 0 0 0` -> `looted 40067 104939 47699`, gold 646 -> 779, trophies 102 -> 137

Card, save and the lifetime `looted` counter agree to the unit. Still unproved: the live estimate shown
mid-fight against the card of the *same* fight ending short of 100% - the two runs that reached a partial
state either ran out of the bash call or finished at 100%.

## 2026-12-22 - The publish pipeline re-run with the held fixes in the tree

Nothing was published. The APK pipeline was run end to end on the current tree (both held fixes in it) to
make sure the next publish is a version bump and nothing else: native build for arm64-v8a, assets, dex,
zipalign, apksigner with the private release key, `apksigner verify` passing, certificate 99e63b9c, the
manifest at versionCode 202612228 / "0.9 2026-12-21r", and `lib/arm64-v8a/libmain.so` reading
"0.9  2026-12-21r". The smoke APK (13,561,954 bytes, sha256 7ba95311...) was deleted afterwards so no
artifact carrying 21r's version but extra fixes can be mistaken for the release.
