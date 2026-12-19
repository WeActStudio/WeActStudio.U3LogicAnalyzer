/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

package com.weactstudio.u3logicanalyzer;

import android.app.Activity;
import android.content.Context;
import android.os.Build;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;

import java.lang.ref.WeakReference;

/**
 * The short buzz that answers a held finger.
 *
 * A press that has to be held - for the menu of a channel, for the word under
 * it - gives no sign of its own while the finger waits: the screen shows
 * nothing until the menu appears, and by then it is too late to tell whether
 * the press was long enough. The phone can tell.
 */
public final class Haptics
{
	private static WeakReference<Activity> activity;

	private Haptics()
	{
	}

	/** Called once the window is up; the buzz needs something to vibrate. */
	public static void attach(Activity a)
	{
		activity = new WeakReference<>(a);
	}

	/**
	 * One tick, the length of a key press.
	 *
	 * The vibrator is asked directly rather than through the system's touch
	 * feedback: that one is silent when the phone's feedback setting is off,
	 * and the sign a held finger needs is the one the application decided to
	 * give, not the one the launcher happens to allow. Twenty milliseconds is
	 * a tick; longer reads as a notification.
	 */
	public static void tick()
	{
		final Activity a = activity == null ? null : activity.get();
		if (a == null)
			return;

		try {
			Vibrator v = vibrator(a);
			if (v != null && v.hasVibrator()) {
				v.vibrate(VibrationEffect.createOneShot(20,
					VibrationEffect.DEFAULT_AMPLITUDE));
				return;
			}
		} catch (Throwable ignored) {
			/* Falls through to the window's own feedback. */
		}

		try {
			if (a.getWindow() != null && a.getWindow().getDecorView() != null) {
				a.getWindow().getDecorView().performHapticFeedback(
					android.view.HapticFeedbackConstants.LONG_PRESS);
			}
		} catch (Throwable ignored) {
			/* A phone that cannot buzz simply does not. */
		}
	}

	private static Vibrator vibrator(Context context)
	{
		if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
			VibratorManager manager = (VibratorManager)
				context.getSystemService(Context.VIBRATOR_MANAGER_SERVICE);
			return manager == null ? null : manager.getDefaultVibrator();
		}

		return (Vibrator) context.getSystemService(Context.VIBRATOR_SERVICE);
	}
}
