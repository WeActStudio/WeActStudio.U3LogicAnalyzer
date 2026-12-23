package com.weactstudio.u3logicanalyzer;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;

/**
 * Mouse mode: the phone as a touch pad, and a pointer over the whole window.
 *
 * One finger slides the pointer, a tap is the left button, a long press that
 * stays put and is lifted is the right button, and a long press that moves
 * drags with the left button held. Two fingers turn the wheel, spread or
 * close to magnify, and a tap of both is the right button again.
 *
 * What the pointer does is handed to the bridge, which gives it to Qt as
 * mouse events; the interface answers exactly as it does to a mouse.
 *
 * Switched off, the view takes nothing and the interface behaves as it did.
 */
public class MousePointerView extends View
{
	static {
		/* The name of the application library, ABI suffix included: it is
		 * the file the package carries, and the one the loader is given. */
		System.loadLibrary("U3LogicAnalyzer_arm64-v8a");
	}

	/** Hands one pointer action to the bridge, at a point in screen pixels. */
	private static native void nativePointerEvent(float x, float y, int action);

	/*
	 * The language the guide is written in. Qt names the interface language
	 * when it starts and again whenever it is changed; English is what an
	 * unknown name falls back to.
	 */
	private static volatile String ui_language = "en";

	/** Called from Qt when the interface language is chosen or changed. */
	public static void setUiLanguage(String language)
	{
		ui_language = language == null ? "en" : language;
	}

	private static final String[] GUIDE_LANGS = {
		"zh_CN", "de_DE", "es_MX", "ru_RU", "en"
	};

	private static final String[] GUIDE_TITLES = {
		"鼠标模式",
		"Mausmodus",
		"Modo ratón",
		"Режим мыши",
		"Mouse mode",
	};

	private static final String[][] GUIDE_LINES = {
		{
			"单指滑动：移动指针",
			"单指轻点：左键单击",
			"长按后抬起：右键",
			"长按后拖动：按住左键拖动",
			"双指滑动：滚轮",
			"双指捏合：缩放",
			"点悬浮球：关闭鼠标模式",
		},
		{
			"Mit einem Finger ziehen: Zeiger bewegen",
			"Tippen: Linksklick",
			"Lang drücken, loslassen: Rechtsklick",
			"Lang drücken, dann ziehen: mit linker Taste ziehen",
			"Mit zwei Fingern ziehen: Rad",
			"Mit zwei Fingern kneifen: Zoomen",
			"Kugel antippen: Mausmodus aus",
		},
		{
			"Deslizar un dedo: mover el puntero",
			"Tocar: clic izquierdo",
			"Mantener pulsado y soltar: clic derecho",
			"Mantener pulsado y arrastrar: arrastrar con el botón izquierdo",
			"Deslizar dos dedos: rueda",
			"Pellizcar con dos dedos: zoom",
			"Tocar la bola: salir del modo ratón",
		},
		{
			"Провести одним пальцем: перемещение указателя",
			"Коснуться: левый щелчок",
			"Нажать и отпустить: правый щелчок",
			"Нажать и провести: перетаскивание левой кнопкой",
			"Провести двумя пальцами: колесо",
			"Свести два пальца: масштаб",
			"Коснуться шарика: выйти из режима мыши",
		},
		{
			"Slide one finger: move the pointer",
			"Tap: left click",
			"Press and hold, then lift: right click",
			"Press, hold, then drag: drag with the left button",
			"Slide two fingers: wheel",
			"Pinch two fingers: zoom",
			"Tap the ball: leave mouse mode",
		},
	};

	private static int guide_language()
	{
		final String language = ui_language;
		for (int i = 0; i < GUIDE_LANGS.length; i++)
			if (GUIDE_LANGS[i].equals(language))
				return i;
		return GUIDE_LANGS.length - 1; /* English */
	}

	/** Hands one wheel turn to the bridge: the deltas are in eighths of a degree. */
	private static native void nativeWheelEvent(float x, float y, int dx, int dy, boolean ctrl);

	private static final int ACTION_HOVER = 0;
	private static final int ACTION_LEFT_CLICK = 1;
	private static final int ACTION_RIGHT_CLICK = 2;
	private static final int ACTION_LEFT_DOWN = 3;
	private static final int ACTION_LEFT_MOVE = 4;
	private static final int ACTION_LEFT_UP = 5;

