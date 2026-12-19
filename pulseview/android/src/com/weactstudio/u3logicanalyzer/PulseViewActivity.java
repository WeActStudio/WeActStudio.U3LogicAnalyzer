package com.weactstudio.u3logicanalyzer;

import org.qtproject.qt.android.bindings.QtActivity;
import org.sigrok.androidutils.UsbSupplicant;

import android.content.res.Configuration;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.view.Window;
import android.view.WindowInsetsController;
import android.view.WindowInsets;
import android.view.WindowManager;

import java.lang.reflect.Method;

public class PulseViewActivity extends QtActivity
{
	private UsbSupplicant supplicant;
	private MousePointerView pointer;

	private static PulseViewActivity instance;

	/* What the bars were last told. A resume lays the window out again and
	 * resets them, and the theme is not asked twice for the same answer. */
	private static Boolean theme_is_dark;

	/* A dialog to open once the window is up, named by the launch intent, and
	 * the page to show in it. The device refuses injected touches, so this is
	 * the only way to reach one from the outside. */
	public static String auto_dialog;
	public static int auto_page = -1;

	@Override
	public void onCreate(Bundle savedInstanceState)
	{
		android.util.Log.i("PV", "activity.onCreate enter");
		try {
			super.onCreate(savedInstanceState);
			android.util.Log.i("PV", "activity super ok");
			auto_dialog = getIntent().getStringExtra("pv_dialog");
			auto_page = getIntent().getIntExtra("pv_page", -1);
			supplicant = new UsbSupplicant(getApplicationContext(), R.xml.device_filter);
			android.util.Log.i("PV", "activity usb ok");
			applyEdgeToEdge();
			installPointer();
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
		if (instance == this)
			instance = null;

		super.onDestroy();
	}

	/**
	 * The bars become transparent and the window draws behind them, as the
	 * platform documents it. What they cover is then handed back to the
	 * application as insets, which the window acts on.
	 */
	private void applyEdgeToEdge()
	{
		Window window = getWindow();

		window.setStatusBarColor(Color.TRANSPARENT);
		window.setNavigationBarColor(Color.TRANSPARENT);

		if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
			window.setDecorFitsSystemWindows(false);

			WindowInsetsController controller = window.getInsetsController();
			if (controller != null) {
				/* Dark content underneath: the icons have to be light. */
				controller.setSystemBarsAppearance(0,
					WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS);

				/*
				 * The bars belong to this window, and coming back from
				 * another activity can leave them hidden - the viewer that
				 * was opened over this one may have taken them away. They
				 * are asked for again on every pass.
				 */
				controller.show(WindowInsets.Type.systemBars());
			}
		} else {
			window.getDecorView().setSystemUiVisibility(
				View.SYSTEM_UI_FLAG_LAYOUT_STABLE
				| View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
		}
	}

	/**
	 * Called from Qt whenever the theme changes.
	 *
	 * The window draws behind the bars, so the band they sit on carries the
	 * tone of the page underneath. The icons are light by default and vanish
	 * on a light page; the platform flag says the page behind them is light,
	 * and they are drawn dark to suit.
	 */
	public static void setThemeIsDark(boolean dark)
	{
		theme_is_dark = dark;

		if (instance != null)
			instance.applyBarTone(dark);
	}

	private void applyBarTone(boolean dark)
	{
		Window window = getWindow();
		if (window == null)
			return;

		if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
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
		} else {
			int flags = View.SYSTEM_UI_FLAG_LAYOUT_STABLE
				| View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN;
			if (!dark)
				flags |= View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
			window.getDecorView().setSystemUiVisibility(flags);
		}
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
					applyEdgeToEdge();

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
