/*
 * pv_touch - put a finger on the screen without asking the framework.
 *
 * MIUI takes input injection away from the shell: adb shell input, monkey,
 * sendevent, uiautomator and pm grant are all refused with
 *
 *   java.lang.SecurityException: Injecting input events requires the caller
 *   (or the source of the instrumentation, if any) to have the INJECT_EVENTS
 *   permission.
 *
 * until a separate switch - Developer options -> USB debugging (Security
 * settings) - is turned on, and that one wants a Mi account and a SIM card
 * and a reboot.
 *
 * The check lives in InputManagerService.injectInputEvent(). Below it there
 * is the kernel, and the kernel has /dev/uinput: a program may declare a
 * touchscreen and the input core treats it as one that was plugged in. That
 * path never reaches the framework check, so nothing is refused.
 *
 * Usage, with coordinates in the raw frame of the declared axes:
 *
 *   pv_touch [-w max_x] [-h max_y] [-a] tap <x> <y> [hold_ms]
 *   pv_touch [-w max_x] [-h max_y] [-a] swipe <x1> <y1> <x2> <y2> [steps]
 *   pv_touch [-w max_x] [-h max_y] [-a] hold <ms>
 *
 * -a mimics the raw frame Android itself uses for this panel (axes scaled by
 * 100, touch major and size present), which is what the touchscreen on this
 * device reports. Without it the axes are declared at pixel scale.
 *
 * The device is a fresh one every run, it stays up for a while after the
 * gesture, and it is destroyed at the end - so the input core sees a complete
 * device appear, produce events and go away, rather than a flicker.
 */

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* How long the device lives before and after the gesture, in ms. The input
 * core reads a new device asynchronously; work sent before it has finished
 * setting the device up is dropped. */
#define SETTLE_MS 400
#define LINGER_MS 250

static int ufd = -1;

static int emit(int type, int code, int value)
{
	struct input_event ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = type;
	ev.code = code;
	ev.value = value;
	if (write(ufd, &ev, sizeof(ev)) != (ssize_t)sizeof(ev)) {
		fprintf(stderr, "write: %s\n", strerror(errno));
		return -1;
	}
	return 0;
}

static int declare_axis(int axis, int max, int resolution)
{
	struct uinput_abs_setup abs;
	memset(&abs, 0, sizeof(abs));
	abs.code = axis;
	abs.absinfo.minimum = 0;
	abs.absinfo.maximum = max;
	abs.absinfo.fuzz = 0;
	abs.absinfo.flat = 0;
	abs.absinfo.resolution = resolution;
	return ioctl(ufd, UI_ABS_SETUP, &abs) < 0 ? -1 : 0;
}

/*
 * A touchscreen with one finger, protocol B: a slot, a tracking id while the
 * finger is down, a position, and -1 in the tracking id when it lifts.
 *
 * The axis maxima decide where a tap lands. Android maps the raw frame onto
 * the display through the current rotation, so the numbers here are not
 * screen pixels unless the frame was declared at pixel scale and the panel
 * happens to be upright.
 */
