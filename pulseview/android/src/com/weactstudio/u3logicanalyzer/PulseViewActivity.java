package com.weactstudio.u3logicanalyzer;

import org.qtproject.qt.android.bindings.QtActivity;
import org.sigrok.androidutils.UsbSupplicant;

import android.app.ActivityManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.view.Window;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.view.ViewTreeObserver;

import java.lang.reflect.Method;

public class PulseViewActivity extends QtActivity
{
	private UsbSupplicant supplicant;
	private MousePointerView pointer;
	private View splash;
	private long splash_shown_at;

	/* The cover stays up at least this long (ms, uptime), however quickly
	 * the window is there; the fade that takes it away comes on top. */
	private static final long SplashMinMs = 1000;

	private static PulseViewActivity instance;

	/* What the bars were last told. A resume lays the window out again and
	 * resets them, and the theme is not asked twice for the same answer. */
	private static Boolean theme_is_dark;

	/* Android 10 and older: the tone of the icons is a bit on the window's
	 * view, and Qt writes the view's flags again after the window has been
	 * shown. The bit is looked at before every draw and put back when the
	 * flags came in without it; the field keeps the listener alive. */
	private ViewTreeObserver.OnPreDrawListener bar_tone_keeper;

	/* The back callback is registered once per activity instance: onResume
	 * runs again every time the activity comes back, and one callback per
	 * resume would answer a single back press several times. */
	private boolean back_callback_registered;

	/* A dialog to open once the window is up, named by the launch intent, and
	 * the page to show in it. The device refuses injected touches, so this is
	 * the only way to reach one from the outside. A release build leaves
	 * both unset: see isDebuggable(). */
	public static String auto_dialog;
	public static int auto_page = -1;

	@Override
	public void onCreate(Bundle savedInstanceState)
	{
		android.util.Log.i("PV", "activity.onCreate enter");

		/*
		 * A previous instance of this activity may still be on its way out:
		 * after back the system keeps the finished activity around while the
		 * closing animation runs, and a tap on the icon in that time starts
		 * a second instance in the same process. There is one Qt application
		 * to a process: this instance would find the libraries loaded and no
		 * native application running, and the old instance's destroy ends in
		 * terminateQtNativeApplication() and System.exit(0) - which takes
		 * this instance down with it, right after it appeared. So the app is
		 * started again in a process of its own instead, the way Qt restarts
		 * itself, and this instance steps aside.
		 */
		if (instance != null && instance != this) {
			android.util.Log.i("PV", "activity relaunched while the previous instance is closing; restarting in a fresh process");
			startActivity(Intent.makeRestartActivityTask(getComponentName()));
			finish();
			Runtime.getRuntime().exit(0);
			return;
		}

		try {
			/* The theme the activity starts in - the splash cover's colour
			 * behind the page; Qt would otherwise set the plain platform
			 * theme, whose window is white in the light scheme. */
			setTheme(R.style.PvTheme);
			super.onCreate(savedInstanceState);
			android.util.Log.i("PV", "activity super ok");
			/*
			 * The launch-intent hooks (a dialog to open, a back press
			 * after a delay) are for testing from the command line; a
			 * release build ignores them.
			 */
			final boolean debuggable = isDebuggable();
			auto_dialog = debuggable
				? getIntent().getStringExtra("pv_dialog") : null;
			auto_page = debuggable
				? getIntent().getIntExtra("pv_page", -1) : -1;
			test_back_after(getIntent());
			supplicant = new UsbSupplicant(getApplicationContext(), R.xml.device_filter);
			android.util.Log.i("PV", "activity usb ok");
			installPointer();
			installSplash();
			/* A held finger is answered with a tick; see Haptics. */
			Haptics.attach(this);
			instance = this;
		} catch (Throwable t) {
			android.util.Log.e("PV", "activity failed", t);
			throw t;
		}
	}

