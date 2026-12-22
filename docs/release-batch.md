## PENDING for the next build (0.9 2026-12-21s when it is built)

Two fixes are in the tree and not in 21r. Both are proved on the desktop build; nothing is published.

Release-page text, ready to paste:

- You can no longer get more than four buildings going at once. The castle says "Build Capacity n/4", but the
  Build screen only counted buildings already under construction - and a building you buy there is not under
  construction until the castle screen places it. So with nothing being built you could buy every row in one
  visit, and coming back to the castle started them all at once. Now a building waiting to be placed counts
  against the four: the rows read "BUSY 4/4" and the fifth purchase says "No builders free (4/4) - place what
  you have bought first". The castle places at most four and the rest wait in the save for a free builder.
- A save file from an older build no longer opens at level 1. The castle restored a save's buildings only when
  the file held at least as many as the layout has; a shorter one opened on a fresh level-1 village and the
  next save wrote that over the file. Now it matches the buildings it does hold by position, keeps their
  levels, and says "Save from an older build - your buildings were restored by position". Playing cannot
  produce such a file - it is the IMPORT SAVE path that could hand one over.

Proof: a played save with the Keep at Age 5, five long builds on offer. Before: five purchases accepted, the
castle started all five and the HUD read "Build Capacity 5/4" (/downloads/cap5of4_home.png). After: the fifth
is refused with the message above and every row reads "BUSY 4/4" (/downloads/cap_fixed_build.png), four place
and none wait; a save already holding six waiting places four and leaves two, HUD at 4/4
(/downloads/cap_fixed_legacy.png). Short save: the played save cut to its first 40 building lines opened at
Max 150,800 with every level ignored (/downloads/short_save.png); after the fix the storage levels come back
(Max 167,900 / 218,300 / 367,500) with the toast (/downloads/short_save_fixed.png) and leaving the castle
rewrites the file to 54 pieces with those levels. Regressions: a 55-piece save still restores by index (Max
292,500 / 667,500) and buy-then-place still places four with four builders busy.

## Published in the 2026-12-21 build (asset 915576453, sha256 9d5f1564, versionCode 202612212, "0.9 2026-12-21b")
- The phone's back button works: it used to do nothing at all. Back on the title leaves the game, back on the
  castle goes up to the title, back on any other screen goes up to the castle, and back in a battle asks the
  same leave-the-fight question the close button asks.
- (same build) The peace treaty no longer comes back to life after a raid; Settings shows the build string.

## Published in the 2026-12-21 build (asset 915479687, sha256 ad98e319, versionCode 20261221)
- The peace treaty no longer comes back to life after a raid: an expired treaty used to reappear on the HUD
  behind the raid card and really did protect the castle again. Countdown now reads 0h 00m 00s with the raid.
- Settings shows the build string 0.9 2026-12-21; the APK carries versionCode 20261221 / versionName "0.9 2026-12-21".

# Release batch

One APK is published at a time under the same release asset, so every publish is a reinstall for him.
Publish when the batch is worth installing, not after each fix.

## In the published APK now (sha 0539d19, asset 911851603, sha256 a370690b)
- Upgrade screen: a building that is already going up no longer shows a live green UPGRADE with a price that
  the game then refuses. The row says "Building - 11m 32s left" and the button is a grey plate with the time.
- Build screen: with all four builders busy, a row you can afford shows a grey "BUSY 4/4" plate instead of a
  live green BUILD that only answered "No builders free". Age-locked rows keep "AGE n", bought rows keep "BUILT".

### Earlier batch (sha 092aacf, asset 910198507, sha256 8f244549)
- Running the game by double-clicking the .exe inside the zip is a trap on Windows: it runs from a temporary
  folder that Windows later deletes, so the village goes with it. The game now says so with an orange banner
  telling him to extract the folder first.
- The Windows title bar and taskbar read "Castle Siege" instead of "Castle Siege (dev)".

### Earlier batch (sha a32dcb9, asset 910085985, sha256 d96daadd)
- The "your save could not be read" message no longer promises a kept copy (save/castle.sav.bad) when the save
  folder is read-only and the file could not actually be moved aside; it says that instead. Published together
  with the corrected release page so both downloads are the same code.