static int open_device(int max_x, int max_y)
{
	struct uinput_setup setup;

	ufd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (ufd < 0) {
		fprintf(stderr, "open /dev/uinput: %s\n", strerror(errno));
		return -1;
	}

	if (ioctl(ufd, UI_SET_EVBIT, EV_SYN) < 0 ||
	    ioctl(ufd, UI_SET_EVBIT, EV_ABS) < 0 ||
	    ioctl(ufd, UI_SET_EVBIT, EV_KEY) < 0) {
		fprintf(stderr, "evbit: %s\n", strerror(errno));
		return -1;
	}

	if (ioctl(ufd, UI_SET_KEYBIT, BTN_TOUCH) < 0 ||
	    ioctl(ufd, UI_SET_KEYBIT, BTN_TOOL_FINGER) < 0) {
		fprintf(stderr, "keybit: %s\n", strerror(errno));
		return -1;
	}

	/*
	 * Without this the input core reads the device as a touchpad: an
	 * indirect pointer that moves a cursor. A touchscreen says so with
	 * INPUT_PROP_DIRECT, and only then does the framework map the axes
	 * onto the display.
	 */
	if (ioctl(ufd, UI_SET_PROPBIT, INPUT_PROP_DIRECT) < 0) {
		fprintf(stderr, "propbit: %s\n", strerror(errno));
		return -1;
	}

	if (ioctl(ufd, UI_SET_ABSBIT, ABS_MT_SLOT) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_MT_TRACKING_ID) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_MT_POSITION_X) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_MT_POSITION_Y) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_MT_PRESSURE) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_MT_TOUCH_MAJOR) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_X) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_Y) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_PRESSURE) < 0 ||
	    ioctl(ufd, UI_SET_ABSBIT, ABS_TOOL_WIDTH) < 0) {
		fprintf(stderr, "absbit: %s\n", strerror(errno));
		return -1;
	}

	/*
	 * Everything has to be in place before UI_DEV_CREATE; the kernel
	 * bakes the description of the device at that moment and will not
	 * take new axes afterwards.
	 */
	if (declare_axis(ABS_MT_SLOT, 9, 0) < 0 ||
	    declare_axis(ABS_MT_TRACKING_ID, 65535, 0) < 0 ||
	    declare_axis(ABS_MT_POSITION_X, max_x, 1) < 0 ||
	    declare_axis(ABS_MT_POSITION_Y, max_y, 1) < 0 ||
	    declare_axis(ABS_MT_PRESSURE, 255, 0) < 0 ||
	    declare_axis(ABS_MT_TOUCH_MAJOR, 255, 0) < 0 ||
	    declare_axis(ABS_X, max_x, 1) < 0 ||
	    declare_axis(ABS_Y, max_y, 1) < 0 ||
	    declare_axis(ABS_PRESSURE, 255, 0) < 0 ||
	    declare_axis(ABS_TOOL_WIDTH, 255, 0) < 0) {
		fprintf(stderr, "abs_setup: %s\n", strerror(errno));
		return -1;
	}

	memset(&setup, 0, sizeof(setup));
	strncpy(setup.name, "pv_touch", UINPUT_MAX_NAME_SIZE - 1);
	/*
	 * The bus is the whole trick, and it does not read the way it should.
	 *
	 * BUS_VIRTUAL is the honest answer and it is the one that gets the
	 * touches dropped: on this ROM the touches arrive, the app draws the
	 * pressed state, and then nothing happens, as if the finger were
	 * lifted off the glass before it ever moved.
	 *
	 * BUS_I8042 (an on-board keyboard controller) reports IsExternal:
	 * false, which looks ideal, and behaves exactly like BUS_VIRTUAL: the
	 * pressed state shows and nothing fires.
	 *
	 * BUS_USB is the one that works, even though it makes the device
	 * external and pins the viewport to the panel upright. That costs us
	 * the rotation, so the caller has to convert the point by hand -- see
	 * raw_from_pixel() in pvtouch.py -- and in exchange the touches land.
	 */
	setup.id.bustype = BUS_USB;
	setup.id.vendor = 0x0001;
	setup.id.product = 0x0001;
	setup.id.version = 1;
	if (ioctl(ufd, UI_DEV_SETUP, &setup) < 0) {
		fprintf(stderr, "dev_setup: %s\n", strerror(errno));
		return -1;
	}

	if (ioctl(ufd, UI_DEV_CREATE) < 0) {
		fprintf(stderr, "dev_create: %s\n", strerror(errno));
		return -1;
	}

	usleep(SETTLE_MS * 1000);
	return 0;
}