	@Override
	protected void onDestroy()
	{
		splash = null;

		if (instance == this)
			instance = null;

		super.onDestroy();
	}

	/**
	 * Called from Qt whenever the theme changes.
	 *
	 * The window draws behind the bars, so the band they sit on carries the
	 * tone of the page underneath. The icons are light by default and vanish
	 * on a light page; the platform flag says the page behind them is light,
	 * and they are drawn dark to suit.
	 */
	public static void setThemeIsDark(final boolean dark)
	{
		theme_is_dark = dark;

		final PulseViewActivity activity = instance;
		if (activity == null)
			return;

		/*
		 * Called from Qt's thread. Touching the views from there is refused on
		 * Android 10 and older (CalledFromWrongThreadException), and the tone
		 * the call carries is lost; the work is handed to the UI thread.
		 */
		activity.runOnUiThread(new Runnable() {
			@Override
			public void run()
			{
				activity.applyBarTone(dark);
			}
		});
	}

	/**
	 * Called from Qt while a capture is running: the screen is held on until
	 * it is over. A display that turns itself off in the middle of a capture
	 * would put the application into the background, and a capture left in
	 * the background is stopped there (see the C++ side).
	 */
	public static void setCaptureRunning(final boolean running)
	{
		final PulseViewActivity activity = instance;
		if (activity == null)
			return;

		activity.runOnUiThread(new Runnable() {
			@Override
			public void run()
			{
				Window window = activity.getWindow();
				if (window == null)
					return;

				if (running)
					window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
				else
					window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
			}
		});
	}

	/**
	 * The memory the device has, in bytes (ActivityManager.MemoryInfo's
	 * totalMem). Called from Qt while a capture is being sized; the phone's
	 * own memory management goes by these figures, while its /proc/meminfo
	 * does not say what a process can have.
	 */
	public static long getTotalMemory()
	{
		return memoryInfo(true);
	}

	/**
	 * What the system can still hand out, in bytes (availMem).
	 */
	public static long getAvailableMemory()
	{
		return memoryInfo(false);
	}

	private static long memoryInfo(boolean total)
	{
		final PulseViewActivity activity = instance;
		if (activity == null)
			return 0L;

		try {
			ActivityManager am = (ActivityManager)
				activity.getSystemService(Context.ACTIVITY_SERVICE);
			if (am == null)
				return 0L;

			ActivityManager.MemoryInfo info = new ActivityManager.MemoryInfo();
			am.getMemoryInfo(info);
			return total ? info.totalMem : info.availMem;
		} catch (Throwable t) {
			android.util.Log.w("PV", "memory info unavailable", t);
			return 0L;
		}
	}

	private void applyBarTone(boolean dark)
	{
		Window window = getWindow();
		if (window == null)
			return;

		if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
			/*
			 * Android 10 and older: Qt owns the layout flags of the window
			 * (showExpanded, from Qt::ExpandedClientAreaHint), so only the
			 * tone of the icons is set here, on top of what is already there.
			 *
			 * Those flags are not the last word, though: when the window is
			 * shown and laid out Qt writes them once more, a second or two
			 * after this has first run, and the tone bit is lost with the
			 * flags it replaces - the icons turn light again on a light
			 * page. So the tone is watched for: before every draw the flags
			 * are read, and a tone bit that has gone is put back on top of
			 * whatever the window was given instead.
			 */
			final View decor = window.getDecorView();

			if (bar_tone_keeper == null) {
				bar_tone_keeper = new ViewTreeObserver.OnPreDrawListener() {
					@Override
					public boolean onPreDraw()
					{
						final Boolean dark_now = theme_is_dark;
						if (dark_now == null)
							return true;

						final boolean want_light = !dark_now.booleanValue();
						final int vis = decor.getSystemUiVisibility();
						final boolean is_light =
							(vis & View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR) != 0;
						if (is_light != want_light) {
							decor.setSystemUiVisibility(want_light
								? (vis | View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR)
								: (vis & ~View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR));
						}
						return true;
					}
				};
			}
			final ViewTreeObserver observer = decor.getViewTreeObserver();
			observer.removeOnPreDrawListener(bar_tone_keeper);
			observer.addOnPreDrawListener(bar_tone_keeper);

			final int before = decor.getSystemUiVisibility();
			int flags = before;
			if (dark)
				flags &= ~View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
			else
				flags |= View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
			if (flags != before)
				decor.setSystemUiVisibility(flags);
			return;
		}

