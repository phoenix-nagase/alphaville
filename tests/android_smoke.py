#!/usr/bin/env python3
"""The APK's smoke test, on an emulator or a device adb sees (docs/android.md),
which needs no disc: CI's android-smoke job runs it on its emulator.

    tests/android_smoke.py APK

It installs the APK (a debug one: run-as reads and writes the app's own
folder) and checks two starts:

1. With nothing chosen: the first screen asks for the disc image, and the
   game's process is not started.
2. With an image that is not the game's chosen, as the first screen
   remembers one: a cue sheet and its .bin (tests/disc_refused.py's), put in
   the app's own folder and named by file URIs, so the document picker is
   not needed. The game must start in its own process, open the cue sheet and
   the .bin through the descriptors it is handed, refuse the image by its
   volume's name in its log, end its process, and the first screen must say
   why.
"""

import os
import subprocess
import sys
import tempfile
import time
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disc_refused  # noqa: E402

PACKAGE = "io.github.phoenix_nagase.alphaville"
FIRST = PACKAGE + "/.DiscActivity"
GAME = PACKAGE + ":game"
STAGE = "/data/local/tmp/alphaville-smoke"


def adb_path():
    home = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if home:
        p = os.path.join(home, "platform-tools", "adb")
        if os.path.exists(p) or os.path.exists(p + ".exe"):
            return p
    return "adb"


ADB = adb_path()


def adb(*args, check=True, timeout=120):
    run = subprocess.run([ADB] + list(args), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         timeout=timeout)
    out = run.stdout.decode(errors="replace")
    if check and run.returncode != 0:
        raise SystemExit("android-smoke: adb %s failed (%d):\n%s" % (" ".join(args), run.returncode, out))
    return out


def shell(command, check=True):
    return adb("shell", command, check=check)


def screen_text():
    """The texts on the screen, from uiautomator's dump."""
    for _ in range(5):
        shell("rm -f /sdcard/smoke-ui.xml", check=False)
        shell("uiautomator dump /sdcard/smoke-ui.xml", check=False)
        x = shell("cat /sdcard/smoke-ui.xml", check=False)
        if "hierarchy" in x:
            return x.replace("&quot;", '"').replace("&#10;", "\n").replace("&amp;", "&")
        time.sleep(1)
    return ""


def awake():
    """The screen on and unlocked: an activity behind a dark or locked screen is not resumed, and
    the first screen is given the game's result only when it is (a slow emulator's screen can go
    dark while the game starts)."""
    shell("input keyevent KEYCODE_WAKEUP", check=False)
    shell("wm dismiss-keyguard", check=False)


def first_screen_says(text):
    """The first screen shows text: in uiautomator's dump, or in the log, where DiscActivity says
    what it shows (a dump of a slow emulator's screen is sometimes empty)."""
    if text in screen_text():
        return True
    shown = adb("logcat", "-d", "-s", "alphaville:I", check=False)
    return any("first screen: " in l and text in l for l in shown.splitlines())


def first_screen(text, seconds):
    """Waits for the first screen to show text, the screen kept awake; halfway, the first screen is
    brought to the front (its task, as the launcher would), should the system have left it behind."""
    end = time.time() + seconds
    half = time.time() + seconds / 2
    fronted = False
    while time.time() < end:
        awake()
        if first_screen_says(text):
            return True
        if not fronted and time.time() > half:
            shell("am start -n " + FIRST, check=False)
            fronted = True
        time.sleep(3)
    print("android-smoke: waited %d s for the first screen to say: %s" % (seconds, text))
    print(screen_text())
    return False


def game_running():
    return shell("pidof " + GAME, check=False).strip() != ""


def wait(what, test, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if test():
            return True
        time.sleep(2)
    print("android-smoke: waited %d s for %s" % (seconds, what))
    return False


def main():
    apk = sys.argv[1]
    failed = 0
    adb("wait-for-device")
    print(adb("install", "-r", "-t", apk, timeout=600).strip())
    shell("pm clear " + PACKAGE)
    # the screen kept on while plugged in (an emulator is), and room in the log for the game's lines
    shell("svc power stayon true", check=False)
    adb("logcat", "-G", "16M", check=False)
    awake()

    # 1. nothing chosen
    adb("logcat", "-c")
    shell("am start -W -n " + FIRST)
    if not first_screen("from your own disc image", 120):
        failed += 1
    if game_running():
        print("android-smoke: the game started with no image chosen")
        failed += 1
    shell("am force-stop " + PACKAGE)

    # 2. an image that is not the game's, as if chosen
    with tempfile.TemporaryDirectory() as work:
        cue = disc_refused.image(work)
        files = [cue, cue[:-4] + ".bin"]
        shell("rm -rf %s && mkdir -p %s && chmod 755 %s" % (STAGE, STAGE, STAGE))
        for f in files:
            adb("push", f, STAGE + "/")
        # the app's folder (pm clear made it anew), as run-as gives it
        data = shell("run-as %s pwd" % PACKAGE).strip()
        shell("run-as %s mkdir -p files/smoke shared_prefs" % PACKAGE)
        uris = []
        for f in files:
            name = os.path.basename(f)
            shell("chmod 644 '%s/%s'" % (STAGE, name))
            shell("run-as %s cp '%s/%s' 'files/smoke/%s'" % (PACKAGE, STAGE, name, name))
            uris.append("file://" + urllib.parse.quote("%s/files/smoke/%s" % (data, name)))
        prefs = os.path.join(work, "disc.xml")
        with open(prefs, "w") as p:
            p.write("<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map>\n")
            p.write('    <int name="count" value="%d" />\n' % len(uris))
            for i, u in enumerate(uris):
                p.write('    <string name="uri%d">%s</string>\n' % (i, u))
            p.write("</map>\n")
        adb("push", prefs, STAGE + "/disc.xml")
        shell("chmod 644 %s/disc.xml" % STAGE)
        shell("run-as %s cp %s/disc.xml shared_prefs/disc.xml" % (PACKAGE, STAGE))

    adb("logcat", "-c")
    awake()
    shell("am start -W -n " + FIRST)
    want = 'is not Ace Combat 2: its volume is "%s"' % disc_refused.VOLUME
    log = []

    def refused():
        log[:] = [adb("logcat", "-d", "-s", "alphaville:*", "PsyX:*", "AndroidRuntime:*", "DEBUG:*", "libc:*")]
        return want in log[0]

    if not wait("the game to refuse the image", refused, 180):
        failed += 1
    print(log[0] if log else "")
    if "Using 'Not the game (USA).bin' image" not in (log[0] if log else ""):
        print("android-smoke: the game did not open the .bin through the cue sheet")
        failed += 1
    if not wait("the game's process to end", lambda: not game_running(), 60):
        failed += 1
    if not first_screen(want, 180):
        failed += 1
    crash = adb("logcat", "-d", "-b", "crash", check=False)
    if PACKAGE in crash:
        print("android-smoke: a crash:\n" + crash)
        failed += 1

    shell("am force-stop " + PACKAGE, check=False)
    shell("rm -rf " + STAGE, check=False)
    if failed:
        sys.exit(1)
    print("android-smoke: the first screen asked for the image; the game opened the one chosen through "
          "its cue sheet in its own process, refused it by its volume, ended, and the first screen said why")


if __name__ == "__main__":
    main()