static void put_down(int x, int y)
{
	emit(EV_ABS, ABS_MT_SLOT, 0);
	emit(EV_ABS, ABS_MT_TRACKING_ID, 1);
	emit(EV_ABS, ABS_MT_POSITION_X, x);
	emit(EV_ABS, ABS_MT_POSITION_Y, y);
	emit(EV_ABS, ABS_MT_PRESSURE, 200);
	emit(EV_ABS, ABS_MT_TOUCH_MAJOR, 8);
	emit(EV_ABS, ABS_X, x);
	emit(EV_ABS, ABS_Y, y);
	emit(EV_ABS, ABS_PRESSURE, 200);
	emit(EV_ABS, ABS_TOOL_WIDTH, 8);
	emit(EV_KEY, BTN_TOUCH, 1);
	emit(EV_KEY, BTN_TOOL_FINGER, 1);
	emit(EV_SYN, SYN_REPORT, 0);
}

static void put_move(int x, int y)
{
	emit(EV_ABS, ABS_MT_SLOT, 0);
	emit(EV_ABS, ABS_MT_POSITION_X, x);
	emit(EV_ABS, ABS_MT_POSITION_Y, y);
	emit(EV_ABS, ABS_X, x);
	emit(EV_ABS, ABS_Y, y);
	emit(EV_SYN, SYN_REPORT, 0);
}

static void put_up(void)
{
	emit(EV_ABS, ABS_MT_SLOT, 0);
	emit(EV_ABS, ABS_MT_TRACKING_ID, -1);
	emit(EV_KEY, BTN_TOUCH, 0);
	emit(EV_KEY, BTN_TOOL_FINGER, 0);
	emit(EV_SYN, SYN_REPORT, 0);
}

/*
 * Two fingers, for the gestures that take both: the pointer's wheel and
 * pinch. Protocol B keeps a slot per finger; the second finger is added on
 * slot 1 while the first stays on slot 0, and both travel in one report so
 * the framework sees them move together.
 */
static void put_two_down(int ax, int ay, int bx, int by)
{
	put_down(ax, ay);

	emit(EV_ABS, ABS_MT_SLOT, 1);
	emit(EV_ABS, ABS_MT_TRACKING_ID, 2);
	emit(EV_ABS, ABS_MT_POSITION_X, bx);
	emit(EV_ABS, ABS_MT_POSITION_Y, by);
	emit(EV_ABS, ABS_MT_PRESSURE, 200);
	emit(EV_ABS, ABS_MT_TOUCH_MAJOR, 8);
	emit(EV_SYN, SYN_REPORT, 0);
}

static void put_two_move(int ax, int ay, int bx, int by)
{
	emit(EV_ABS, ABS_MT_SLOT, 0);
	emit(EV_ABS, ABS_MT_POSITION_X, ax);
	emit(EV_ABS, ABS_MT_POSITION_Y, ay);
	emit(EV_ABS, ABS_MT_SLOT, 1);
	emit(EV_ABS, ABS_MT_POSITION_X, bx);
	emit(EV_ABS, ABS_MT_POSITION_Y, by);
	emit(EV_SYN, SYN_REPORT, 0);
}

static void put_two_up(void)
{
	emit(EV_ABS, ABS_MT_SLOT, 1);
	emit(EV_ABS, ABS_MT_TRACKING_ID, -1);
	emit(EV_SYN, SYN_REPORT, 0);
	usleep(8 * 1000);
	put_up();
}

static void close_device(void)
{
	if (ufd >= 0) {
		usleep(LINGER_MS * 1000);
		ioctl(ufd, UI_DEV_DESTROY);
		close(ufd);
		ufd = -1;
	}
}