		WindowInsetsController controller = window.getInsetsController();
		if (controller == null)
			return;

		if (dark)
			controller.setSystemBarsAppearance(0,
				WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS);
		else
			controller.setSystemBarsAppearance(
				WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS,
				WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS);
	}

	/**
	 * The pointer the desktop gets from a mouse.
	 *
	 * A small view of its own, laid over the Qt surface: a finger that is not
	 * on it never reaches it, so the trace keeps every touch it had.
	 */
	private void installPointer()
	{
		pointer = new MousePointerView(this);

		/* Full screen: in mouse mode every touch belongs to the pointer. */
		addContentView(pointer, new FrameLayout.LayoutParams(
			ViewGroup.LayoutParams.MATCH_PARENT,
			ViewGroup.LayoutParams.MATCH_PARENT));
	}

	/**
	 * The cover shown over the window while Qt is starting.
	 *
	 * It is a page of resources, not a picture: the colours of
	 * values / values-night follow the light or dark theme, the words of
	 * the strings follow the device language, the mark is the application
	 * icon. Like the pointer view it lies over the Qt surface, and it stays
	 * until Qt says the main window has been drawn.
	 */
	private void installSplash()
	{
		splash = getLayoutInflater().inflate(R.layout.splash_view, null);
		addContentView(splash, new FrameLayout.LayoutParams(
			ViewGroup.LayoutParams.MATCH_PARENT,
			ViewGroup.LayoutParams.MATCH_PARENT));
		splash_shown_at = android.os.SystemClock.uptimeMillis();
	}

	/**
	 * Called from Qt once the main window has been drawn: the cover fades
	 * out over the given time and is let go - but not before it has been on
	 * screen for SplashMinMs, however quickly the window came up.
	 */
	public static void hideSplash(final int duration)
	{
		final PulseViewActivity activity = instance;
		if (activity == null)
			return;

		activity.runOnUiThread(new Runnable() {
			@Override
			public void run()
			{
				activity.dismissSplash(duration);
			}
		});
	}

	private void dismissSplash(final int duration)
	{
		final View view = splash;
		if (view == null)
			return;

		splash = null;

		/* The window was up sooner than the cover has had its time: the
		 * fade waits for what is left of it. The window is already there
		 * underneath, so nothing is lost by waiting. */
		final long elapsed =
			android.os.SystemClock.uptimeMillis() - splash_shown_at;
		final long wait = SplashMinMs - elapsed;

		if (wait > 0) {
			view.postDelayed(new Runnable() {
				@Override
				public void run()
				{
					fadeOutSplash(view, duration);
				}
			}, wait);
			return;
		}

		fadeOutSplash(view, duration);
	}

	private static void fadeOutSplash(final View view, int duration)
	{
		if (view.getParent() == null)
			return;

		if (duration <= 0) {
			android.view.ViewParent parent = view.getParent();
			if (parent instanceof ViewGroup)
				((ViewGroup) parent).removeView(view);
			return;
		}

		view.animate().alpha(0f).setDuration(duration).withEndAction(new Runnable() {
			@Override
			public void run()
			{
				android.view.ViewParent parent = view.getParent();
				if (parent instanceof ViewGroup)
					((ViewGroup) parent).removeView(view);
			}
		}).start();
	}

	@Override
	protected void onResume()
	{
		super.onResume();

		/*
		 * Another activity - the guide, opened in a viewer - takes the window
		 * with it, and what comes back is a window that never had the bars
		 * configured: the status bar reappears or the layout goes back to
		 * fitting them. The setup is applied again below, once the window has
		 * been laid out: doing it twice, once here and once there, made the
		 * bars blink on the way in.
		 */

		/* The window is laid out again on every resume, and the bars are put
		 * back to their default tone with it; the theme's answer is applied
		 * once the layout has settled. The size goes with it: coming back
		 * from a screen that was off, the window keeps the width it had
		 * while the display was asleep, and the page then draws into that
		 * strip with the rest of the screen beside it. */
		getWindow().getDecorView().postDelayed(
			new Runnable() {
				@Override
				public void run()
				{
					/* The pointer and the ball are put back where they
					 * belong: at the edge, where a finger can find them
					 * without looking. */
					if (pointer != null)
						pointer.snapToEdge();

					if (theme_is_dark != null)
						applyBarTone(theme_is_dark.booleanValue());

					Window window = getWindow();
					WindowManager.LayoutParams attributes = window.getAttributes();
					attributes.width = WindowManager.LayoutParams.MATCH_PARENT;
					attributes.height = WindowManager.LayoutParams.MATCH_PARENT;
					window.setAttributes(attributes);

					window.getDecorView().requestLayout();
				}
			}, 400);

		scheduleResync();

		/* Qt registers a back callback of its own in super.onResume();
		 * the one registered here comes after it and is the one called. */
		registerBackCallback();
	}

	@Override
	public void onConfigurationChanged(Configuration newConfig)
	{
		super.onConfigurationChanged(newConfig);
		scheduleResync();
	}

	/*
	 * After the screen turns on again the display rotates a moment after the
	 * new configuration arrives. Qt lays its window out with the size the
	 * display reported while it still had the old orientation, and only a
	 * change of the root layout would ask it to lay out again - the layout
	 * has already reached its final size by then. Once the rotation has
	 * settled, look at what the Qt surface actually got: when it does not
	 * fill the window, hand Qt the real size.
	 */
	private void scheduleResync()
	{
		View decor = getWindow().getDecorView();
		final PulseViewActivity self = this;
		for (int delay : new int[] { 600, 1200, 2000 }) {
			decor.postDelayed(new Runnable() {
				@Override
				public void run()
				{
					self.syncQtSurfaceToWindow();
				}
			}, delay);
		}
	}

	private void syncQtSurfaceToWindow()
	{
		View root = getWindow().getDecorView();
		int width = root.getWidth();
		int height = root.getHeight();
		if (width <= 0 || height <= 0)
			return;

		SurfaceView surface = findSurfaceView(root);
		if (surface == null)
			return;

		if (surface.getWidth() == width && surface.getHeight() == height)
			return;

		Log.i("PV", "surface " + surface.getWidth() + "x" + surface.getHeight()
			+ " differs from window " + width + "x" + height + ", relaying out");
		notifyQtLayoutSize(width, height);
		root.requestLayout();
	}

	private static SurfaceView findSurfaceView(View view)
	{
		if (view instanceof SurfaceView)
			return (SurfaceView) view;

		if (view instanceof ViewGroup) {
			ViewGroup group = (ViewGroup) view;
			for (int i = 0; i < group.getChildCount(); i++) {
				SurfaceView found = findSurfaceView(group.getChildAt(i));
				if (found != null)
					return found;
			}
		}

		return null;
	}

	private static void notifyQtLayoutSize(int width, int height)
	{
		try {
			Class<?> displayManager = Class.forName("org.qtproject.qt.android.QtDisplayManager");
			Method handle = displayManager.getDeclaredMethod(
				"handleLayoutSizeChanged", int.class, int.class);
			handle.setAccessible(true);
			/* A repeated size is ignored; a different one first makes the
			 * second call run the layout pass again. */
			handle.invoke(null, width + 1, height);
			handle.invoke(null, width, height);
		} catch (Throwable t) {
			Log.w("PV", "relayout notification failed", t);
		}
	}

	/*
	 * The back key is the application's, not Qt's.
	 *
	 * Qt reads a back key that nobody accepted as "put the task in the
	 * back": the application is not closed, it is left running out of
	 * sight, and the window it shows when the task comes back is one the
	 * phone draws as a white page that never redraws. Qt also takes the key
	 * on the UI thread and waits there for its own thread to answer, so a
	 * busy application has its input held up for as long as that answer
	 * takes.
	 *
	 * So the key is answered here, before any of that happens: the page
	 * closes what is in front of it - a menu, a dialog - and with nothing in
	 * front the main window is closed, which saves the session and lets the
	 * process end. The key never reaches Qt's input code.
	 */
	@Override
	public boolean dispatchKeyEvent(KeyEvent event)
	{
		if (event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
			if (event.getAction() == KeyEvent.ACTION_DOWN
				&& event.getRepeatCount() == 0)
				backRequested();
			return true;
		}

		return super.dispatchKeyEvent(event);
	}

	/* A back that does not arrive as a key: the system's own back press.
	 * dispatchKeyEvent() above answers the key before this can be reached,
	 * so this is only the way in for a caller that asks for a back press
	 * directly. */
	@Override
	public void onBackPressed()
	{
		backRequested();
	}

	/* Android 13 and up can hand a back gesture to a callback on the
	 * dispatcher instead of a key event. The manifest opts out of that
	 * (enableOnBackInvokedCallback="false"), which is what makes the key
	 * events above arrive; with the opt out in place the registration is
	 * refused. Without it, the callback registered here - after Qt's - is
	 * the one that is called. It is registered once per activity instance,
	 * not once per resume. */
	private void registerBackCallback()
	{
		if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU
			|| back_callback_registered)
			return;

		try {
			getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
				android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT,
				new android.window.OnBackInvokedCallback() {
					@Override
					public void onBackInvoked()
					{
						backRequested();
					}
				});
			back_callback_registered = true;
		} catch (Throwable t) {
			Log.w("PV", "back callback not registered", t);
		}
	}

	/* A release build does not act on the launch-intent hooks. */
	private boolean isDebuggable()
	{
		return (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
	}

	/* The request itself. What it closes is worked out on Qt's thread,
	 * where the windows are; see nativeBackPressed(). */
	private void backRequested()
	{
		nativeBackPressed();
	}

	private static native void nativeBackPressed();

	/*
	 * A back key pressed from the command line, in milliseconds after the
	 * activity is up: this device refuses injected keys, so this is the only
	 * way to try the back button from the outside. The key is put together
	 * and handed to dispatchKeyEvent() the way the system hands one over.
	 *
	 *   adb shell am start -n com.weactstudio.u3logicanalyzer/.PulseViewActivity \
	 *       --ei pv_back 6000
	 */
	private void test_back_after(Intent intent)
	{
		if (!isDebuggable())
			return;

		final int delay = intent.getIntExtra("pv_back", 0);
		if (delay <= 0)
			return;

		getWindow().getDecorView().postDelayed(new Runnable() {
			@Override
			public void run()
			{
				Log.i("PV", "test: pressing back");
				long now = android.os.SystemClock.uptimeMillis();
				dispatchKeyEvent(new KeyEvent(now, now,
					KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_BACK, 0));
				dispatchKeyEvent(new KeyEvent(now, now,
					KeyEvent.ACTION_UP, KeyEvent.KEYCODE_BACK, 0));
			}
		}, delay);
	}

	@Override
	protected void onNewIntent(Intent intent)
	{
		super.onNewIntent(intent);
		setIntent(intent);
		test_back_after(intent);
	}

	@Override
	protected void onStart()
	{
		super.onStart();
		supplicant.start();
	}

	@Override
	protected void onStop()
	{
		supplicant.stop();
		super.onStop();
	}
}
