package org.instinct.castlesiege;

import java.io.File;

/**
 * Installs an imported save file, but only after the game's own loader has agreed it can read it,
 * and never without a way back: the village he had is kept as castle.sav.bak until the new file has
 * been proved loadable in place. Plain java.io only, so the whole decision can be exercised outside
 * Android (see docs/import-guard.md).
 */
final class SaveImport {

    /** Asks the game's parser whether it could load that file. Implemented over JNI on the phone. */
    interface Checker {
        boolean parses(String path);
    }

    enum Result {
        /** The imported save is installed and loadable; the previous village is at castle.sav.bak. */
        OK,
        /** The file is not a save this build can load. Nothing was touched. */
        NOT_A_SAVE,
        /** It parsed before install but not in place; the previous village has been put back. */
        FAILED_RESTORED,
        /** Something went wrong with the files; the previous village has been put back. */
        IO_ERROR
    }

    private SaveImport() {}

    static Result install(File incoming, File dst, Checker checker) {
        if (incoming == null || !incoming.isFile()) return Result.IO_ERROR;
        // 1. Prove the file before anything is replaced.
        if (!checker.parses(incoming.getPath())) {
            incoming.delete();
            return Result.NOT_A_SAVE;
        }
        final File bak = new File(dst.getPath() + ".bak");
        final boolean hadSave = dst.isFile();
        boolean backedUp = false;
        try {
            // 2. Keep the village he has, as the fallback the game itself recovers from.
            if (hadSave) {
                if (bak.exists() && !bak.delete()) return Result.IO_ERROR;
                if (!dst.renameTo(bak)) return Result.IO_ERROR;
                backedUp = true;
            }
            if (!incoming.renameTo(dst)) {
                if (backedUp && !dst.exists()) bak.renameTo(dst);
                return Result.IO_ERROR;
            }
            // 3. Prove it again where the game will actually read it, and undo if it does not.
            if (!checker.parses(dst.getPath())) {
                dst.delete();
                if (backedUp) bak.renameTo(dst);
                return Result.FAILED_RESTORED;
            }
            return Result.OK;
        } catch (Exception e) {
            if (dst.exists()) dst.delete();
            if (backedUp && !dst.exists()) bak.renameTo(dst);
            return Result.IO_ERROR;
        }
    }
}