	/* A finger travels almost twice as far as the pointer does, which is what
	 * makes a small target reachable: the same tuning a touch pad uses. */
	private static final float Gain = 1.8f;

	/*
	 * Every length below is in dp and multiplied by the screen density when
	 * the view is built. A slop left in physical pixels swallows every tap on
	 * a dense screen, and a target left in physical pixels is a dot on one.
	 */
	private static final float TapSlopDp = 8.0f;
	private static final float TwoFingerSlopDp = 12.0f;
	private static final float WheelStepDp = 24.0f;
	private static final float PinchStartDp = 14.0f;
	private static final float BallRadiusDp = 16.0f;
	private static final float BallTouchDp = 30.0f;
	private static final float BallMarginDp = 10.0f;

	/* The arrow the pointer is drawn as, and the one on the ball; the first
	 * is what a mouse cursor is worth on this screen, the second only has to
	 * say what the ball does. */
	private static final float ArrowDp = 10.0f;
	private static final float GlyphDp = 9.0f;

	private static final long HoverIntervalMs = 80;

	/* A finger that stays put this long has stopped being a tap: lifting it
	 * is the right button, moving it drags with the left one. */
	private static final long HoldMs = 450;

	/* One wheel notch for a change of this much in log2(distance between the
	 * fingers); the notch then goes over as the matching angle of a wheel
	 * event, where the waveform turns delta/250 of it into 2^steps of zoom. */
	private static final float PinchNotch = 0.08f;
	private static final float ZoomAnglePerLog2 = 250.0f;

	/* The arrow is drawn in a box 34 units tall; this is the scale that turns
	 * the box into ArrowDp. */
	private static final float ArrowUnits = 34.0f;

	private final float density;
	private final float tap_slop;
	private final float two_slop;
	private final float wheel_step;
	private final float pinch_start;
	private final float ball_radius;
	private final float ball_touch;
	private final float ball_margin;
	private final float arrow_scale;
	private final float glyph_scale;

	private final Paint outline = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint ball_on = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint ball_off = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint ball_rim = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint glyph_on = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint glyph_off = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Path arrow = new Path();

	/* The hold wait runs on the UI thread, where the touches arrive. */
	private final Handler handler = new Handler(Looper.getMainLooper());

	private boolean armed;
	private boolean placed;

	/* Where the arrow points, in this view's coordinates. */
	private float pointer_x;
	private float pointer_y;

	/* Where the finger was at the last move, and where it went down. */
	private float last_x;
	private float last_y;
	private float down_x;
	private float down_y;

	private boolean moved;
	private boolean two_fingers;

	/* A single-finger gesture that is down, and whether its hold has fired
	 * and whether the left button it stands for has gone down for a drag. */
	private boolean pressed;
	private boolean holding;
	private boolean dragging;

	/* Two-finger state: a gesture that began with two fingers stays one
	 * until every finger has lifted. */
	private boolean multi;
	private boolean multi_scrolled;
	private boolean pinch_mode;
	private boolean wheel_mode;
	private boolean wheel_horizontal;
	private float multi_down_x;
	private float multi_down_y;
	private float multi_x;
	private float multi_y;
	private float multi_accum;
	private float pinch_base;
	private float pinch_last;
	private float pinch_accum;

	/* The switch itself: a ball the finger can put anywhere, which snaps to
	 * the nearer edge when it is let go. */
	private float ball_x;
	private float ball_y;
	private boolean dragging_ball;
	private float ball_grab_x;
	private float ball_grab_y;
	private float ball_down_x;
	private float ball_down_y;

	private long last_hover_ms;

	private final Runnable hold_task = new Runnable() {
		@Override
		public void run()
		{
			if (!pressed || moved || two_fingers)
				return;

			/* The finger has stayed put for the whole wait. From here on a
			 * lift is the right button, and a move starts a drag. */
			holding = true;
			Haptics.tick();
			invalidate();
		}
	};

	/* Sends the hover for where the pointer came to rest, when the last
	 * move was too soon after the one before it to be worth an event. */
	private final Runnable hover_task = new Runnable() {
		@Override
		public void run()
		{
			last_hover_ms = SystemClock.uptimeMillis();
			deliver(ACTION_HOVER);
		}
	};

