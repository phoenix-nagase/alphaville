package io.github.phoenix_nagase.alphaville;

import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.util.Log;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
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
    /**
     * A debuggable APK's switches for the game, from adb (am start -n .../.DiscActivity --es args
     * "--mission 15 --fly"), separated by spaces: a development build's (docs/android.md)
     */
    static final String EXTRA_ARGS = "args";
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
     * Android otherwise often keeps an application at 60, and framerate=interpolation draws at the display's.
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
        String more = intent == null ? null : intent.getStringExtra(EXTRA_ARGS);
        if (more != null && (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) {
            for (String a : more.trim().split("\\s+"))
                if (!a.isEmpty())
                    args.add(a);
            Log.i(TAG, "switches from the intent: " + more);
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

    /**
     * The system's Back (a handheld's back button, the back gesture, a remote's) opens and closes the
     * settings menu: the game is given it as SDL_SCANCODE_AC_BACK (src/platform/input.c), and it never
     * ends the game. SDL's activity gives a Back from a game controller to the game as the controller's
     * back button, which is its Select: so a controller with a Select of its own (KEYCODE_BUTTON_SELECT)
     * has its Back sent as the system's here, and one without keeps it as its Select.
     */
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK && !SDLActivity.mBrokenLibraries && isSystemBack(event)) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                Log.i(TAG, "back: the settings menu");
                SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_BACK);
            } else if (event.getAction() == KeyEvent.ACTION_UP) {
                SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_BACK);
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    private static boolean isSystemBack(KeyEvent event) {
        InputDevice device = event.getDevice();
        if (device == null || device.isVirtual())
            return true; // the gesture, the navigation bar's button
        int sources = device.getSources();
        if ((sources & InputDevice.SOURCE_MOUSE) == InputDevice.SOURCE_MOUSE)
            return false; // a mouse's back button: SDL's activity ignores it
        boolean controller = (sources & InputDevice.SOURCE_CLASS_JOYSTICK) != 0
                || (sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD;
        if (!controller)
            return true;
        boolean[] has = device.hasKeys(KeyEvent.KEYCODE_BUTTON_SELECT);
        return has.length > 0 && has[0];
    }

    /** A Back the system gives as a call rather than a key: the same, and the game goes on. */
    @Override
    public void onBackPressed() {
        if (SDLActivity.mBrokenLibraries) {
            super.onBackPressed();
            return;
        }
        Log.i(TAG, "back: the settings menu");
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_BACK);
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
