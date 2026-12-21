# The import gate, and how it is proved

IMPORT SAVE used to accept any file the picker returned. 21c added a header check ("CastleSiegeSave"
in the first 64 bytes) which is not enough: a truncated or corrupt file that starts with the magic
still got installed, the game then failed to load it, quarantined it as castle.sav.bad and gave the
player a fresh village.

21e replaces the header check with three rules:

1. **Prove before replacing.** `cs::SaveFileParses(path)` (src/engine/Save.cpp) runs the same strict
   parser the game runs at startup - the one LoadGame calls first - but with no recovery and no side
   effects: it never looks at a .bak and never renames anything. The Android side reaches it through
   `nativeSaveParses` (JNI, src/platform/main_sdl.cpp). A file that does not parse is deleted and
   refused with "That file is not a Castle Siege save".
2. **Never overwrite without a way back.** `SaveImport.install` (android/.../SaveImport.java) moves
   the village he has to castle.sav.bak, installs the new file, and then parses it again where the
   game will read it. If that second check fails, or any file operation fails, the new file is
   deleted and castle.sav.bak is put back, so the village is exactly as it was. The .bak is kept on
   success too - it is the fallback the game itself recovers from.
3. **Refusals leave the village byte-identical.** Nothing is written until the file has parsed.

## Proof

The parser is reachable headlessly:

    ./build/CastleSiege --check-save <file>     # prints PASS, exit 0; prints REFUSE, exit 1

    /tmp/v.sav   valid save (54 buildings)                     PASS
    /tmp/t.sav   first 60 bytes of a real save (magic only)    REFUSE
    /tmp/c1.sav  header claims 99 buildings, file has 54       REFUSE
    /tmp/c2.sav  file truncated to 60% of its length           REFUSE

The Java install logic is exercised on the JVM against the REAL parser (the test's checker shells out
to the same `--check-save` binary), with byte-level hashes of the files before and after:

    valid import            OK        dst = imported file, castle.sav.bak = the old village
    truncated header        NOT_A_SAVE  save hash unchanged, temp file gone, no .bak written
    bad building count      NOT_A_SAVE  save hash unchanged, temp file gone, no .bak written
    truncated body          NOT_A_SAVE  save hash unchanged, temp file gone, no .bak written
    parses, then fails in place  FAILED_RESTORED  save hash unchanged (old village put back)

## What is still unproven

The Android plumbing around it: the picker handing over the URI, the copy to castle.sav.incoming, the
JNI call on a device, and the Toast. Those only exist inside the app, and this box cannot run an
Android emulator (no /dev/kvm, 1.98 GB RAM, the emulator demands 2560 MB).
