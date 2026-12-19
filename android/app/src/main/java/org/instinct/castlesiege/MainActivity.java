package org.instinct.castlesiege;

import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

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