### Earlier batch (sha 7092335, asset 909777269, sha256 a83f1baa)
- With all four builders busy, the building panel's green Finish button said "No builders free" and the gold
  it quoted could not be spent. Finishing for gold now works whenever he has the gold, and frees the builder.

### Earlier batch (sha 2144cec, asset 909706161, sha256 cb63fed3)
- A save that cannot be read no longer starts a fresh village in silence. If the save file is damaged and the
  backup is no good, the old file is kept as save/castle.sav.bad and the village opens with "Your save could
  not be read - kept as save/castle.sav.bad, new village started", instead of the next autosave writing over
  a castle he could still have had recovered.
- The "saving failed" warning appears on every screen, not only the village: a purchase in the Shop, a
  training at the Army Camp, an upgrade or a research that cannot be written says so where he did it.
- A long toast line shrinks to fit the screen; it used to run off both edges and lose its first and last words.

### Earlier batch (sha 934a60c, asset 909679518, sha256 922dfc27)
- Village: a save that cannot be written is no longer silent. If the game cannot write its save folder
  (unzipped into Program Files, a read-only drive, a full disk) a red banner says "Saving failed - move the
  game to a folder it can write to, or the next launch loses this session" instead of letting him play on and
  lose the whole session at the next launch.

### Earlier batch (sha ba69d55, asset 909410021, sha256 c0ff1707)
- Shop: a crate only sells if the village can store all of it. Buying past the cap used to take the gold
  and then quietly drop the resources the next time Home opened, because the Shop's own ceiling was
  1,000,000 and Home trims to the storage cap on load. A crate that will not fit is greyed out like one you
  cannot afford, and tapping it says "Storage full: 5,000 food won't fit".
- Battle: loot is banked against the player's own storage caps. It used to be clamped to the clone's base
  numbers (150,000 food and wood, 67,500 stone), so a castle with Storehouses - 292,500 food - had every
  raid's haul above 150,000 thrown away on the way home.
- Battle result: the panel reports the loot that actually reached the storages. It used to print the whole
  haul even when the castle could only take part of it, so "+30,239 food" could move the stores by 2,225; a
  line under the chips now says "Storage full - the rest was left behind" when that happens.
- Army Camp: troops keep training while you are on any other screen and while the game is closed. The queue
  only advanced while the Army screen was open, so queueing troops and going back to the village left them
  frozen until you opened that screen again.
- Raid card: "Garrison losses: N infantry" reports what he actually had. A castle holding 41 infantry was
  told it lost 50.
- Village resources keep being produced while the game is closed, up to the storage caps. Farms, mills and
  quarries only advanced while the village screen was drawing.
- Peace treaty: it counts down while the game is closed, like build and research time. The previous build
  claimed this but the treaty was only ticked while the village screen was drawing.
- Village timers keep running while the game is closed: build and University research time is caught up from
  the moment the save was written, and the peace treaty counts down the same way. Before, they only advanced
  while the village screen was drawing, so an upgrade left overnight was exactly where it was left.
- Home: the Keep's upgrade plate quotes the price Upgrade actually charges (400 wood at level 1, not the
  generic 100 / 100 / 50 the building table returns for its type -1).

### Earlier batch (sha 4920a7e, asset 907995400, built from 2 changes after 0b6e62d)
- Wider-than-16:9 windows: the mouse-edge camera pans all the way to the window edge again, on the village
  and in battle. It used to stop at the old 1280 column, so with the window maximised the view froze while
  the cursor was still over open ground.
- Battle on a wide window: a tap in the extra field strip outside the 1280 column now sends troops; before,
  that strip was rejected as "can't send troops there" (proved with a real click at 1920 wide: same tap, 0%
  and no squad before the fix, a squad deployed and 2% after).
- Phone Settings: the save row reads SAVE | EXPORT SAVE | IMPORT SAVE with the label clear of the buttons
  (verified on the emulator, emu_settings_save_label.png).