	/* The guide that comes up when the pointer is switched on: what each
	 * gesture does, drawn over the window by this view. */
	private static final long GuideMs = 8000;
	private boolean guide_visible;
	private boolean guide_swallow;
	private final Paint guide_panel = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint guide_title = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint guide_line = new Paint(Paint.ANTI_ALIAS_FLAG);

	private final Runnable guide_task = new Runnable() {
		@Override
		public void run()
		{
			guide_visible = false;
			invalidate();
		}
	};

	/*
	 * Puts the arrow and the switch at the edge they are nearest to.
	 *
	 * Coming back from another activity the window may have been laid out
	 * while it was a strip, and both were pulled into it; this is what the
	 * user sees as "the pointer is in the middle".
	 */
	public void snapToEdge()
	{
		if (!placed)
			return;

		final int width = getWidth();
		if (width <= 0)
			return;

		final float margin = ball_radius + ball_margin;
		final float middle = width / 2.0f;

		/* The ball belongs at the edge; the arrow stays where it was left,
		 * inside the screen. */
		pointer_x = clamp(pointer_x, 0.0f, max_x());
		pointer_y = clamp(pointer_y, 0.0f, max_y());

		ball_x = (ball_x < middle) ? margin : width - margin;
		ball_y = clamp(ball_y, ball_touch,
			Math.max(ball_touch, getHeight() - ball_touch));

		invalidate();
	}

	public MousePointerView(Context context)
	{
		super(context);

		density = getResources().getDisplayMetrics().density;

		tap_slop = TapSlopDp * density;
		two_slop = TwoFingerSlopDp * density;
		wheel_step = WheelStepDp * density;
		pinch_start = PinchStartDp * density;
		ball_radius = BallRadiusDp * density;
		ball_touch = BallTouchDp * density;
		ball_margin = BallMarginDp * density;
		arrow_scale = ArrowDp * density / ArrowUnits;
		/* The arrow on the ball answers to its own measure: sized with the
		 * ball it grew into a pointer, which is not what it is. */
		glyph_scale = GlyphDp * density / ArrowUnits;

		outline.setStyle(Paint.Style.STROKE);
		/* A cursor is a white shape with a thin dark edge, the way every
		 * desktop draws one; the edge only has to separate the white from
		 * whatever is behind it, so it stays hairline-thin. */
		outline.setStrokeWidth(0.8f * density);
		outline.setColor(Color.BLACK);

		fill.setStyle(Paint.Style.FILL);
		fill.setColor(Color.WHITE);

		ball_on.setColor(Color.parseColor("#E6FFB300"));
		ball_off.setColor(Color.parseColor("#E64A4A4A"));

		/* The ball sits on a dark trace and has to be found without looking
		 * for it; the rim is what separates it from whatever is behind. */
		ball_rim.setStyle(Paint.Style.STROKE);
		ball_rim.setStrokeWidth(1.5f * density);
		ball_rim.setColor(Color.parseColor("#8CFFFFFF"));

		glyph_on.setColor(Color.parseColor("#202020"));
		glyph_off.setColor(Color.parseColor("#F0F0F0"));

		guide_panel.setColor(Color.parseColor("#E61C1C1C"));
		guide_title.setColor(Color.WHITE);
		guide_title.setTextSize(13.0f * density);
		guide_title.setFakeBoldText(true);
		guide_title.setTextAlign(Paint.Align.CENTER);
		guide_line.setColor(Color.parseColor("#F0E6E6E6"));
		guide_line.setTextSize(11.5f * density);
		guide_line.setTextAlign(Paint.Align.CENTER);

		/* The desktop arrow: narrow, with the short tail a Windows cursor has,
		 * running down to y = 34. */
		arrow.moveTo(0.0f, 0.0f);
		arrow.lineTo(0.0f, 31.0f);
		arrow.lineTo(8.0f, 23.0f);
		arrow.lineTo(14.0f, 34.0f);
		arrow.lineTo(19.5f, 32.0f);
		arrow.lineTo(13.5f, 21.0f);
		arrow.lineTo(23.0f, 21.0f);
		arrow.close();

		setBackgroundColor(Color.TRANSPARENT);
	}

