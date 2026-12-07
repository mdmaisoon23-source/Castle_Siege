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
