# Driving the game headlessly on this box

The desktop build is the only way to exercise the game here: the box has two cores, 1.98 GB of RAM
and no /dev/kvm, and the Android emulator refuses to start below 2560 MB of guest RAM, so an
emulator run is not possible. Everything below was used to prove the 21d replay fix and to check
save recovery, the shop and the upgrade screen.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2

Run under a virtual display; start Xvfb in the same shell call as the game or it dies with the call:

    (Xvfb :110 -screen 0 2000x820x24 >/dev/null 2>&1 &); sleep 2
    DISPLAY=:110 CS_TEST_CLICKS="10:795,642|300:1376,545" CS_SHOT=/tmp/a.ppm CS_SHOT_FRAME=430 \
      CS_WINDOW=1600x720 timeout 80 ./build/CastleSiege > /tmp/a.log 2>&1
    ffmpeg -y -loglevel error -i /tmp/a.ppm /downloads/a.png

Coordinates are window pixels in a 1600x720 window (the canvas is 1280x720, so the image is 1599 px
wide; a click on an image pixel at (x,y) is (x*1600/1599, y*720/718)):

- PLAY on the title screen: 795,642. Nothing else works until the title is dismissed.
- Home right column: GOALS 1376,227 / RESEARCH 1376,340 / SHOP 1376,456 / UPGRADE 1376,545 / BUILD 1376,650
- Home left column: LOG 216,240 / MOVE 216,375 / CAMPAIGN 216,480 / ATTACK 216,660; back arrow 216,55
- Shop: Food Crate BUY 959,183, Wood Crate 959,237, Stone Crate 959,290, Builder's Bundle 959,343,
  Stone Pile 959,396, Merchant's Cart 959,448; King TRAIN 963,519, Sultan TRAIN 963,571
- Upgrade list: UPGRADE buttons at x 1134, rows at y 180, 231, 282, 333, 384, 435, 486, 537, 588, 627

Useful hooks: CS_TEST_CLICKS="frame:px,py|...", CS_SHOT + CS_SHOT_FRAME, CS_WINDOW, CS_TEST_LEVEL,
CS_TEST_REPLAY (opens the Defense Log replay of raid 0), CS_TEST_RAID=held|lost, CS_SIM_STEPS,
CS_SHOT_HOLD, CS_TEST_SELECT_TYPE, CS_DEBUG_UPGRADE.

Loading takes about 200 frames before Home is interactive, so put the first click at frame 300 or
later and shoot well after that.

Save file: save/castle.sav, text, `CastleSiegeSave v2` header. Building lines are
`building gx gy level flip type remaining total is_upgrade damaged`. A torn save is recovered from
castle.sav.bak and the bad file is kept as castle.sav.bad; with both files corrupt the player gets a
fresh village and the bad file is still kept.

Gold and resource figures move while the game runs (villagers produce, raids take), so a purchase or
an upgrade cost can only be judged by diffing the save around a controlled change, never by a single
reading.

Toast timing: a click presses on frame f and releases on f+6, and the build renders well under 60 fps on
this box, so a toast that lasts 2.2 s is already gone by frame 95. Shoot 8-12 frames after the release
(CS_SHOT_FRAME=f+10) or the message you are trying to photograph will not be there - the first two
over-capacity shots came back clean for exactly this reason.

CS_TEST_CLICKS syntax is `frame:px,py|frame:px,py`. The first number is the frame, so `"f:988,189"` means
frame 0 and never fires; write `"60:988,189"` for a press on frame 60.

Army Camp: row TRAIN buttons at x 988, rows at y 189, 245, 301, 357, 413 (Infantry, Archer, Cavalry,
Templar, Catapult), then Crossbowman 525 and Battering Ram 581. King and Sultan have no TRAIN - they read
TRAIN IN SHOP. CS_DEBUG_CAP=1 prints "[camp] capacity N (floor .., keep .., barracks .., archery .., stable ..)".

## A whole PvP attack, headlessly (proved 21:49)

The Home ATTACK button is reachable with clicks alone; no touch drag is needed to deploy.

    DISPLAY=:N CS_WINDOW=1600x720 CS_SHOT_SCENE=home CS_SIM_STEPS=6 \
      CS_TEST_CLICKS="200:238,650|320:800,655|380:320,560|410:380,600|440:250,480|470:1300,600|500:1350,500|530:1250,400" \
      CS_SHOT=/tmp/pvp.ppm CS_SHOT_FRAME=900 timeout 100 ./build/CastleSiege

- Home ATTACK is window 238,650; the hero screen's Battle! is 800,655; each later click is a deploy tap on
  open ground outside the walls (press sets dragOK_, release deploys the selected squad, and the slot
  selected at battle start is Infantry). Squads are 9/8/6/1 per tap, and the 0.28 s deploy gap means
  clicks ~30 frames apart never collide.
- **Do not click before frame ~150 on the Home screen**: the first frames are still starting up and the
  release is lost. 200 is safe. The hero screen also ignores clicks until it has been up 0.4 s.
- CS_SIM_STEPS=6 runs the 4m40s clock out in about 500 frames, which is what makes a full fight fit in
  one bash call.
- The run that proved it: VICTORY, 3 stars, 100% destruction, "Storage full - the rest was left behind",
  +179 gold, "No troops lost"; the save moved gold 646 -> 825 and trophies 102 -> 137, the army was
  untouched, and battlelog.txt gained `1 100 3 35 3016 <when> VagueCrib69147 ... 179` - the same 35
  trophies and 179 gold the card showed.