	/** On: every touch moves the pointer. Off: every touch reaches the app. */
	public void setArmed(boolean armed)
	{
		if (this.armed == armed)
			return;

		this.armed = armed;

		/* Switched on, the arrow is put in the middle of the screen: the
		 * first place a hand looks for it, and the middle of the trace. */
		if (armed && getWidth() > 0 && getHeight() > 0) {
			pointer_x = getWidth() / 2.0f;
			pointer_y = getHeight() / 2.0f;
		}

		/* And a guide of the gestures comes up for a few seconds, or until
		 * the first touch puts it away. */
		handler.removeCallbacks(guide_task);
		guide_swallow = false;
		guide_visible = armed;
		if (armed)
			handler.postDelayed(guide_task, GuideMs);

		Haptics.tick();
		invalidate();
	}

	public boolean isArmed()
	{
		return armed;
	}

	@Override
	protected void onSizeChanged(int width, int height, int old_width,
		int old_height)
	{
		super.onSizeChanged(width, height, old_width, old_height);

		/* The first pass reports a surface of no size; measuring the ball
		 * against it puts it off the left edge for good. */
		if (width <= 0 || height <= 0)
			return;

		if (!placed) {
			placed = true;
			ball_x = width - ball_radius - ball_margin;
			ball_y = height / 2.0f;

			/* The arrow starts in the middle of the screen. */
			pointer_x = width / 2.0f;
			pointer_y = height / 2.0f;
		} else if (old_width > 0 && old_height > 0
			&& (old_width != width || old_height != height)) {
			/*
			 * The surface is laid out again on every resume, and for a moment
			 * after one it can still be the size it had while the display
			 * was asleep. Clamping alone would leave the ball and the pointer
			 * inside that strip - in the middle of the screen once the
			 * surface is whole again - so they keep their share of it.
			 */
			pointer_x = pointer_x * width / old_width;
			pointer_y = pointer_y * height / old_height;
			ball_x = ball_x * width / old_width;
			ball_y = ball_y * height / old_height;
		}

		pointer_x = clamp(pointer_x, 0.0f, max_x());
		pointer_y = clamp(pointer_y, 0.0f, max_y());
		ball_x = clamp(ball_x, ball_radius + ball_margin,
			Math.max(ball_radius + ball_margin,
				width - ball_radius - ball_margin));
		ball_y = clamp(ball_y, ball_touch,
			Math.max(ball_touch, height - ball_touch));
	}

	@Override
	protected void onDraw(Canvas canvas)
	{
		super.onDraw(canvas);

		/* The switch is drawn here rather than placed as a second view: armed,
		 * this view covers the screen and would swallow its touches. */
		canvas.drawCircle(ball_x, ball_y, ball_radius,
			armed ? ball_on : ball_off);
		canvas.drawCircle(ball_x, ball_y, ball_radius, ball_rim);

		/* A small arrow on the ball: it says "mouse" without a word. */
		canvas.save();
		canvas.translate(ball_x - 13.0f * glyph_scale, ball_y - 17.0f * glyph_scale);
		canvas.scale(glyph_scale, glyph_scale);
		canvas.drawPath(arrow, armed ? glyph_on : glyph_off);
		canvas.restore();

		if (!armed)
			return;

		canvas.save();
		canvas.translate(pointer_x, pointer_y);
		canvas.scale(arrow_scale, arrow_scale);
		canvas.drawPath(arrow, fill);
		canvas.drawPath(arrow, outline);
		canvas.restore();

		if (guide_visible)
			draw_guide(canvas);
	}

	private void draw_guide(Canvas canvas)
	{
		final int language = guide_language();
		final String title = GUIDE_TITLES[language];
		final String[] lines = GUIDE_LINES[language];

		final float pad = 22.0f * density;
		final float line_h = guide_line.getTextSize() * 1.65f;
		final float title_h = guide_title.getTextSize() * 1.75f;

		float text_w = guide_title.measureText(title);
		for (String line : lines)
			text_w = Math.max(text_w, guide_line.measureText(line));

		final float w = text_w + 2.0f * pad;
		final float h = 2.0f * pad + title_h + lines.length * line_h;
		final float cx = getWidth() / 2.0f;
		final float left = cx - w / 2.0f;
		final float top = getHeight() / 2.0f - h / 2.0f;

		canvas.drawRoundRect(left, top, left + w, top + h,
			12.0f * density, 12.0f * density, guide_panel);

		canvas.drawText(title, cx, top + pad - guide_title.ascent(),
			guide_title);

		float baseline = top + pad + title_h - guide_line.ascent();
		for (String line : lines) {
			canvas.drawText(line, cx, baseline, guide_line);
			baseline += line_h;
		}
	}