int main(int argc, char **argv)
{
	/*
	 * Defaults match the frame this panel reports when touched for real:
	 * axes scaled by 100 over a panel held upright, 1440x3200.
	 */
	int max_x = 143999, max_y = 319999;
	int android_scaled = 0;
	const char *what = NULL;
	int i, argi = -1;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-w") && i + 1 < argc)
			max_x = atoi(argv[++i]);
		else if (!strcmp(argv[i], "-h") && i + 1 < argc)
			max_y = atoi(argv[++i]);
		else if (!strcmp(argv[i], "-a"))
			android_scaled = 1;
		else if (argi < 0)
			argi = i;
	}

	if (argi < 0) {
		fprintf(stderr,
			"usage: %s [-w max_x] [-h max_y] [-a] tap <x> <y> [hold_ms] | "
			"swipe <x1> <y1> <x2> <y2> [steps] | "
			"press <x1> <y1> <hold_ms> <x2> <y2> [steps] | hold <ms>\n",
			argv[0]);
		return 2;
	}
	what = argv[argi];
	if (android_scaled) {
		max_x = max_x > 10000 ? max_x : max_x * 100;
		max_y = max_y > 10000 ? max_y : max_y * 100;
	}

	if (open_device(max_x, max_y) < 0) {
		ufd = -1;
		return 1;
	}

	{
		/* Everything after the command word. */
		int n = 0;
		char **args = NULL;
		for (i = argi + 1; i < argc; i++) {
			if (!strcmp(argv[i], "-w") || !strcmp(argv[i], "-h") ||
			    !strcmp(argv[i], "-a")) {
				if (strcmp(argv[i], "-a"))
					i++;
				continue;
			}
			args = realloc(args, sizeof(char *) * (n + 1));
			args[n++] = argv[i];
		}

		if (!strcmp(what, "tap") && n >= 2) {
			const int hold = n >= 3 ? atoi(args[2]) : 60;
			put_down(atoi(args[0]), atoi(args[1]));
			usleep(hold * 1000);
			put_up();
		} else if (!strcmp(what, "press") && n >= 5) {
			/* Down, wait, then travel: the gesture that begins as a
			 * long press and ends somewhere else. */
			const int x1 = atoi(args[0]), y1 = atoi(args[1]);
			const int hold = atoi(args[2]);
			const int x2 = atoi(args[3]), y2 = atoi(args[4]);
			const int steps = n >= 6 ? atoi(args[5]) : 12;
			int s;
			put_down(x1, y1);
			usleep(hold * 1000);
			for (s = 1; s <= steps; s++) {
				usleep(14 * 1000);
				put_move(x1 + (x2 - x1) * s / steps,
					 y1 + (y2 - y1) * s / steps);
			}
			usleep(14 * 1000);
			put_up();
		} else if (!strcmp(what, "swipe") && n >= 4) {
			const int x1 = atoi(args[0]), y1 = atoi(args[1]);
			const int x2 = atoi(args[2]), y2 = atoi(args[3]);
			const int steps = n >= 5 ? atoi(args[4]) : 12;
			int s;
			put_down(x1, y1);
			for (s = 1; s <= steps; s++) {
				usleep(14 * 1000);
				put_move(x1 + (x2 - x1) * s / steps,
					 y1 + (y2 - y1) * s / steps);
			}
			usleep(14 * 1000);
			put_up();
		} else if (!strcmp(what, "twoswipe") && n >= 8) {
			/* Two fingers from a pair of start points to a pair of end
			 * points: twoswipe ax ay bx by cx cy dx dy [steps] */
			const int ax = atoi(args[0]), ay = atoi(args[1]);
			const int bx = atoi(args[2]), by = atoi(args[3]);
			const int cx = atoi(args[4]), cy = atoi(args[5]);
			const int dx2 = atoi(args[6]), dy2 = atoi(args[7]);
			const int steps = n >= 9 ? atoi(args[8]) : 12;
			int s;
			put_two_down(ax, ay, cx, cy);
			for (s = 1; s <= steps; s++) {
				usleep(14 * 1000);
				put_two_move(ax + (bx - ax) * s / steps,
					     ay + (by - ay) * s / steps,
					     cx + (dx2 - cx) * s / steps,
					     cy + (dy2 - cy) * s / steps);
			}
			usleep(14 * 1000);
			put_two_up();
		} else if (!strcmp(what, "hold") && n >= 1) {
			usleep(atoi(args[0]) * 1000);
		} else {
			fprintf(stderr, "bad command\n");
			free(args);
			close_device();
			return 2;
		}
		free(args);
	}

	close_device();
	return 0;
}
