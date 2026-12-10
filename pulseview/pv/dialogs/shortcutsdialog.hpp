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

#ifndef PULSEVIEW_PV_DIALOGS_SHORTCUTSDIALOG_HPP
#define PULSEVIEW_PV_DIALOGS_SHORTCUTSDIALOG_HPP

#include <QDialog>
#include <QHash>
#include <QKeySequence>
#include <QString>

class QTreeWidget;
class QTreeWidgetItem;

namespace pv {
namespace dialogs {

/**
 * The keyboard shortcuts of the program, grouped by what they act on, with
 * the key of each one editable in place.
 *
 * Nothing is applied while the page is open: the edits are held here and the
 * registry is handed them only when Save is pressed. Closing the window, by
 * its button or by the X, therefore leaves every key as it was.
 */
class ShortcutsDialog : public QDialog
{
	Q_OBJECT

public:
	explicit ShortcutsDialog(QWidget *parent = nullptr);

private:
	void fill();
	void on_item_changed(QTreeWidgetItem *item, int column);
	void restore_defaults();
	void save();

	bool taken(const QString &id, const QKeySequence &keys,
		QString *label) const;

	QTreeWidget *tree_;

	/* The keys as they would be after Save. Filled from the registry when
	 * the page opens and the only thing the rows ever write to. */
	QHash<QString, QKeySequence> pending_;
	QHash<QString, QString> labels_;

	/* Set while the table is rebuilt or a cell is put back, so that neither
	 * reads back as the user editing a row. */
	bool filling_;
};

}  // namespace dialogs
}  // namespace pv

#endif  // PULSEVIEW_PV_DIALOGS_SHORTCUTSDIALOG_HPP
