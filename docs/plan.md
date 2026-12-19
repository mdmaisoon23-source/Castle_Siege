# Plan (approved by owner 2026-12-07)
Phase 1 spec -> docs/spec/*.md (units, buildings, resources, battle rules, screens) from the fandom wiki and screenshots.
Phase 2 core loop: save/load, resource production and storage, Build screen, Upgrade screen, Army screen with training queue.
Phase 3 battle: unit stats and AI, star/loot rules, fix 100%=3 stars and tower % bug, hero abilities.
Phase 4 research, campaign levels, shop with fake currency, sound on all platforms.
Phase 5 UI polish, then Android.

## Phase 2 step 2 - real Army screen (2026-12-07)
- `src/game/ArmyData.h`: 7 troop types (Infantry, Archer, Cavalry, Templar, Catapult, King, Sultan) with food/wood/stone cost, train seconds, housing space. Wiki is HTTP 403, so all numbers are clearly marked `ESTIMATE, replace from wiki`.
- `src/game/ArmyScene.cpp`: troop list with owned counts + Train buttons that spend home resources, camp capacity bar, sequential training queue with countdown timers. Reuses `assets/ui/troops_packed.png` portraits and Home-screen visual style (green ground, stone/bevel panels).
- `Save.h` / `Save.cpp`: persist per-troop counts and the pending training queue (type, remaining, total) in `save/castle.sav`; old saves stay readable.
- `HomeScene.cpp`: Army button opens the new scene; its autosave preserves army/queue fields instead of truncating them.
- Verify with gameplay MCP build + screenshots (train a troop, observe timer, count changes).

## State of the build, Dec 19 (against the 26 Dec promise for the functional gaps)

Done since the first Windows play session: the six defects he reported, the settings screen (volumes,
fullscreen, saved), the campaign's difficulty curve measured level by level and given real teeth, the
troop and hero numbers taken from the wiki instead of guessed (squad sizes 9/8/6/6/1/8/1, preferred
targets, the Crossbowman and Battering Ram as new units, Inspire and Launch as the hero abilities,
heroes excluded from defence), and a headless battle harness (`CS_SIM_LEVEL`) so difficulty changes are
measured rather than hoped for.

Still open, in order of what a player would notice:
1. Painted art for the crossbowman and ram (the cells are re-tinted Archer and Catapult placeholders;
   two generator attempts were rejected - docs/art-plan.md), and a painted pass on troops generally.
   Their battlefield sprites are procedural and now exist; only the portrait cells are placeholders.
2. Building animation frames (windmill sails, forge sparks) - needs frame sets, not overlays.
3. Real PvP: needs a server and therefore money, which is outside the free-tooling rule.
4. Android on a real phone (the APK builds and verifies here, no device to run it on).
5. The defence design question still open for the user: place defenders in real time, or keep watching
   the auto-garrison.
6. The defence battle still fields seven kinds (RaidResult::army[6], garrison[7], queue_[6] in
   DefenceBattle), so a player's crossbowmen defend as archers and rams as siege engines. Extending it
   to nine means a backward-compatible raid line in Save.cpp (older records carry 6 and 7 numbers).

Dec 19, screen sweep: every screen was walked with screenshots - title, home, build, upgrade, army
camp, university, shop, hero select, battle log, defence replay, settings, campaign, and an
end-to-end attack. Four defects found and fixed: the two new units had no battle sprite, the Build
screen sold unlimited free Barracks, the "xN ready to place" count ran into long names, and the
training queue's troop name ran into its timer.
