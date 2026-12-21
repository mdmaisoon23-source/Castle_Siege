package org.instinct.castlesiege;

import android.app.Activity;
import android.content.ContentValues;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.widget.Toast;
import android.view.View;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * SDL entry point. The native game reads "assets/..." and writes "save/..." relative to its
 * working directory, and an APK's assets are not files, so this unpacks the asset folder into
 * the app's files directory once. The native side chdirs there before starting.
 */
public class MainActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        unpackAssets();
        super.onCreate(savedInstanceState);
        goEdgeToEdge();
    }

    @Override
    protected void onResume() {
        super.onResume();
        // SDLActivity re-applies its own system UI flags on resume, so ours has to come after it,
        // and again once the surface exists - that is what actually sticks.
        goEdgeToEdge();
        final View decor = getWindow().getDecorView();
        decor.postDelayed(new Runnable() { public void run() { goEdgeToEdge(); } }, 400);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) goEdgeToEdge();   // the bars come back after a swipe; put them away again
    }

    /**
     * True edge-to-edge: no status bar, no navigation bar, and the game may draw into the
     * display cutout. The bars return on a swipe from an edge (immersive sticky) and are hidden
     * again as soon as the window has focus, which is what every game on the store does.
     */
    private void goEdgeToEdge() {
        final View decor = getWindow().getDecorView();
        decor.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE
              | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
              | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
              | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
              | View.SYSTEM_UI_FLAG_FULLSCREEN
              | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
        }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    // ---------------------------------------------------------------- save file, in and out
    // The village lives in one small file, files/save/castle.sav. Export puts a copy somewhere the
    // player can actually reach (Downloads, or the app's shared folder before Android 10) so they
    // can send it to themselves and keep it; import reads one back through the system file picker
    // and restarts the game on it. No PC, no cable, no permissions prompt.

    private static final int REQ_IMPORT_SAVE = 4711;

    private File saveFile() { return new File(getFilesDir(), "save/castle.sav"); }

    /** Copies the current save out where the player can get at it. Returns a message for the game. */
    public String exportSave() {
        final File src = saveFile();
        if (!src.exists() || src.length() == 0) return "No village to export yet";
        final String name = "castle-siege-" + new SimpleDateFormat("yyyyMMdd-HHmm", Locale.US).format(new Date()) + ".sav";
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                ContentValues v = new ContentValues();
                v.put(MediaStore.Downloads.DISPLAY_NAME, name);
                v.put(MediaStore.Downloads.MIME_TYPE, "text/plain");   // the save is a text file; a real MIME type also makes it show up in file pickers
                v.put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
                Uri uri = getContentResolver().insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
                if (uri == null) return "Could not write to Downloads";
                try (InputStream in = new FileInputStream(src);
                     OutputStream out = getContentResolver().openOutputStream(uri)) {
                    if (out == null) return "Could not write to Downloads";
                    copy(in, out);
                }
                return "Saved to Downloads/" + name;
            }
            File dir = getExternalFilesDir(null);
            if (dir == null) dir = getFilesDir();
            if (!dir.exists() && !dir.mkdirs()) return "Could not write the export";
            File dst = new File(dir, name);
            try (InputStream in = new FileInputStream(src); OutputStream out = new FileOutputStream(dst)) { copy(in, out); }
            return "Saved to app folder/" + name;
        } catch (Exception e) {
            return "Export failed: " + e.getMessage();
        }
    }

    /** Opens the system picker so the player can choose a castle-siege-*.sav to restore. */
    public void importSave() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        startActivityForResult(i, REQ_IMPORT_SAVE);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (request != REQ_IMPORT_SAVE) { super.onActivityResult(request, result, data); return; }
        if (result != Activity.RESULT_OK || data == null || data.getData() == null) return;
        try (InputStream in = getContentResolver().openInputStream(data.getData())) {
            if (in == null) throw new IOException("could not open the file");
            File dst = saveFile();
            File parent = dst.getParentFile();
            if (parent != null && !parent.exists() && !parent.mkdirs()) throw new IOException("mkdirs");
            File tmp = new File(dst.getPath() + ".incoming");
            try (OutputStream out = new FileOutputStream(tmp)) { copy(in, out); }
            // A real save starts with "CastleSiegeSave v<n>". Read a small header before
            // touching the live save, so a mis-tapped file cannot wipe the village.
            if (!looksLikeSave(tmp)) {
                tmp.delete();
                Toast.makeText(this, "That file is not a Castle Siege save", Toast.LENGTH_LONG).show();
                return;
            }
            File bak = new File(dst.getPath() + ".bak");
            if (bak.exists()) bak.delete();
            if (dst.exists() && !dst.delete()) throw new IOException("could not replace the save");
            if (!tmp.renameTo(dst)) throw new IOException("could not install the save");
            Toast.makeText(this, "Village imported, restarting", Toast.LENGTH_LONG).show();
            restartApp();
        } catch (Exception e) {
            Toast.makeText(this, "Import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    // The game reads the save when it starts, so a fresh process is the simplest correct reload.
    private void restartApp() {
        final Intent i = new Intent(this, MainActivity.class);
        i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        startActivity(i);
        android.os.Process.killProcess(android.os.Process.myPid());
    }

    // Case-insensitive check for the save's magic word in the first 64 bytes.
    private static boolean looksLikeSave(File f) {
        byte[] head = new byte[64];
        int got = 0;
        try (InputStream in = new FileInputStream(f)) {
            int n;
            while (got < head.length && (n = in.read(head, got, head.length - got)) > 0) got += n;
        } catch (Exception e) {
            return false;
        }
        if (got <= 0) return false;
        String s = new String(head, 0, got, java.nio.charset.StandardCharsets.ISO_8859_1)
                .toLowerCase(java.util.Locale.ROOT);
        return s.contains("castlesiege");
    }

    private static void copy(InputStream in, OutputStream out) throws IOException {
        final byte[] buf = new byte[8192];
        int n;
        while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
    }

    private void unpackAssets() {
        // aapt2 packs the asset folder's contents at the APK root, so every top-level entry
        // belongs under files/assets/, which is where the native side looks.
        final File root = new File(getFilesDir(), "assets");
        try {
            final String[] top = getAssets().list("");
            if (top == null) return;
            for (String name : top) {
                final File dest = name.equals("assets") ? root : new File(root, name);
                copyDir(name, dest);
            }
        } catch (IOException e) {
            // The game draws placeholders when art is missing, so a failed unpack is not fatal.
        }
    }

    private void copyDir(String assetPath, File dest) throws IOException {
        final String[] names = getAssets().list(assetPath);
        if (names == null || names.length == 0) { copyFile(assetPath, dest); return; }
        if (!dest.exists() && !dest.mkdirs()) throw new IOException("mkdirs " + dest);
        for (String n : names) copyDir(assetPath + "/" + n, new File(dest, n));
    }

    private void copyFile(String assetPath, File dest) throws IOException {
        if (dest.exists() && dest.length() > 0) return;   // already unpacked on an earlier launch
        final File parent = dest.getParentFile();
        if (parent != null && !parent.exists() && !parent.mkdirs()) throw new IOException("mkdirs " + parent);
        try (InputStream in = getAssets().open(assetPath); OutputStream out = new FileOutputStream(dest)) {
            final byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
        }
    }
}
