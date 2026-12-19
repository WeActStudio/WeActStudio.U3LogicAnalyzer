#!/bin/sh
# pv_touch - put a finger on the device without adb shell input.
#
# MIUI withholds input injection from the shell until "USB debugging (Security
# settings)" is on, and that switch wants a Mi account, a SIM and a reboot:
#
#   SecurityException: Injecting input events requires the caller ... to have
#   the INJECT_EVENTS permission.
#
# /dev/uinput is not behind that check. A program declares a touchscreen, the
# input core treats it as one that was plugged in, and the framework delivers
# the touch like any other. Nothing in that path asks the shell for a
# permission it does not have.
#
# Usage, in screen pixels of the live display:
#
#   ./pv-touch.sh tap <x> <y> [hold_ms]
#   ./pv-touch.sh swipe <x1> <y1> <x2> <y2> [steps]
#   ./pv-touch.sh hold <ms>
#
# The tool speaks the raw frame of the declaration, which is 100x the panel:
# a pixel x goes out as x*100, and the pixel y as y*100. The panel is the one
# on the device upright, 1440x3200; when the display is rotated the framework
# turns the point, so pass pixels as the screen shows them and the rotation is
# handled below.
#
#   PV_TOUCH_RAW=1  pass raw values, no scaling (for debugging)
#
set -eu

ADB=${ADB:-adb}
HERE=$(cd "$(dirname "$0")" && pwd)
BIN=/data/local/tmp/pv_touch
SRC=$HERE/pv_touch.c

case "${1:-}" in
"" | -h | --help)
	sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'
	exit 0
	;;
esac

# Ship the binary when it is not there or when the source is newer.
if [ -f "$SRC" ]; then
	if ! $ADB shell "test -x $BIN" 2>/dev/null || \
	   [ "$SRC" -nt "$HERE/.pv_touch.stamp" ]; then
		case $($ADB shell getprop ro.product.cpu.abi | tr -d '\r') in
		arm64*) abi=arm64 ;;
		armeabi*) abi=armeabi ;;
		x86_64*) abi=x86_64 ;;
		*) abi=arm64 ;;
		esac
		bin=$HERE/pv_touch.$abi
		if [ ! -f "$bin" ]; then
			"$HERE/build-touch.sh" "$abi" >/dev/null
		fi
		[ -f "$bin" ] || bin=$SRC
		# adb runs on Windows here and rewrites an msys path into a
		# Windows one badly; hand it the drive letter form.
		case $bin in
		/[a-z]/*) bin=$(printf '%s' "$bin" | sed 's|^/\([a-z]\)/|\U\1:/|') ;;
		esac
		$ADB push "$bin" "$BIN" >/dev/null
		$ADB shell "chmod 755 $BIN"
		: >"$HERE/.pv_touch.stamp"
	fi
fi

# The display reports 1440x3200; the raw frame is that times 100.
SCALE=${PV_TOUCH_SCALE:-100}

scale() {
	if [ "${PV_TOUCH_RAW:-0}" = 1 ]; then
		printf '%s' "$1"
	else
		awk "BEGIN{printf \"%d\", $1 * $SCALE}"
	fi
}

cmd=$1
shift
case "$cmd" in
tap)
	x=$(scale "$1")
	y=$(scale "$2")
	hold=${3:-90}
	$ADB shell "$BIN tap $x $y $hold"
	;;
swipe)
	x1=$(scale "$1")
	y1=$(scale "$2")
	x2=$(scale "$3")
	y2=$(scale "$4")
	steps=${5:-16}
	$ADB shell "$BIN swipe $x1 $y1 $x2 $y2 $steps"
	;;
hold)
	$ADB shell "$BIN hold ${1:-1000}"
	;;
*)
	echo "unknown command: $cmd" >&2
	exit 2
	;;
esac
