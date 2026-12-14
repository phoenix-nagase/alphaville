#!/usr/bin/env python3
"""The GL context lost while the game is in the background and made again as
it comes back, on an emulator or a device adb sees (docs/android.md, "The
lifecycle"). It needs the player's own disc image, which it copies into the
app's own folder (a debug APK: run-as) and removes again at the end.

    tests/android_context.py APK CUE

It installs the APK, has the first screen remember the image (as
tests/android_smoke.py does, by file URIs), sets debug.alphaville.losecontext
to 1 and starts the game. Once the game draws, it goes home (the activity
pauses, SDL lets the context go), waits, and comes back from the launcher
(the game deletes the context first, and SDL makes another); then again. The log must say each context deleted in the background
and made again (1, then 2), by PsyCross and the platform; the game's process
must still run afterwards, with no crash in the log. Then the system's Back
(input keyevent KEYCODE_BACK, as the gesture sends it) twice: the settings
menu opened and closed (GameActivity gives Back to the game as AC_BACK), and
the game still running, not ended by it.
"""

import os
import re
import sys
import time
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from android_smoke import FIRST, PACKAGE, STAGE, adb, awake, game_running, shell, wait  # noqa: E402

ROUNDS = 2
LOADING = 45  # seconds from PsyCross's start


def log():
    return adb("logcat", "-d", "-s", "alphaville:*", "PsyX:*", "AndroidRuntime:*", "DEBUG:*", "libc:*")


def main():
    apk, cue = sys.argv[1], sys.argv[2]
    failures = []
    adb("wait-for-device")
    print(adb("install", "-r", "-t", apk, timeout=600).strip())
    shell("pm clear " + PACKAGE)

    # the image's files in the app's folder, named by file URIs the first screen remembers
    folder = os.path.dirname(os.path.abspath(cue))
    names = [os.path.basename(cue)]
    for line in open(cue, errors="replace"):
        m = re.match(r'\s*FILE\s+"([^"]+)"', line)
        if m:
            names.append(m.group(1))
    shell("rm -rf %s && mkdir -p %s && chmod 755 %s" % (STAGE, STAGE, STAGE))
    data = shell("run-as %s pwd" % PACKAGE).strip()
    shell("run-as %s mkdir -p files/disc shared_prefs" % PACKAGE)
    uris = []
    for name in names:
        adb("push", os.path.join(folder, name), STAGE + "/", timeout=1200)
        shell("chmod 644 '%s/%s'" % (STAGE, name))
        shell("run-as %s cp '%s/%s' 'files/disc/%s'" % (PACKAGE, STAGE, name, name))
        shell("rm -f '%s/%s'" % (STAGE, name))
        uris.append("file://" + urllib.parse.quote("%s/files/disc/%s" % (data, name)))
    prefs = "<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map>\n"
    prefs += '    <int name="count" value="%d" />\n' % len(uris)
    for i, u in enumerate(uris):
        prefs += '    <string name="uri%d">%s</string>\n' % (i, u)
    prefs += "</map>\n"
    shell("echo '%s' > %s/disc.xml && chmod 644 %s/disc.xml" % (prefs.replace("'", "'\\''"), STAGE, STAGE))
    shell("run-as %s cp %s/disc.xml shared_prefs/disc.xml" % (PACKAGE, STAGE))

    # the screen on and unlocked: an activity behind the lock screen is paused at once
    shell("svc power stayon true", check=False)
    awake()
    shell("setprop debug.alphaville.losecontext 1")
    # room for the game's lines among the system's (a busy emulator fills the default in minutes)
    adb("logcat", "-G", "16M", check=False)
    adb("logcat", "-c")
    shell("am start -W -n " + FIRST)
    if not wait("the game to start", lambda: game_running() and "Initialising Psy-X" in log(), 300):
        failures.append("the game did not start")
    # past the disc's first files, drawing
    time.sleep(LOADING)

    for round in range(1, ROUNDS + 1):
        shell("input keyevent KEYCODE_HOME")
        time.sleep(5)
        awake()
        shell("monkey -p %s -c android.intent.category.LAUNCHER 1" % PACKAGE)
        if not wait("the context deleted in the background (%d)" % round,
                    lambda: log().count("the GL context deleted in the background") >= round, 120):
            failures.append("the context was not deleted in the background (%d)" % round)
        if not wait("the context made again (%d)" % round,
                    lambda: "the GL context made again (%d)" % round in log(), 60):
            failures.append("the context was not made again (%d)" % round)
        time.sleep(10)

    # Back opens the settings menu and closes it, and does not end the game
    for i, (what, line) in enumerate((("opened", "menu: opened"), ("closed", "menu: closed"))):
        shell("input keyevent KEYCODE_BACK")
        if not wait("Back: the menu %s" % what, lambda: line in log(), 30):
            failures.append("Back did not leave the menu %s" % what)
        time.sleep(2)

    text = log()
    print("\n".join(l for l in text.splitlines() if "context" in l or "menu" in l or "back:" in l
                    or "FATAL" in l or "Fatal" in l))
    if text.count("the GL context was made again: its objects made again") != ROUNDS:
        failures.append("PsyCross did not make its objects again %d times" % ROUNDS)
    if not game_running():
        failures.append("the game's process ended")
    crash = adb("logcat", "-d", "-b", "crash", check=False)
    if PACKAGE in crash or "Fatal signal" in text:
        failures.append("a crash:\n" + crash)

    shell("setprop debug.alphaville.losecontext 0", check=False)
    shell("am force-stop " + PACKAGE, check=False)
    shell("pm clear " + PACKAGE, check=False)
    shell("rm -rf " + STAGE, check=False)
    for f in failures:
        print("android-context: FAILED:", f)
    if failures:
        sys.exit(1)
    print("android-context: the context deleted in the background and made again %d times; the game ran on" % ROUNDS)


if __name__ == "__main__":
    main()
