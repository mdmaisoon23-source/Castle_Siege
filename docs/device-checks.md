# What still needs a real phone

This box cannot run an Android emulator (no /dev/kvm, 1.98 GB RAM, and emulator 37.4.4 refuses to
start an image below 2560 MB), so nothing below has been seen running on Android. Each item says what
is proved today and what the phone-side proof would be.

## On the phone, in order (about five minutes)

Install 0.9 2026-12-21r over whatever is on the phone. The save carries over; nothing needs deleting.

1. **It opens.** Tap the icon: the title art comes up, PLAY takes you to the castle. If it closes on
   the icon tap, that is the first thing to know about.
2. **The build is the new one.** Gear on the title (or Settings from the castle): the small line at the
   bottom of the panel must read **0.9 2026-12-21r**. If it reads an older letter, the install did not
   take and nothing else on this list means anything yet.
3. **A new village starts small.** If the phone has no save (or you start again), tap the Farm: it must
   read **Level 1** and cost **400** to upgrade, and the food bar's Max must read about **150,800**. A
   Farm reading Level 7 with an 825,000 cost is 21p or older.
4. **The village looks right.** Buildings sit on their tiles, no black boxes, no missing sprites; the
   resource bars at the top show your numbers and the Peace Treaty counts down.
5. **Touch feels right.** Drag to pan the castle, pinch to zoom in and out, tap a building to open its
   panel, back button goes up a level instead of closing the app.
6. **A raid lands while you are playing.** Leave the castle screen open for a couple of minutes with
   the treaty out: the raid report should come up on its own (this is the fix in 21m; before it, a raid
   only ever arrived when the app was restarted).
7. **Watch a raid back.** On a raid report, tap "Watch replay": the fight plays, and when it ends the
   castle must look exactly as it did before - same buildings, same resources.
8. **A goal pays where you earn it, and trophies move.** Upgrade the Keep once on the castle screen: the
   gold for "Advance the Keep to level 2" should land immediately, with the toast, without leaving the
   screen. Then look at the number beside the crown before and after a campaign win: it should go up by 35
   for a three-star win instead of sitting at 102 for ever.
9. **Import a save.** Settings, IMPORT SAVE, pick a castle.sav you have exported. It should either load
   that village or refuse it cleanly with a message; a crash or a silent nothing is what we need to
   know about.

If any step misbehaves, a screenshot plus which step is enough - the phone's own files and app-kill
behaviour are the parts this box cannot imitate.

## The technical version

1. **The app launches at all.** No arm64 build has ever been run on hardware. Proof needed: it opens
   to the title screen and PLAY reaches the village.
2. **Settings shows the version.** The version string is compiled in (src/game/Version.h) and read back
   from the built APK, but never displayed on a device. In 21r it must read 0.9 2026-12-21r.
3. **The import plumbing.** The gate itself is proved headlessly (docs/import-guard.md), but the
   Android side is not: the picker handing over the URI, the copy to castle.sav.incoming, the JNI call
   `nativeSaveParses` reaching libmain.so, the Toast, and the restart. A wrong JNI wiring would show up
   as a crash or an UnsatisfiedLinkError on the first import, not as a wrong decision.
4. **A lost battle on device.** The card, the battle log and the army agree on the desktop build; the
   same three need to agree on the phone.
5. **Watching a raid back does not damage the village.** Fixed in 21d and proved on the desktop; the
   phone needs one replay and a check that the village is untouched afterwards.
6. **Save recovery.** A torn castle.sav recovers from castle.sav.bak and the bad file is kept as .bad
   on the desktop; the phone's own file system and app-kill behaviour are untested.
7. **Touch input.** Every touch behaviour (tap, drag to pan, pinch to zoom, the back key) was proved on
   an x86_64 emulator with synthetic input and on the desktop with a mouse. A finger on glass has not
   been exercised since.
