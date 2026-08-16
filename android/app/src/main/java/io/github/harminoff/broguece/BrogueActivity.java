package io.github.harminoff.broguece;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Rect;
import android.os.Bundle;
import android.system.Os;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.DataOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;

/** Android host for the unmodified Brogue game loop. */
public final class BrogueActivity extends SDLActivity {
    private static final String TAG = "BrogueCE";
    private static final String CONTENT_VERSION = "broguece-1";

    private static native void nativeSetSafeInsets(int left, int top, int right, int bottom,
                                                   int[] cutoutRects, float density);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        installPackagedContent();
        File dataRoot = new File(getFilesDir(), "data/" + CONTENT_VERSION);
        File userRoot = new File(getFilesDir(), "user");
        if (!userRoot.exists() && !userRoot.mkdirs()) {
            throw new IllegalStateException("Unable to create Brogue user directory");
        }
        try {
            Os.setenv("BROGUE_DATA_DIR", dataRoot.getAbsolutePath(), true);
            Os.setenv("BROGUE_USER_DIR", userRoot.getAbsolutePath(), true);
        } catch (android.system.ErrnoException error) {
            throw new IllegalStateException("Unable to configure Brogue storage", error);
        }

        super.onCreate(savedInstanceState);
        configureEdgeToEdgeWindow();
        getWindow().getDecorView().setOnApplyWindowInsetsListener((view, insets) -> {
            int left = 0, top = 0, right = 0, bottom = 0;
            int[] cutouts = new int[0];
            if (android.os.Build.VERSION.SDK_INT >= 30) {
                /* The window is explicitly allowed to render edge-to-edge.  A
                 * display cutout is therefore not a global padding inset: in
                 * landscape it can be a large strip on the short edge and
                 * treating it as padding letterboxes the whole SDL canvas.
                 * Keep only currently-visible system bars here and pass the
                 * cutout geometry separately so the native layout can avoid
                 * the notch locally (without throwing away the usable width). */
                android.graphics.Insets bars = insets.getInsets(
                        WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars()
                                | WindowInsets.Type.captionBar());
                left = bars.left;
                top = bars.top;
                right = bars.right;
                bottom = bars.bottom;
                cutouts = findDisplayCutouts(insets.getDisplayCutout());
            } else if (android.os.Build.VERSION.SDK_INT >= 28) {
                DisplayCutout cutout = insets.getDisplayCutout();
                /* Match the API 30+ policy: cutout bounds are metadata for
                 * local avoidance, not padding for the entire game surface. */
                left = insets.getSystemWindowInsetLeft();
                top = insets.getSystemWindowInsetTop();
                right = insets.getSystemWindowInsetRight();
                bottom = insets.getSystemWindowInsetBottom();
                cutouts = findDisplayCutouts(cutout);
            } else {
                left = insets.getSystemWindowInsetLeft();
                top = insets.getSystemWindowInsetTop();
                right = insets.getSystemWindowInsetRight();
                bottom = insets.getSystemWindowInsetBottom();
            }
            try {
                nativeSetSafeInsets(left, top, right, bottom, cutouts,
                        getResources().getDisplayMetrics().density);
            } catch (UnsatisfiedLinkError ignored) {
                Log.d(TAG, "Native layout is not ready for insets yet");
            }
            return insets;
        });
        getWindow().getDecorView().requestApplyInsets();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            /* SDL re-applies its immersive flags when focus returns.  Reapply
             * the cutout policy after that hand-off so a rotation or transient
             * system-bar reveal cannot put the canvas back into letterbox mode. */
            configureEdgeToEdgeWindow();
            getWindow().getDecorView().requestApplyInsets();
        }
    }

    private void configureEdgeToEdgeWindow() {
        /* SDL's fullscreen command is asynchronous.  Set the immersive flags
         * here as well so the first frame (and every focus return) does not
         * briefly restore the 149 px status bar / navigation bar and shrink
         * the landscape action column. */
        if (android.os.Build.VERSION.SDK_INT >= 19) {
            int flags = View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE;
            getWindow().getDecorView().setSystemUiVisibility(flags);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
        }
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
        }
        if (android.os.Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams attributes = getWindow().getAttributes();
            attributes.layoutInDisplayCutoutMode = android.os.Build.VERSION.SDK_INT >= 30
                    ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
                    : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(attributes);
        }
    }

    private int[] findDisplayCutouts(DisplayCutout cutout) {
        if (cutout == null) return new int[0];
        int count = 0;
        for (Rect bounds : cutout.getBoundingRects()) if (!bounds.isEmpty()) count++;
        int[] result = new int[count * 4];
        int index = 0;
        for (Rect bounds : cutout.getBoundingRects()) {
            if (bounds.isEmpty()) continue;
            result[index++] = bounds.left;
            result[index++] = bounds.top;
            result[index++] = bounds.right;
            result[index++] = bounds.bottom;
        }
        return result;
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    /** Keep Android Back inside Brogue's modal/event state machine. */
    @Override
    public void onBackPressed() {
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_BACK);
    }

    private void installPackagedContent() {
        File root = new File(getFilesDir(), "data/" + CONTENT_VERSION);
        File marker = new File(root, "content-version.txt");
        if (marker.isFile()
                && new File(root, "assets/tiles.bmp").isFile()
                && new File(root, "assets/tiles-174a.bmp").isFile()
                && new File(root, "assets/oryx-gui-font.bmp").isFile()
                && new File(root, "assets/audio/bkg_intro.wav").isFile()
                && new File(root, "assets/audio/usr_button.wav").isFile()) return;
        if (!root.exists() && !root.mkdirs()) {
            throw new IllegalStateException("Could not create content directory " + root);
        }
        try {
            copyAssetTree("", root);
            convertBitmap(new File(root, "assets/tiles.png"), new File(root, "assets/tiles.bmp"));
            convertBitmap(new File(root, "assets/tiles-174a.png"), new File(root, "assets/tiles-174a.bmp"));
            convertBitmap(new File(root, "assets/icon.png"), new File(root, "assets/icon.bmp"));
            try (FileOutputStream markerOut = new FileOutputStream(marker)) {
                markerOut.write((CONTENT_VERSION + "\n").getBytes("UTF-8"));
            }
        } catch (IOException error) {
            throw new IllegalStateException("Could not install Brogue content", error);
        }
    }

    private void copyAssetTree(String assetPath, File destination) throws IOException {
        String[] entries = getAssets().list(assetPath);
        if (entries != null && entries.length > 0) {
            if (!destination.exists() && !destination.mkdirs()) throw new IOException("Could not create " + destination);
            for (String entry : entries) {
                String child = assetPath.isEmpty() ? entry : assetPath + "/" + entry;
                copyAssetTree(child, new File(destination, entry));
            }
            return;
        }
        try (InputStream input = getAssets().open(assetPath);
             FileOutputStream output = new FileOutputStream(destination)) {
            byte[] buffer = new byte[64 * 1024];
            int count;
            while ((count = input.read(buffer)) >= 0) output.write(buffer, 0, count);
        }
    }

    /* SDL2 has a BMP loader on Android; this converts the packaged PNG once
       into a 32-bit BGRA BMP in app-private storage, preserving tile alpha. */
    private static void convertBitmap(File source, File destination) throws IOException {
        if (destination.isFile()) return;
        Bitmap bitmap = BitmapFactory.decodeFile(source.getAbsolutePath());
        if (bitmap == null) throw new IOException("Could not decode " + source);
        Bitmap argb = bitmap.getConfig() == Bitmap.Config.ARGB_8888
                ? bitmap : bitmap.copy(Bitmap.Config.ARGB_8888, false);
        int width = argb.getWidth(), height = argb.getHeight();
        int rowBytes = width * 4;
        try (DataOutputStream output = new DataOutputStream(new FileOutputStream(destination))) {
            writeLe16(output, 0x4d42);
            writeLe32(output, 54 + rowBytes * height);
            writeLe32(output, 0);
            writeLe32(output, 54);
            writeLe32(output, 40);
            writeLe32(output, width);
            writeLe32(output, -height);
            writeLe16(output, 1);
            writeLe16(output, 32);
            writeLe32(output, 0);
            writeLe32(output, rowBytes * height);
            writeLe32(output, 2835);
            writeLe32(output, 2835);
            writeLe32(output, 0);
            writeLe32(output, 0);
            int[] pixels = new int[width];
            byte[] row = new byte[rowBytes];
            for (int y = 0; y < height; y++) {
                argb.getPixels(pixels, 0, width, 0, y, width, 1);
                int at = 0;
                for (int x = 0; x < width; x++) {
                    int pixel = pixels[x];
                    row[at++] = (byte)(pixel & 0xff);
                    row[at++] = (byte)((pixel >>> 8) & 0xff);
                    row[at++] = (byte)((pixel >>> 16) & 0xff);
                    row[at++] = (byte)((pixel >>> 24) & 0xff);
                }
                while (at < row.length) row[at++] = 0;
                output.write(row);
            }
        } finally {
            if (argb != bitmap) argb.recycle();
            bitmap.recycle();
        }
    }

    private static void writeLe16(DataOutputStream output, int value) throws IOException {
        output.write(value & 0xff);
        output.write((value >>> 8) & 0xff);
    }

    private static void writeLe32(DataOutputStream output, int value) throws IOException {
        output.write(value & 0xff);
        output.write((value >>> 8) & 0xff);
        output.write((value >>> 16) & 0xff);
        output.write((value >>> 24) & 0xff);
    }
}