### Earlier batch (sha b3c5da41, asset 907947184, built from 2 changes after 6413a95)
- Settings: the WINDOW row sits on the same grid as MUSIC and SOUND (its label was indented 20px and its
  button started 60px right of the volume controls), so the three rows read as one column.
- Settings on the phone: the export/import save buttons had no label and floated above the row grid. The row
  now reads SAVE with EXPORT SAVE and IMPORT SAVE inside the same control column as the volume rows.
- Shop: a hero at the top level said MAX three ways at once (Level 5 / 5, a green MAX, and a grey MAXED
  plate). The duplicate green MAX is gone; the plate says it.

### Earlier batch (sha e476b525, asset 907805988, built from 6413a95)
- Attack Log: the row button says "Fight again" and goes to hero select. It said "Replay" but started a new
  battle against a new opponent from a single tap.
- Building panel: an upgrade you cannot buy yet is no longer a green button. At max level it is a grey "Max"
  plate instead of a live "Upgrade" that only says "Already at max level", and an age-locked building shows a
  grey "Age N" plate that does nothing on a tap. The cost line also stops printing a "0" for a resource the
  upgrade does not use ("0 / 0 / 14,500" is now just 14,500 stone).

### Earlier batch (sha 48b63ba7, asset 907622057, built from 066acca)
- Battle: a hero trained at the Hall of Heroes can actually be deployed. The slot used to read NONE forever
  because training never granted the hero, so the ability could not be reached.
- Battle result: the panel no longer prints "+0" for every resource and for gold on a fight that took nothing;
  it says "No loot taken", and a five-figure haul now fits inside the panel instead of running off its edge.
- Army Camp: the King and Sultan rows show the hero's level and "pennants" instead of selling them for food,
  and "King x 0" no longer contradicts a trained hero.

### Earlier batch (sha 74ad2862, asset 907589459, built from b58588e)
- Battle log: the fourth loot chip (gold) is a yellow diamond with a gold bar. It was a purple slab while
  gold is a yellow diamond on every other screen.
- University: the line being studied carries a progress bar along the bottom of its row, instead of only
  its button reading "Finish Ng".
- Loading screen: the ring of swords is 1.7x bigger and sits higher, so the block reads as a loading mark
  instead of a small sword over a 180px gap.

### Earlier batch (sha e877b2b0, asset 907418687, built from 581335c)
- Home: the raid report card ("YOUR CASTLE WAS RAIDED" / "YOUR DEFENCE HELD") opens over a laid-out HUD.
  It used to open before the first frame laid the buttons out, so the whole HUD drew piled into the top-left
  corner, ATTACK and CAMPAIGN clipped at the edge and the NEXT strip over the player's name.
- Raid card: "1 building wrecked - tap it to repair" instead of "1 buildings", and a store the raiders never
  reached is left out instead of reading "Stone -0".
- Battle result: the "Battle ends in:" clock no longer draws behind the result panel (it showed a stranded
  label with its value hidden).
- Home: the toast line sits over the field (y=500) instead of across the resource bars at the top.

### Earlier batch (sha 3f5e48cc, asset 907215416, built from 7acdca4)

- Battle log: the opponent marker is the raider's own hero portrait in a small metal frame. It was a flat
  green tile, which read as a missing texture.
- Army Camp: the training panel keeps its "Army space 109 / 50" bar at the bottom while a troop is training,
  so the panel is no longer half empty; the bar turns red when the army is over capacity.

### Earlier batch (sha cc676347, asset 907196371, built from c04ad3e)
- Campaign: the "clear a level to unlock the next one" line sits inside the panel instead of hanging below it.
- University: the "+5% per level" footer sits inside the list panel instead of floating below it.
- Hero page: "Heroes Selected: n/1" sits inside the scroll's top roll instead of straddling its lower edge.
- Battle log: the opponent marker is a framed emblem tile; it was a flat green square that read as a missing image.