	private float max_x()
	{
		/* The tip may reach the last pixel of the screen: a scroll bar sits
		 * against the right edge, and a pointer kept an arrow's width away
		 * from it can never touch one. */
		return Math.max(0.0f, getWidth() - 1.0f);
	}

	private float max_y()
	{
		return Math.max(0.0f, getHeight() - 1.0f);
	}

	/*
	 * The pointer is handed over in the coordinates of this view, the page
	 * the windows are drawn on: it starts where they start, so a point here
	 * is a point of the window system - the space a finger's touch has.
	 * Screen coordinates would carry the place of the page on the display
	 * instead: the band the system bars take, and the bar a camera cutout
	 * letterboxes beside, which differ from phone to phone.
	 */
	private void deliver(int action)
	{
		nativePointerEvent(pointer_x, pointer_y, action);
	}

	private void deliver_wheel(int dx, int dy, boolean ctrl)
	{
		nativeWheelEvent(pointer_x, pointer_y, dx, dy, ctrl);
	}

	private void hover()
	{
		final long now = SystemClock.uptimeMillis();
		final long wait = HoverIntervalMs - (now - last_hover_ms);
		if (wait > 0) {
			/* Too soon after the last one. A burst of moves collapses into
			 * what the screen can keep up with, but the pointer may come to
			 * rest before the interval is out, and the control under the
			 * arrow has to hear where it stopped. */
			handler.removeCallbacks(hover_task);
			handler.postDelayed(hover_task, wait);
			return;
		}

		last_hover_ms = now;
		deliver(ACTION_HOVER);
	}

	private boolean on_toggle(float x, float y)
	{
		final float dx = x - ball_x;
		final float dy = y - ball_y;

		/* The target is wider than the ball: a finger that lands on the rim
		 * has hit the switch. */
		return dx * dx + dy * dy <= ball_touch * ball_touch;
	}

	/* Let go near an edge, the ball settles against it; anywhere else it stays
	 * where the finger put it. */
	private void settle_ball()
	{
		if (ball_x < getWidth() / 2.0f)
			ball_x = ball_radius + ball_margin;
		else
			ball_x = getWidth() - ball_radius - ball_margin;

		ball_y = clamp(ball_y, ball_touch,
			Math.max(ball_touch, getHeight() - ball_touch));

		invalidate();
	}

	private void move_pointer(float dx, float dy)
	{
		/* Relative: the pointer is pushed by the finger rather than jumping
		 * to it, which is what makes a small target reachable. */
		pointer_x = clamp(pointer_x + dx * Gain, 0.0f, max_x());
		pointer_y = clamp(pointer_y + dy * Gain, 0.0f, max_y());
		invalidate();
	}

	private void end_gesture()
	{
		pressed = false;
		holding = false;
		dragging = false;
		moved = false;
		two_fingers = false;
		multi = false;
		multi_scrolled = false;
		pinch_mode = false;
		wheel_mode = false;
		invalidate();
	}

	private void move_one_finger(MotionEvent event)
	{
		final float x = event.getX();
		final float y = event.getY();
		final float dx = x - last_x;
		final float dy = y - last_y;

		if (holding) {
			/*
			 * The hold has fired: the finger now stands for the left button
			 * held down. Inside the slop it only rests; past it the press
			 * goes over, and from there on the pointer is carried along
			 * with the button down.
			 */
			if (!dragging) {
				if (Math.abs(x - down_x) <= tap_slop
					&& Math.abs(y - down_y) <= tap_slop) {
					return;
				}

				dragging = true;
				last_x = x;
				last_y = y;
				Haptics.tick();
				deliver(ACTION_LEFT_DOWN);
				return;
			}

			last_x = x;
			last_y = y;
			move_pointer(dx, dy);
			deliver(ACTION_LEFT_MOVE);
			return;
		}

		last_x = x;
		last_y = y;

		if (Math.abs(x - down_x) > tap_slop
			|| Math.abs(y - down_y) > tap_slop) {
			moved = true;
			handler.removeCallbacks(hold_task);
		}

		move_pointer(dx, dy);

		/* Hover follows the pointer, so the measurement under it and the
		 * highlight of any control it crosses follow too; it is rate
		 * limited, or the trace spends the whole frame redrawing and the
		 * next touch times out. */
		hover();
	}

