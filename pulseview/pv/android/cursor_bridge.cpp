/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on libsigrok.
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

/*
 * Turns the touches on the pointer drawn by MousePointerView into mouse
 * events for the whole interface.
 *
 * The pointer used to hand QMouseEvents straight to the widget under it.
 * Both the JNI call and the view's touch callback run on the Android UI
 * thread, while the widgets live on Qt's own main thread - Qt for Android
 * runs main() on a thread of its own. The trace viewport happened to
 * survive that; a button that opens a dialog did not. The dialog was built
 * on the wrong thread, and the first flush of its backing store ended in
 * QOpenGLContext::makeCurrent with "Cannot make QOpenGLContext current in
 * a different thread" - the process aborted. That is why the pointer was
 * once cut down to the waveform.
 *
 * It now feeds Qt the way a platform plugin feeds it a mouse:
 *
 *   - QWindowSystemInterface puts the event on Qt's window-system queue.
 *     The queue is mutex protected and is drained on the Qt thread, so the
 *     event is turned into a QMouseEvent where the widgets live.
 *
 *   - The window is left null. Qt then looks for the top-level window under
 *     the point itself - the main window, a dialog, an open popup - which
 *     is what brings menus and dialogs within reach of the pointer.
 *
 * Hover, enter/leave, clicks, double clicks, focus, popups and implicit
 * mouse grabs are then all the ordinary Qt machinery. Nothing of that is
 * reimplemented here.
 *
 * Coordinates: the pointer is passed in the coordinates of its own view,
 * which is the page the windows are drawn on - they share its origin, and
 * a finger's touches arrive in the same space. The window-system interface
 * turns the point into logical coordinates with the factor of the screen,
 * so the widgets receive what a finger at that place would give them.
 */

#include <jni.h>

#include <QEvent>
#include <QPointF>
#include <QtGui/qpa/qwindowsysteminterface.h>

class QMainWindow;

namespace {

enum PointerAction {
	Hover = 0,
	LeftClick = 1,
	RightClick = 2,
	LeftDown = 3,
	LeftMove = 4,
	LeftUp = 5,
};

/*
 * One mouse event for the point under the pointer.
 *
 * The source is left as Qt's default, MouseEventNotSynthesized: this is a
 * mouse as far as the widgets are concerned. (The hover a finger leaves
 * behind is cleaned up for events marked SynthesizedByQt; a pointer that
 * stays where it was put is under the button on purpose.)
 */
void mouse(Qt::MouseButtons state, Qt::MouseButton button,
		QEvent::Type type, qreal x, qreal y)
{
	const QPointF at(x, y);
	QWindowSystemInterface::handleMouseEvent(nullptr, at, at,
		state, button, type);
}

/* A wheel event for the point under the pointer. dx and dy are in the
 * eighths of a degree Qt uses: 120 for one notch.
 *
 * A pinch travels as the control key plus a wheel turn, which the trace
 * reads as zoom. The two-finger scroll travels as a touchpad's pixel delta
 * beside the angle: a touchpad is not a wheel to the trace - its vertical
 * slide scrolls the channels up and down instead of zooming. */
void wheel(qreal x, qreal y, int dx, int dy, bool ctrl)
{
	if (dx == 0 && dy == 0)
		return;

	const QPointF at(x, y);
	QWindowSystemInterface::handleWheelEvent(nullptr, at, at,
		ctrl ? QPoint() : QPoint(dx, dy), QPoint(dx, dy),
		ctrl ? Qt::ControlModifier : Qt::NoModifier);
}

} // namespace

/* Called from the platform code once the window exists. Kept for the
 * harness: the pointer no longer needs the window for anything. */
void pv_set_pointer_window(QMainWindow *window)
{
	Q_UNUSED(window);
}

extern "C" JNIEXPORT void JNICALL
Java_com_weactstudio_u3logicanalyzer_MousePointerView_nativePointerEvent(
	JNIEnv *, jclass, jfloat x, jfloat y, jint action)
{
	switch (action) {
	case Hover:
		mouse(Qt::NoButton, Qt::NoButton, QEvent::MouseMove, x, y);
		break;

	case LeftClick:
		mouse(Qt::LeftButton, Qt::LeftButton,
			QEvent::MouseButtonPress, x, y);
		mouse(Qt::NoButton, Qt::LeftButton,
			QEvent::MouseButtonRelease, x, y);
		break;

	case RightClick:
		mouse(Qt::RightButton, Qt::RightButton,
			QEvent::MouseButtonPress, x, y);
		mouse(Qt::NoButton, Qt::RightButton,
			QEvent::MouseButtonRelease, x, y);
		break;

	case LeftDown:
		mouse(Qt::LeftButton, Qt::LeftButton,
			QEvent::MouseButtonPress, x, y);
		break;

	case LeftMove:
		mouse(Qt::LeftButton, Qt::NoButton, QEvent::MouseMove, x, y);
		break;

	case LeftUp:
		mouse(Qt::NoButton, Qt::LeftButton,
			QEvent::MouseButtonRelease, x, y);
		break;

	default:
		break;
	}
}

extern "C" JNIEXPORT void JNICALL
Java_com_weactstudio_u3logicanalyzer_MousePointerView_nativeWheelEvent(
	JNIEnv *, jclass, jfloat x, jfloat y, jint dx, jint dy, jboolean ctrl)
{
	wheel(x, y, dx, dy, ctrl == JNI_TRUE);
}
