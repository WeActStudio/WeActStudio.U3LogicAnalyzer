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

#include <QAbstractButton>
#include <QAction>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QSettings>
#include <QShortcut>

#include "shortcuts.hpp"

namespace pv {

namespace {
const char *const settings_prefix = "shortcuts/";

/*
 * An action carries its mnemonic as "(&O)", which is noise in a list that
 * has no menu to underline it in. The whole bracket goes, not just the
 * ampersand, or the row would read "Open (O)...".
 */
QString cleaned(const QString &text)
{
	QString result = text;

	result.remove(QRegularExpression(QStringLiteral("\\(\\s*&\\w\\s*\\)")));
	result.remove(QLatin1Char('&'));

	return result;
}

QString source_text(QObject *object)
{
	if (QAction *action = qobject_cast<QAction *>(object))
		return cleaned(action->text());

	if (QAbstractButton *button = qobject_cast<QAbstractButton *>(object))
		return cleaned(button->text());

	return QString();
}
}  // namespace

bool Shortcuts::Binding::alive() const
{
	return action || shortcut || button;
}

void Shortcuts::Binding::apply(const QKeySequence &keys) const
{
	if (action)
		action->setShortcut(keys);
	else if (shortcut)
		shortcut->setKey(keys);
	else if (button)
		button->setShortcut(keys);
}

QString Shortcuts::Entry::label() const
{
	const QString text = source_text(source);

	if (!text.isEmpty())
		return text;

	/* The fallback is written in English where it is bound; the page
	 * translates it, so a wording that never changes on screen - the start
	 * button says either "Start" or "Stop" - can still be listed. */
	return QCoreApplication::translate("pv::dialogs::ShortcutsDialog",
		fallback_label.toUtf8().constData());
}

Shortcuts::Shortcuts() :
	QObject(nullptr)
{
}

Shortcuts &Shortcuts::get()
{
	static Shortcuts instance;

	return instance;
}

Shortcuts::Entry &Shortcuts::entry(const QString &id, const QString &group,
	const QString &label, const QKeySequence &builtin)
{
	auto it = entries_.find(id);

	if (it != entries_.end())
		return it.value();

	Entry fresh;
	fresh.group = group;
	fresh.fallback_label = label;
	fresh.builtin = builtin;

	QSettings settings;
	const QString key = QLatin1String(settings_prefix) + id;

	/*
	 * A key that is present but empty means the user cleared it, which is
	 * not the same as never having touched it.
	 */
	fresh.current = settings.contains(key)
		? QKeySequence::fromString(settings.value(key).toString(),
			QKeySequence::PortableText)
		: builtin;

	order_.append(id);

	return entries_.insert(id, fresh).value();
}

void Shortcuts::bind_action(const QString &id, const QString &group,
	QAction *action, const QKeySequence &builtin)
{
	Entry &e = entry(id, group, QString(), builtin);

	e.source = action;

	Binding binding;
	binding.action = action;
	e.bindings.append(binding);

	if (action)
		action->setShortcut(e.current);
}

void Shortcuts::bind_button(const QString &id, const QString &group,
	const QString &label, QAbstractButton *button,
	const QKeySequence &builtin)
{
	Entry &e = entry(id, group, label, builtin);

	/* A caller that names the function itself outranks the button: the
	 * start button is labelled "Start" or "Stop" depending on what it will
	 * do next, which is no name for a row of the shortcuts page. */
	if (label.isEmpty())
		e.source = button;

	Binding binding;
	binding.button = button;
	e.bindings.append(binding);

	if (button)
		button->setShortcut(e.current);
}

void Shortcuts::bind_shortcut(const QString &id, const QString &group,
	const QString &label, QShortcut *shortcut,
	const QKeySequence &builtin)
{
	Entry &e = entry(id, group, label, builtin);

	if (!e.source)
		e.source = shortcut;

	Binding binding;
	binding.shortcut = shortcut;
	e.bindings.append(binding);

	if (shortcut)
		shortcut->setKey(e.current);
}

QList<Shortcuts::Row> Shortcuts::rows() const
{
	/* The page lists the groups in the order the toolbar does, so that the
	 * eye finds them where it expects them. */
	static const QStringList group_order = {
		QStringLiteral("file"), QStringLiteral("capture"),
		QStringLiteral("decode"), QStringLiteral("view"),
		QStringLiteral("edit"), QStringLiteral("application")
	};

	QList<Row> result;

	for (const QString &group : group_order) {
		for (const QString &id : order_) {
			auto found = entries_.constFind(id);

			if (found == entries_.constEnd() || found.value().group != group)
				continue;

			const Entry &e = found.value();

			bool live = false;
			for (const Binding &b : e.bindings)
				live = live || b.alive();

			if (!live)
				continue;

			Row row;
			row.id = id;
			row.group = e.group;
			row.label = e.label();
			row.keys = e.current;
			row.builtin = e.builtin;
			result.append(row);
		}
	}

	return result;
}

QKeySequence Shortcuts::keys(const QString &id) const
{
	auto it = entries_.constFind(id);

	return it == entries_.constEnd() ? QKeySequence() : it.value().current;
}

bool Shortcuts::set_keys(const QString &id, const QKeySequence &keys,
	QString *clash)
{
	auto it = entries_.find(id);

	if (it == entries_.end())
		return false;

	if (!keys.isEmpty()) {
		for (auto other = entries_.constBegin();
			other != entries_.constEnd(); ++other) {
			if (other.key() == id)
				continue;
			if (other.value().current != keys)
				continue;

			if (clash)
				*clash = other.value().label();

			return false;
		}
	}

	Entry &e = it.value();
	e.current = keys;
	apply_all(e);

	QSettings settings;
	settings.setValue(QLatin1String(settings_prefix) + id,
		keys.toString(QKeySequence::PortableText));

	return true;
}

void Shortcuts::commit(const QHash<QString, QKeySequence> &values)
{
	QSettings settings;

	for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
		auto found = entries_.find(it.key());

		if (found == entries_.end() || found.value().current == it.value())
			continue;

		found.value().current = it.value();
		apply_all(found.value());

		settings.setValue(QLatin1String(settings_prefix) + it.key(),
			it.value().toString(QKeySequence::PortableText));
	}
}

void Shortcuts::restore_all()
{
	QSettings settings;

	for (auto it = entries_.begin(); it != entries_.end(); ++it) {
		Entry &e = it.value();

		e.current = e.builtin;
		apply_all(e);

		settings.remove(QLatin1String(settings_prefix) + it.key());
	}
}

void Shortcuts::apply_all(Entry &e)
{
	for (Binding &b : e.bindings)
		if (b.alive())
			b.apply(e.current);
}

}  // namespace pv
