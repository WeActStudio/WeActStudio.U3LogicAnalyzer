/*
 * This file is part of the PulseView project.
 *
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>.
 */

#ifndef PULSEVIEW_PV_SHORTCUTS_HPP
#define PULSEVIEW_PV_SHORTCUTS_HPP

#include <functional>

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

class QAction;
class QAbstractButton;
class QShortcut;

namespace pv {

/**
 * Every keyboard shortcut of the program, in one table.
 *
 * An action binds itself once, with an identifier that never changes and the
 * key it was built with. The table then holds the key that is actually in
 * effect, which may have been changed on the shortcuts page, and hands it to
 * everything that binds under the same identifier: the three "save" actions
 * share one key without having to know about each other.
 */
class Shortcuts : public QObject
{
	Q_OBJECT

public:
	/** One line of the shortcuts page. */
	struct Row {
		QString id;
		QString group;
		QString label;
		QKeySequence keys;
		QKeySequence builtin;
	};

	static Shortcuts &get();

	/*
	 * Binding is done while the widgets are built, so a saved key reaches
	 * them before the window is shown.
	 */
	void bind_action(const QString &id, const QString &group,
		QAction *action, const QKeySequence &builtin);
	void bind_button(const QString &id, const QString &group,
		const QString &label, QAbstractButton *button,
		const QKeySequence &builtin);
	void bind_shortcut(const QString &id, const QString &group,
		const QString &label, QShortcut *shortcut,
		const QKeySequence &builtin);

	QList<Row> rows() const;

	QKeySequence keys(const QString &id) const;

	/**
	 * Gives every binding of @a id the key @a keys and remembers it. Returns
	 * false, filling @a clash with the label of the entry that already holds
	 * that key, when the change would leave two rows on the same keys.
	 */
	bool set_keys(const QString &id, const QKeySequence &keys, QString *clash);

	/**
	 * Applies a whole page of keys at once, as the shortcuts dialog hands
	 * them over. The pairs have already been checked against each other
	 * there, so no clash is looked for here - that also lets two rows swap
	 * keys, which one call at a time would refuse halfway through.
	 */
	void commit(const QHash<QString, QKeySequence> &values);

	void restore_all();

private:
	Shortcuts();

	struct Binding {
		QPointer<QAction> action;
		QPointer<QShortcut> shortcut;
		QPointer<QAbstractButton> button;

		bool alive() const;
		void apply(const QKeySequence &keys) const;
	};

	struct Entry {
		QString group;
		QString fallback_label;
		QPointer<QObject> source;
		QKeySequence builtin;
		QKeySequence current;
		QList<Binding> bindings;

		QString label() const;
	};

	Entry &entry(const QString &id, const QString &group,
		const QString &label, const QKeySequence &builtin);

	void apply_all(Entry &entry);

	QHash<QString, Entry> entries_;
	QStringList order_;
};

}  // namespace pv

#endif  // PULSEVIEW_PV_SHORTCUTS_HPP
