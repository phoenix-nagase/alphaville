package io.github.phoenix_nagase.alphaville;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * The first screen (docs/android.md): the disc image, chosen once through the system's document
 * picker and remembered, then the game started with it (GameActivity). Shown again when the game
 * refused the image, with why, or when it stopped unexpectedly, with its log to send.
 */
public class DiscActivity extends Activity {
    private static final String TAG = "alphaville";
    private static final int CHOOSE = 1;
    private static final int PLAY = 2;
    private static final String STATE_SHOWN = "shown";
    private static final String STATE_MESSAGE = "message";
    private static final String STATE_TROUBLE = "trouble";

    private TextView message;
    private TextView chosen;
    private Button play;
    private Button share;
    /** Whether this screen was shown rather than passed through to the game; what it says. */
    private boolean shown;
    private String shownText = "";
    private boolean shownTrouble;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // started again from the launcher while the game runs, in a task of its own making: the game
        // is brought back instead (a second game in the game's process cannot run)
        Intent started = getIntent();
        if (!isTaskRoot() && started != null && Intent.ACTION_MAIN.equals(started.getAction())
                && started.hasCategory(Intent.CATEGORY_LAUNCHER)) {
            finish();
            return;
        }
        build();
        if (savedInstanceState != null) {
            // made again (the system's choice): as it was
            shown = savedInstanceState.getBoolean(STATE_SHOWN);
            show(savedInstanceState.getString(STATE_MESSAGE, ""), savedInstanceState.getBoolean(STATE_TROUBLE));
            shown = savedInstanceState.getBoolean(STATE_SHOWN);
            return;
        }
        Disc disc = Disc.remembered(this);
        if (disc.isEmpty())
            show(getString(R.string.choose_first), false);
        else
            play(disc);
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putBoolean(STATE_SHOWN, shown);
        state.putString(STATE_MESSAGE, shownText);
        state.putBoolean(STATE_TROUBLE, shownTrouble);
    }

    private int dp(int n) {
        return (int)TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, n, getResources().getDisplayMetrics());
    }

    private void build() {
        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(dp(24), dp(24), dp(24), dp(24));
        column.setGravity(Gravity.CENTER_HORIZONTAL);

        TextView title = new TextView(this);
        title.setText(R.string.app_name);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 28);
        column.addView(title);

        message = new TextView(this);
        message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        message.setPadding(0, dp(16), 0, dp(16));
        column.addView(message);

        chosen = new TextView(this);
        chosen.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
        chosen.setPadding(0, 0, 0, dp(16));
        column.addView(chosen);

        Button choose = new Button(this);
        choose.setText(R.string.choose);
        choose.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                choose();
            }
        });
        column.addView(choose);

        play = new Button(this);
        play.setText(R.string.play);
        play.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                Disc disc = Disc.remembered(DiscActivity.this);
                if (!disc.isEmpty())
                    play(disc);
            }
        });
        column.addView(play);

        share = new Button(this);
        share.setText(R.string.share_log);
        share.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                shareLog();
            }
        });
        column.addView(share);

        ScrollView scroll = new ScrollView(this);
        scroll.addView(column);
        setContentView(scroll);
    }

    /** This screen, saying text; the log's button where something went wrong. */
    private void show(String text, boolean trouble) {
        shown = true;
        shownText = text;
        shownTrouble = trouble;
        message.setText(text);
        // in the log too (tests/android_smoke.py reads it where the screen cannot be read)
        Log.i(TAG, "first screen: " + text.replace('\n', ' '));
        Disc disc = Disc.remembered(this);
        StringBuilder names = new StringBuilder();
        for (String n : disc.names)
            names.append(names.length() == 0 ? "" : ", ").append(n);
        chosen.setText(disc.isEmpty() ? "" : getString(R.string.chosen, names.toString()));
        play.setVisibility(disc.isEmpty() ? View.GONE : View.VISIBLE);
        share.setVisibility(trouble && log().exists() ? View.VISIBLE : View.GONE);
    }

    private void choose() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        // a disc image has no MIME type of its own that providers agree on
        intent.setType("*/*");
        intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        try {
            startActivityForResult(intent, CHOOSE);
        } catch (ActivityNotFoundException e) {
            show(getString(R.string.no_picker), false);
        }
    }

    private void play(Disc disc) {
        Intent intent = new Intent(this, GameActivity.class);
        intent.putExtra(GameActivity.EXTRA_URIS, disc.toExtra());
        // a debuggable APK's switches, given to this screen by adb: passed on to the game
        Intent started = getIntent();
        if (started != null && started.hasExtra(GameActivity.EXTRA_ARGS))
            intent.putExtra(GameActivity.EXTRA_ARGS, started.getStringExtra(GameActivity.EXTRA_ARGS));
        startActivityForResult(intent, PLAY);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == CHOOSE) {
            if (result != RESULT_OK || data == null)
                return;
            List<Uri> uris = new ArrayList<>();
            ClipData clip = data.getClipData();
            if (clip != null) {
                for (int i = 0; i < clip.getItemCount(); i++)
                    uris.add(clip.getItemAt(i).getUri());
            } else if (data.getData() != null) {
                uris.add(data.getData());
            }
            List<Uri> kept = new ArrayList<>();
            for (Uri u : uris) {
                try {
                    getContentResolver().takePersistableUriPermission(u, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    kept.add(u);
                } catch (SecurityException e) {
                    // a provider that grants it for now only: read now, asked for again next time
                    Log.w(TAG, "no lasting permission for " + u + ": " + e);
                    kept.add(u);
                }
            }
            Disc disc = Disc.of(getContentResolver(), kept);
            int main = disc.main();
            if (main < 0) {
                show(getString(R.string.choose_first), false);
                return;
            }
            disc.remember(this);
            play(disc);
        } else if (request == PLAY) {
            if (result == RESULT_OK) {
                // the game ended: so does the application, unless this screen was being shown
                if (!shown)
                    finish();
                else
                    show(getString(R.string.choose_first), false);
            } else if (result == GameActivity.RESULT_REFUSED) {
                String why = data != null ? data.getStringExtra(GameActivity.EXTRA_REFUSED) : null;
                Disc.forget(this);
                show(getString(R.string.refused, why != null ? why : ""), false);
            } else {
                show(getString(R.string.stopped), true);
            }
        }
    }

    /** The game's log (src/platform/log.c, in the app's external folder, src/platform/prefs.c). */
    private File log() {
        File dir = getExternalFilesDir(null);
        return new File(dir != null ? dir : getFilesDir(), "Alphaville.log");
    }

    /** The log's last part as text, to send as the player chooses (a mail, a message, a note). */
    private void shareLog() {
        File f = log();
        String text;
        try (RandomAccessFile in = new RandomAccessFile(f, "r")) {
            long n = in.length();
            long from = Math.max(0, n - 64 * 1024);
            byte[] bytes = new byte[(int)(n - from)];
            in.seek(from);
            in.readFully(bytes);
            text = new String(bytes, StandardCharsets.UTF_8);
        } catch (IOException e) {
            text = "(" + f + ": " + e + ")";
        }
        Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("text/plain");
        send.putExtra(Intent.EXTRA_SUBJECT, "Alphaville.log");
        send.putExtra(Intent.EXTRA_TEXT, text);
        startActivity(Intent.createChooser(send, getString(R.string.share_log)));
    }
}
