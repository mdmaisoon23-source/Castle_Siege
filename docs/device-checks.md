# What still needs a real phone

This box cannot run an Android emulator (no /dev/kvm, 1.98 GB RAM, and emulator 37.4.4 refuses to
start an image below 2560 MB), so nothing below has been seen running on Android. Each item says what
is proved today and what the phone-side proof would be.

1. **The app launches at all.** No arm64 build has ever been run on hardware. Proof needed: it opens
   to the title screen and PLAY reaches the village.
2. **Settings shows the version.** The version string is compiled in (src/game/Version.h) and read back
   from the built APK, but never displayed on a device.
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