	private static float finger_distance(MotionEvent event)
	{
		final float dx = event.getX(0) - event.getX(1);
		final float dy = event.getY(0) - event.getY(1);
		return (float) Math.sqrt(dx * dx + dy * dy);
	}

	private void begin_two_fingers(MotionEvent event)
	{
		multi_down_x = (event.getX(0) + event.getX(1)) / 2.0f;
		multi_down_y = (event.getY(0) + event.getY(1)) / 2.0f;
		multi_x = multi_down_x;
		multi_y = multi_down_y;
		multi_accum = 0.0f;
		pinch_base = finger_distance(event);
		pinch_last = pinch_base;
		pinch_accum = 0.0f;
		pinch_mode = false;
		wheel_mode = false;
		wheel_horizontal = false;
		multi_scrolled = false;
	}

	private void move_two_fingers(MotionEvent event)
	{
		final float x = (event.getX(0) + event.getX(1)) / 2.0f;
		final float y = (event.getY(0) + event.getY(1)) / 2.0f;
		final float dx = x - multi_x;
		final float dy = y - multi_y;
		multi_x = x;
		multi_y = y;

		final float distance = finger_distance(event);

		/* Whether this event is the one that names the gesture: the travel
		 * it carries is already in multi_accum then and must not be added
		 * to it a second time. */
		boolean locked_now = false;

		if (!pinch_mode && !wheel_mode) {
			/*
			 * Which gesture this is gets decided once, from what the
			 * fingers did first: spread or closed for a pinch, travelled
			 * together for the wheel. Two fingers sliding together are
			 * never perfectly in step, so a small change in their distance
			 * does not make it a pinch: the fingers have to open or close
			 * by a quarter of their spacing on top of the slop before the
			 * drag counts as one. Until then it may still be a two-finger
			 * tap.
			 */
			final float opening = Math.abs(distance - pinch_base);
			if (opening > pinch_start
				&& opening > pinch_base * 0.25f) {
				pinch_mode = true;
				pinch_last = distance;
			} else if (Math.abs(y - multi_down_y) > two_slop
				|| Math.abs(x - multi_down_x) > two_slop) {
				wheel_mode = true;
				wheel_horizontal = Math.abs(x - multi_down_x)
					> Math.abs(y - multi_down_y);
				multi_accum = wheel_horizontal
					? (x - multi_down_x) : (y - multi_down_y);
				locked_now = true;
			} else {
				return;
			}
			multi_scrolled = true;
			Haptics.tick();
		}

		if (pinch_mode) {
			if (pinch_last > 0.0f && distance > 0.0f) {
				pinch_accum += (float) (Math.log(distance / pinch_last)
					/ Math.log(2.0));
			}
			pinch_last = distance;

			if (Math.abs(pinch_accum) < PinchNotch)
				return;

			int delta = Math.round(pinch_accum * ZoomAnglePerLog2);
			if (delta == 0)
				delta = pinch_accum > 0.0f ? 1 : -1;
			pinch_accum -= delta / ZoomAnglePerLog2;

			deliver_wheel(0, delta, true);
			return;
		}

		if (wheel_mode) {
			if (!locked_now)
				multi_accum += wheel_horizontal ? dx : dy;

			while (Math.abs(multi_accum) >= wheel_step) {
				final int dir = multi_accum > 0.0f ? 1 : -1;
				multi_accum -= dir * wheel_step;

				/* The wheel turns under the pointer, the way a mouse's
				 * does: whatever the arrow rests on is what scrolls. */
				if (wheel_horizontal)
					deliver_wheel(dir * 120, 0, false);
				else
					deliver_wheel(0, dir * 120, false);
			}
		}
	}

