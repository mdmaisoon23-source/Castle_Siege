# Gaps vs the real Age of Empires: Castle Siege (prioritized)

Ordered by impact on feeling like the real game. Plan phases in brackets (docs/plan.md).

1. **Battle stats and rules** [Phase 3] - battle (VillageScene) uses hardcoded unit HP/damage and building HP; wire in real values from docs/spec/troops.md and docs/spec/buildings.md. Star rule is wrong: 3rd star currently at 80% destruction, real game requires 100%; towers may not count toward destruction % ("tower % bug" in plan). Loot should scale with destroyed storage.
2. **Hero abilities in battle** [Phase 3] - heroes deploy but have no activated abilities (real game: each hero has a special ability, e.g. Richard's AoE).
3. ~~**Build/upgrade timers with builders**~~ **DONE** (Dec 9): builds/upgrades take the spec Upgrade Time and occupy one of 4 builders; grey overlay + progress bar on the map, live HUD count, persists across restarts.
4. ~~**Age gating**~~ **DONE** (Dec 9): the Keep's level is the player's Age (shown in the HUD); building and upgrade levels are locked behind the spec's Age Required, and the Keep uses the real wiki upgrade costs/times.
5. **Research, campaign, shop** [Phase 4] - PARTIAL (Dec 9): gold is a real currency (battle loot banks it, HUD shows it), there is a Shop screen selling resource crates for gold, and a University research screen (5 lines, 5 levels, gold cost + timer, effects live). Campaign screen (10 levels, stars, unlock chain) and pennants (3 per first clear) now exist, and each campaign level generates its own enemy castle (footprint, gate count, building roster and toughness all scale with the level) - so the fixed-village gap is closed. Still missing: a pennant shop (pennants are earned but not yet spent), and campaign levels are not yet hand-tuned (layout comes from a per-level seed rather than a designer's plan).

6. **Defense variety and AI** [Phase 3-4] - PARTIAL (Dec 9): the castle now has archer towers (T/t/B), a ballista (A), a cannon (k) and, new, a flame tower (short range, rapid fire), a musket tower (long range, heavy single shot), a catapult emplacement (lobs a boulder over the walls for splash) and a guard house that puts three patrol troops on the field. Traps: hidden spike traps inside campaign castles blow up when troops walk over them and do not count toward destruction. Still missing: Crossbow tower as its own type, Trebuchet, Patrol Points, and defenders that retreat to a rally point when their post falls.
7. **Sound coverage** [Phase 4] - procedural backend exists with click sounds; missing battle music, attack/deploy/destroy effects, and per-platform verification.
8. **Squads and deployment** [Phase 3] - real game deploys squads (units-per-squad in troops.md infoboxes); clone deploys single units.
9. **UI polish** [Phase 5] - asset-packed sprites for more building/troop art, animations.
10. **Android port** [Phase 5].

Done recently: save/load, real build/train/upgrade costs, real production/storage economy, Build/Upgrade/Army screens, training queue, auto-placement, basic battle with deploy bar and result screen, procedural audio (click events), full-game recording harness.
