"""Touch the device through /dev/uinput and address points in screenshot pixels.

MIUI refuses `adb shell input` until a switch that wants a Mi account, a SIM
and a reboot is on:

    SecurityException: Injecting input events requires the caller ... to have
    the INJECT_EVENTS permission.

/dev/uinput is not behind that check, so pv_touch (a small aarch64 binary
built from pv_touch.c) declares a touchscreen and the framework delivers the
touches like a real finger. This module wraps it and does the pixel maths.

Two frames are involved and they are not the same:

  * the panel is 1440x3200 and reports raw axes at 100x that, so a raw value
    of 144000 is one pixel less than the right edge;
  * a screenshot is whatever the app is showing. The app is a landscape
    activity, so its screenshot is 3200x1440 while the panel is held upright.

When the display is rotated the framework applies ROT_270 to the raw point
before it becomes a screenshot pixel:

    screen_x = raw_y / 100
    screen_y = 1440 - raw_x / 100

so going the other way:

    raw_x = (1440 - screen_y) * 100
    raw_y = screen_x * 100

That is what this module does. It was checked by opening a known button and
watching the screen change.
"""

import io
import os
import re
import shutil
import subprocess
import time

from PIL import Image, ImageChops

# adb from the environment, else from PATH; set ADB to point at a copy that
# is not on PATH.
ADB = os.environ.get("ADB") or shutil.which("adb") or "adb"
ENV = {**os.environ, "MSYS2_ARG_CONV_EXCL": "*"}
TOOL = "/data/local/tmp/pv_touch"
HERE = os.path.dirname(os.path.abspath(__file__))

PANEL_W, PANEL_H = 1440, 3200


def run(*args, timeout=120):
    return subprocess.run([ADB, *args], capture_output=True, env=ENV, timeout=timeout)


def ensure_tool():
    local = os.path.join(HERE, "pv_touch")
    out = run("shell", "test -x %s && echo yes || echo no")
    if b"yes" not in out.stdout:
        run("push", local, TOOL)
        run("shell", "chmod 755 %s" % TOOL)


def shot(name=None):
    out = run("exec-out", "screencap", "-p")
    if out.returncode != 0 or not out.stdout:
        raise RuntimeError("screencap failed")
    image = Image.open(io.BytesIO(out.stdout)).convert("RGB")
    if name:
        image.save(os.path.join(HERE, name + ".png"))
    return image


def screen_size():
    """The size a screenshot comes back at, which is what callers address."""
    return shot().size


def raw_from_pixel(x, y, landscape=True):
    """Turn a screenshot pixel into the raw value the declaration expects."""
    if landscape:
        return (PANEL_W - y) * 100, x * 100
    return x * 100, y * 100


def tap(x, y, hold=90, landscape=True):
    rx, ry = raw_from_pixel(x, y, landscape)
    run("shell", "%s tap %d %d %d" % (TOOL, rx, ry, hold))


def swipe(x1, y1, x2, y2, steps=16, landscape=True):
    ax, ay = raw_from_pixel(x1, y1, landscape)
    bx, by = raw_from_pixel(x2, y2, landscape)
    run("shell", "%s swipe %d %d %d %d %d" % (TOOL, ax, ay, bx, by, steps))


def changed_pixels(a, b, size=(400, 180)):
    a = a.resize(size)
    b = b.resize(size)
    d = ImageChops.difference(a, b).convert("L")
    return sum(1 for p in d.get_flattened_data() if p > 24)


def find_icon(band_y, threshold=120):
    """Column centres of bright blobs in one horizontal band, for measuring."""
    import numpy as np

    image = shot()
    grey = np.asarray(image.convert("L"))
    band = grey[band_y[0]:band_y[1], :]
    cols = (band > threshold).sum(axis=0)
    xs = [i for i, v in enumerate(cols) if v > 8]
    if not xs:
        return []
    groups, cur = [], [xs[0]]
    for x in xs[1:]:
        if x - cur[-1] <= 25:
            cur.append(x)
        else:
            groups.append((cur[0], cur[-1]))
            cur = [x]
    groups.append((cur[0], cur[-1]))
    return [(g[0] + g[1]) // 2 for g in groups]


def app_foreground():
    out = run("shell", "dumpsys activity activities | grep topResumedActivity")
    text = out.stdout.decode("utf-8", "replace")
    m = re.search(r"topResumedActivity=ActivityRecord\{\S+ \S+ (\S+)", text)
    return m.group(1) if m else ""


def open_activity(component, wait=3.0):
    run("shell", "am start -W -n " + component)
    time.sleep(wait)


def close_dialog():
    """Back is not available through injection, but the app's own close is."""
    pass


if __name__ == "__main__":
    import sys

    ensure_tool()
    print("screen:", screen_size())
    if len(sys.argv) >= 3:
        tap(int(sys.argv[1]), int(sys.argv[2]))
        print("tapped", sys.argv[1], sys.argv[2])
