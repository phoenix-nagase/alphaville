package io.github.phoenix_nagase.alphaville;

import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.util.Log;
import android.view.Display;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * The game: SDL's activity, in a process of its own (":game", AndroidManifest.xml), started by
 * DiscActivity with the image's files, and ended with that process, so that each run of the game
 * starts as a fresh program does (docs/android.md). It gives the game the files as descriptors it
 * opened (--disc-fd NAME=FD, src/platform/android.c) and tells DiscActivity how the game ended.
 */
public class GameActivity extends SDLActivity {
    private static final String TAG = "alphaville";

    static final String EXTRA_URIS = "uris";
    static final String EXTRA_REFUSED = "refused";
    /** The result when the game refused the image: EXTRA_REFUSED says why. */
    static final int RESULT_REFUSED = RESULT_FIRST_USER;

    /** Open for as long as the game runs: the game reads the image through their descriptors. */
    private final List<ParcelFileDescriptor> files = new ArrayList<>();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // the game ended by itself, unless it says otherwise (discRefused) or its process dies
        setResult(RESULT_OK);
        preferFastestRefresh();
        super.onCreate(savedInstanceState);
    }

    /**
     * The display's fastest refresh rate at its current size, where it has more than one (90 or 120 Hz):
     * Android otherwise often keeps an application at 60, and framerate=display draws at the display's.
     */
    private void preferFastestRefresh() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.M)
            return;
        Display display = getWindowManager().getDefaultDisplay();
        Display.Mode current = display.getMode();
        Display.Mode best = current;
        for (Display.Mode m : display.getSupportedModes()) {
            if (m.getPhysicalWidth() == current.getPhysicalWidth() && m.getPhysicalHeight() == current.getPhysicalHeight()
                    && m.getRefreshRate() > best.getRefreshRate())
                best = m;
        }
        WindowManager.LayoutParams params = getWindow().getAttributes();
        params.preferredDisplayModeId = best.getModeId();
        getWindow().setAttributes(params);
        Log.i(TAG, "display mode " + best.getPhysicalWidth() + "x" + best.getPhysicalHeight() + " at "
                + best.getRefreshRate() + " Hz");
    }

    @Override
    protected String[] getLibraries() {
        // libmain.so loads the game's library itself (android_loader.c)
        return new String[] { "SDL2", "main" };
    }

    /** Called in SDL's thread before the game starts: the image's files opened, and named to it. */
    @Override
    protected String[] getArguments() {
        Intent intent = getIntent();
        List<Uri> uris = Disc.urisOfExtra(intent == null ? null : intent.getStringExtra(EXTRA_URIS));
        Disc disc = Disc.of(getContentResolver(), uris);
        List<String> args = new ArrayList<>();
        int main = disc.main();
        for (int i = 0; i < disc.uris.size(); i++) {
            try {
                ParcelFileDescriptor pfd = getContentResolver().openFileDescriptor(disc.uris.get(i), "r");
                if (pfd == null)
                    continue;
                files.add(pfd);
                args.add("--disc-fd");
                args.add(disc.names.get(i) + "=" + pfd.getFd());
            } catch (IOException | SecurityException | IllegalArgumentException e) {
                Log.e(TAG, "cannot open " + disc.names.get(i) + ": " + e);
            }
        }
        if (main >= 0) {
            args.add("--disc");
            args.add(disc.names.get(main));
        }
        return args.toArray(new String[0]);
    }

    /** Called by the game (src/platform/android.c), in its thread, when it refuses the image. */
    @SuppressWarnings("unused")
    public void discRefused(byte[] why) {
        Intent data = new Intent();
        data.putExtra(EXTRA_REFUSED, new String(why, StandardCharsets.UTF_8));
        setResult(RESULT_REFUSED, data);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        for (ParcelFileDescriptor pfd : files) {
            try {
                pfd.close();
            } catch (IOException e) {
                // closing
            }
        }
        files.clear();
        // The game's process ends with it: the game's C keeps its state in its own memory, which a
        // second run in the same process would find as the first left it.
        if (isFinishing())
            System.exit(0);
    }
}