	@Override
	public boolean onTouchEvent(MotionEvent event)
	{
		final int action = event.getActionMasked();

		/* The switch works whether the mode is on or off, which is the only
		 * way back out of it. */
		if (action == MotionEvent.ACTION_DOWN && on_toggle(event.getX(), event.getY())) {
			dragging_ball = true;
			ball_down_x = event.getX();
			ball_down_y = event.getY();
			ball_grab_x = ball_x - event.getX();
			ball_grab_y = ball_y - event.getY();
			return true;
		}

		if (dragging_ball) {
			switch (action) {
			case MotionEvent.ACTION_MOVE:
				ball_x = event.getX() + ball_grab_x;
				ball_y = event.getY() + ball_grab_y;
				invalidate();
				return true;

			case MotionEvent.ACTION_UP: {
				dragging_ball = false;

				final float travel_x = Math.abs(event.getX() - ball_down_x);
				final float travel_y = Math.abs(event.getY() - ball_down_y);

				/* A tap on the ball toggles; anything longer was a move. */
				if (travel_x < tap_slop && travel_y < tap_slop)
					setArmed(!armed);
				else
					settle_ball();

				return true;
			}

			case MotionEvent.ACTION_CANCEL:
				dragging_ball = false;
				return true;

			default:
				return true;
			}
		}

		if (!armed)
			return false;

		/* The first touch puts the guide away, and does nothing else. */
		if (guide_visible) {
			guide_visible = false;
			guide_swallow = true;
			handler.removeCallbacks(guide_task);
			invalidate();
			return true;
		}
		if (guide_swallow) {
			if (action == MotionEvent.ACTION_UP
				|| action == MotionEvent.ACTION_CANCEL)
				guide_swallow = false;
			return true;
		}

		switch (action) {
		case MotionEvent.ACTION_DOWN:
			last_x = event.getX();
			last_y = event.getY();
			down_x = last_x;
			down_y = last_y;
			moved = false;
			two_fingers = false;
			holding = false;
			dragging = false;
			multi = false;
			multi_scrolled = false;
			pressed = true;
			handler.removeCallbacks(hold_task);
			handler.postDelayed(hold_task, HoldMs);
			invalidate();
			return true;

		case MotionEvent.ACTION_POINTER_DOWN:
			/* The second finger turns the rest of the gesture into one of
			 * the interface's own: a tap that had begun cannot be a click. */
			handler.removeCallbacks(hold_task);
			holding = false;
			two_fingers = true;
			multi = true;
			begin_two_fingers(event);
			return true;

		case MotionEvent.ACTION_POINTER_UP:
			/* A finger is still on the glass: the gesture carries on as the
			 * two-finger one, and what is left of it must not be read as a
			 * new single-finger move. */
			return true;

		case MotionEvent.ACTION_MOVE:
			if (event.getPointerCount() >= 2) {
				move_two_fingers(event);
				return true;
			}
			if (multi)
				return true;
			move_one_finger(event);
			return true;

		case MotionEvent.ACTION_UP:
			pressed = false;
			handler.removeCallbacks(hold_task);

			if (multi) {
				/* Both fingers touched and lifted without travelling: the
				 * right button. */
				if (two_fingers && !multi_scrolled) {
					Haptics.tick();
					deliver(ACTION_RIGHT_CLICK);
				}

				end_gesture();
				return true;
			}

			/* The last stretch of a travel can ride on the up event alone:
			 * the moves are sampled by the frame, and the one nearest the
			 * lift need not be delivered before the lift is. */
			move_one_finger(event);

			if (dragging) {
				dragging = false;
				holding = false;
				deliver(ACTION_LEFT_UP);
				invalidate();
				return true;
			}

			if (holding) {
				/* Held still and lifted: the right button. */
				holding = false;
				Haptics.tick();
				deliver(ACTION_RIGHT_CLICK);
				invalidate();
				return true;
			}

			if (!moved) {
				Haptics.tick();
				deliver(ACTION_LEFT_CLICK);
			}

			moved = false;
			invalidate();
			return true;

		case MotionEvent.ACTION_CANCEL:
			pressed = false;
			handler.removeCallbacks(hold_task);
			if (dragging) {
				dragging = false;
				deliver(ACTION_LEFT_UP);
			}
			end_gesture();
			return true;

		default:
			return false;
		}
	}

	private static float clamp(float value, float low, float high)
	{
		return value < low ? low : (value > high ? high : value);
	}
}
