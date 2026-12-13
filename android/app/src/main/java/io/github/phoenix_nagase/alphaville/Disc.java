package io.github.phoenix_nagase.alphaville;

import android.content.ContentResolver;
import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * The disc image the player chose through the system's document picker: its files' content URIs,
 * remembered with the permission to read them taken for good, and their names (docs/android.md).
 * A .cue is chosen with its .bin; a .bin, .iso or .chd alone.
 */
final class Disc {
    private static final String PREFS = "disc";
    private static final String KEY_COUNT = "count";
    private static final String KEY_URI = "uri";

    final List<Uri> uris = new ArrayList<>();
    final List<String> names = new ArrayList<>();

    /** The file the game opens: the cue sheet if there is one, else the first image. */
    int main() {
        for (int i = 0; i < names.size(); i++) {
            if (names.get(i).toLowerCase(Locale.ROOT).endsWith(".cue"))
                return i;
        }
        for (int i = 0; i < names.size(); i++) {
            String n = names.get(i).toLowerCase(Locale.ROOT);
            if (n.endsWith(".chd") || n.endsWith(".bin") || n.endsWith(".iso") || n.endsWith(".img"))
                return i;
        }
        return names.isEmpty() ? -1 : 0;
    }

    boolean isEmpty() {
        return uris.isEmpty();
    }

    /** A file's name as its provider gives it, or the URI's last part. */
    static String nameOf(ContentResolver resolver, Uri uri) {
        String name = null;
        try (Cursor c = resolver.query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst())
                name = c.getString(0);
        } catch (RuntimeException e) {
            name = null;
        }
        if (name == null || name.isEmpty()) {
            name = uri.getLastPathSegment();
            if (name == null)
                name = "image";
            int slash = name.lastIndexOf('/');
            if (slash >= 0)
                name = name.substring(slash + 1);
        }
        // the game takes the name as a path: no folders in it
        return name.replace('/', '_');
    }

    static Disc of(ContentResolver resolver, List<Uri> uris) {
        Disc d = new Disc();
        for (Uri u : uris) {
            d.uris.add(u);
            d.names.add(nameOf(resolver, u));
        }
        return d;
    }

    /** The one remembered, empty if none. */
    static Disc remembered(Context context) {
        SharedPreferences p = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        List<Uri> uris = new ArrayList<>();
        int n = p.getInt(KEY_COUNT, 0);
        for (int i = 0; i < n; i++) {
            String s = p.getString(KEY_URI + i, null);
            if (s != null && !s.trim().isEmpty())
                uris.add(Uri.parse(s.trim()));
        }
        return of(context.getContentResolver(), uris);
    }

    void remember(Context context) {
        SharedPreferences.Editor e = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().clear();
        e.putInt(KEY_COUNT, uris.size());
        for (int i = 0; i < uris.size(); i++)
            e.putString(KEY_URI + i, uris.get(i).toString());
        e.apply();
    }

    static void forget(Context context) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().clear().apply();
    }

    /** As an Intent's extra: the URIs, one a line. */
    String toExtra() {
        StringBuilder all = new StringBuilder();
        for (Uri u : uris)
            all.append(u.toString()).append('\n');
        return all.toString();
    }

    static List<Uri> urisOfExtra(String extra) {
        List<Uri> uris = new ArrayList<>();
        if (extra != null) {
            for (String s : extra.split("\n")) {
                if (!s.trim().isEmpty())
                    uris.add(Uri.parse(s.trim()));
            }
        }
        return uris;
    }
}