### Earlier batch (sha 5b440186, asset 907073256, built from 4bbbba2)
- Upgrade: the UPGRADE button label fits its plate (20px -> 16px).
- Shop: the Hall of Heroes pennant balance is a chip under the gold purse, same plate and shade.
- Shop: the "You have" stock strip sits inside the panel instead of hanging 30px below it.
- Army Camp: the housing column reads "1 space" / "2 spaces" instead of "+1" / "+2".
- Settings: the volume minus is a drawn bar, so it matches the plus button.

### Earlier batch (sha 61ec6582, asset 906984252, built from 02d9c51)
- Battle: the X now asks "Leave the battle?" before it ends the raid and loses the deployed squads.
- Home: every left-rail caption sits inside its own button. LOG, MOVE and ATTACK used to be captioned above
  the plate, which put LOG under the settings gear and ATTACK under the campaign tent.
- Home: the pennant balance is the shop's light-blue pennant with a "Pennants" caption; it was an unlabelled
  red triangle crowding the peace treaty block.
- Hero page: "Heroes Selected: n/1" is centred on the scroll (it sat 75px right of centre at 16:9).

### Earlier batch (sha 55f7a4ef, asset 906950067, built from a1fdb38)
- Gold can finish a build or upgrade from the building panel ("Finish", one gold per two minutes left); before,
  that button only said "Already under construction".
- The same gold speed-up works on a University study: the running line's button reads "Finish 3g" instead of
  refusing with "One research at a time".
- And on the front of the Army Camp training queue: "Finish now N gold" under the progress bar.

### Earlier batch (sha c438fcb2, asset 906869717, built from 5d0dc88)
- Home: the build button is captioned BUILD like the rest of the rail, and RESEARCH no longer runs onto
  its button's bevel.
- Campaign: a level that holds stars is always replayable, even if the save is missing the clear before it.
- Pennants are drawn the same way everywhere (shop header, hero price, campaign header); before, the
  same currency was a blue diamond, a red triangle and a light-blue flag on three screens.
- Battle: the deploy hint sits clear of the troop bar (it overlapped a selected card at 16:9).
- Upgrade and University: the list sits in a centred column instead of hugging the left edge with a third of
  the screen left empty; the University panel is no longer a mostly empty box.

### Earlier batch (sha 31b08319, asset 906748596, built from ccadca1)
- Locked-hero padlock reads as a padlock (dark disc, shackle, keyhole).
- Title screen PLAY is a gold plate in a bronze bevel, with a slow breath.
- Battle result panel reports troop losses ("Lost: Infantry x3, Archer x1" / "No troops lost" in green).
- Loading screen teaches one control per launch (five tips, rotated by the clock).
- Phone-shaped screens (wider than 16:9): sprite icons no longer drift off their buttons. On the home
  screen the campaign tent, attack swords, builder hammer and currency crowns sat 160px left of them.
- Battle: a tap that sends no squad now marks the spot and says why ("Can't send troops there",
  "No Infantry left to send").
- Build and Upgrade lists draw only the resources a building costs; a zero column (900 / 0 / 0) is gone.
- Objectives progress numbers use thousands commas like the rest of the game (84,142 / 100,000).
- Title screen: the art covers the whole screen on a wide phone; before, a bare strip showed down the right side.
- Army Camp: an over-capacity army shows a red bar with an OVER tag, so "107/50" explains itself.
- Phones wider than 16:9: Shop, Research, Army, Build, Goals and the rest no longer leave a black strip
  down the right side; the ground now fills the screen.

## In the same APK, one more touch fix
- Pinch zoom: letting go of a two-finger pinch no longer lands as a tap, so pinching with a thumb near the
  right rail no longer opens whatever was under the first finger (usually the Shop).

## In the same batch
- Battle camera: on a phone the view used to keep sliding to the edge you last tapped and stay there, because
  the camera followed the last pointer position even with no finger down. It now only moves while you hold.

## In the same APK
- Battle deploy marker: the pulsing yellow preview used to stay parked on the field after the finger came off;
  it now only draws while something is held down.

## Pending in the next batch
- Settings shows the build version ("0.9 2026-12-21") at the bottom of the panel, and the APK finally carries a
  versionCode, so "which build do you have?" has an answer.
