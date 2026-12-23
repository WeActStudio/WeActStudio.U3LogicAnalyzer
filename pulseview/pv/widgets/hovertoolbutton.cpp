#include "hovertoolbutton.hpp"
#include <QMenu>
#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <pv/util.hpp>
#include <QDebug>

namespace pv {
namespace widgets {

HoverToolButton::HoverToolButton(QWidget *parent):
	QToolButton(parent)
{

}

void HoverToolButton::setMenu(QMenu *menu)
{
    m_menu = menu;
    QToolButton::setMenu(menu);

    if (m_menu) {
        m_menu->installEventFilter(this);
    }
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void HoverToolButton::enterEvent(QEnterEvent *event)
#else
void HoverToolButton::enterEvent(QEvent *event)
#endif
{
    QToolButton::enterEvent(event);

#ifndef Q_OS_ANDROID
	/*
	 * On a desk the menu opens as the mouse comes over the button. A
	 * finger has no hover: the "enter" it sends is the beginning of the
	 * press itself, and a menu opened from there runs an event loop of
	 * its own inside that press. The press is only handed over once the
	 * menu has been put away again - the finger has been lifted long
	 * before, and the button is left believing it was pressed. A later
	 * tap is then read as a click on the button, and the button of the
	 * decoded results, whose click opens the tabular view, opened it by
	 * itself after a couple of taps.
	 */
	/* A disabled button has nothing to offer. "Model" is disabled while a
	 * capture runs, "Decoding Result" is not. */
	if (isEnabled())
		QToolButton::showMenu();
#endif
}

bool HoverToolButton::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_menu && event->type() == QEvent::Hide) {
        QToolButton::setAttribute(Qt::WA_UnderMouse, false);
        /* Qt 6.3 wants the scene and global positions told apart, Qt 5
         * has no such constructor. */
#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
        QHoverEvent hoverEvent(QEvent::HoverLeave, QPointF(10, 10), QPointF(10, 10), QPointF(0, 0));
#else
        QHoverEvent hoverEvent(QEvent::HoverLeave, QPointF(10, 10), QPointF(0, 0));
#endif
        QCoreApplication::sendEvent(this, &hoverEvent);
        setDown(false);

        return false;
    }

    if (m_menu && m_menu->isVisible() && event->type() == QEvent::MouseMove) {
        QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
        QPoint globalPos = pv::util::mouse_global_position(mouseEvent);

        QRect menuRect = m_menu->geometry();
        QRect btnRect  = geometry();
        btnRect.moveTo(mapToGlobal(QPoint(0, 0)));

        if (!menuRect.contains(globalPos) && !btnRect.contains(globalPos)) {
            m_menu->close();
        }
        return false;  // Do not intercept, let the event propagate
    }

    return false;
}

}  // namespace widgets
}  // namespace pv
