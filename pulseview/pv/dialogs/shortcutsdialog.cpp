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

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <pv/shortcuts.hpp>

#include "shortcutsdialog.hpp"

namespace pv {
namespace dialogs {

namespace {

const char *const dialog_context = "pv::dialogs::ShortcutsDialog";

QString group_name(const QString &group)
{
	if (group == QLatin1String("file"))
		return QCoreApplication::translate(dialog_context, "File");
	if (group == QLatin1String("capture"))
		return QCoreApplication::translate(dialog_context, "Capture");
	if (group == QLatin1String("decode"))
		return QCoreApplication::translate(dialog_context, "Decode");
	if (group == QLatin1String("view"))
		return QCoreApplication::translate(dialog_context, "View");
	if (group == QLatin1String("edit"))
		return QCoreApplication::translate(dialog_context, "Edit");

	return QCoreApplication::translate(dialog_context, "Application");
}

/*
 * A key sequence is not typed, it is pressed: the cell edits through a
 * QKeySequenceEdit, which records the combination instead of parsing text.
 */
class SequenceDelegate : public QStyledItemDelegate
{
public:
	explicit SequenceDelegate(QObject *parent) :
		QStyledItemDelegate(parent)
	{
	}

	QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
		const QModelIndex &index) const override
	{
		if (index.column() != 1)
			return nullptr;

		QKeySequenceEdit *editor = new QKeySequenceEdit(parent);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
		/* Qt 5 records a fixed number of keys and has no say in it. */
		editor->setMaximumSequenceLength(1);
#endif

		return editor;
	}

	void setEditorData(QWidget *editor, const QModelIndex &index) const override
	{
		QKeySequenceEdit *edit = qobject_cast<QKeySequenceEdit *>(editor);

		if (edit)
			edit->setKeySequence(QKeySequence::fromString(
				index.data(Qt::EditRole).toString(), QKeySequence::NativeText));
	}

	void setModelData(QWidget *editor, QAbstractItemModel *model,
		const QModelIndex &index) const override
	{
		QKeySequenceEdit *edit = qobject_cast<QKeySequenceEdit *>(editor);

		if (edit)
			model->setData(index, edit->keySequence().toString(
				QKeySequence::NativeText), Qt::EditRole);
	}
};

}  // namespace

ShortcutsDialog::ShortcutsDialog(QWidget *parent) :
	QDialog(parent),
	tree_(new QTreeWidget(this)),
	filling_(false)
{
	setWindowTitle(tr("Keyboard Shortcuts"));
	resize(600, 640);
	setMinimumSize(460, 380);

	QVBoxLayout *layout = new QVBoxLayout(this);

	QLabel *hint = new QLabel(
		tr("Double-click a key and press the combination that should "
			"replace it; the change takes effect after Save."), this);
	hint->setWordWrap(true);
	layout->addWidget(hint);

	tree_->setColumnCount(2);
	tree_->setHeaderLabels(QStringList() << tr("Function") << tr("Key"));
	tree_->setUniformRowHeights(true);
	tree_->setAlternatingRowColors(true);
	tree_->setItemDelegateForColumn(1, new SequenceDelegate(this));
	tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
	tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
	tree_->setEditTriggers(QAbstractItemView::DoubleClicked |
		QAbstractItemView::SelectedClicked |
		QAbstractItemView::EditKeyPressed);
	layout->addWidget(tree_, 1);

	QHBoxLayout *buttons = new QHBoxLayout();

	QPushButton *restore = new QPushButton(tr("Restore Defaults"), this);
	connect(restore, &QPushButton::clicked,
		this, &ShortcutsDialog::restore_defaults);
	buttons->addWidget(restore);

	buttons->addStretch(1);

	QPushButton *save = new QPushButton(tr("Save"), this);
	save->setDefault(true);
	connect(save, &QPushButton::clicked, this, &ShortcutsDialog::save);
	buttons->addWidget(save);

	QPushButton *close = new QPushButton(tr("Close"), this);
	connect(close, &QPushButton::clicked, this, &QDialog::reject);
	buttons->addWidget(close);

	layout->addLayout(buttons);

	connect(tree_, &QTreeWidget::itemChanged,
		this, &ShortcutsDialog::on_item_changed);

	fill();
}

void ShortcutsDialog::fill()
{
	const QList<Shortcuts::Row> rows = Shortcuts::get().rows();

	if (pending_.isEmpty())
		for (const Shortcuts::Row &row : rows)
			pending_.insert(row.id, row.keys);

	QScrollBar *bar = tree_->verticalScrollBar();
	const int scroll = bar->value();

	QString selected_id;
	if (QTreeWidgetItem *current = tree_->currentItem())
		selected_id = current->data(0, Qt::UserRole).toString();

	filling_ = true;
	tree_->clear();
	labels_.clear();

	QString group;
	QTreeWidgetItem *group_item = nullptr;
	QTreeWidgetItem *selected = nullptr;

	for (const Shortcuts::Row &row : rows) {
		if (!group_item || row.group != group) {
			group = row.group;
			group_item = new QTreeWidgetItem(tree_);
			group_item->setText(0, group_name(row.group));
			group_item->setFirstColumnSpanned(true);
			group_item->setFlags(Qt::ItemIsEnabled);

			QFont bold = group_item->font(0);
			bold.setBold(true);
			group_item->setFont(0, bold);
		}

		QTreeWidgetItem *item = new QTreeWidgetItem(group_item);
		item->setText(0, row.label);
		item->setText(1, pending_.value(row.id, row.keys)
			.toString(QKeySequence::NativeText));
		item->setData(0, Qt::UserRole, row.id);
		item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
			Qt::ItemIsEditable);

		labels_.insert(row.id, row.label);

		if (row.id == selected_id)
			selected = item;
	}

	tree_->expandAll();
	filling_ = false;

	/* The page is rebuilt on Restore Defaults; the row the user was on is
	 * worth keeping in view. */
	if (selected)
		tree_->setCurrentItem(selected);

	bar->setValue(scroll);
}

void ShortcutsDialog::on_item_changed(QTreeWidgetItem *item, int column)
{
	if (filling_ || column != 1)
		return;

	const QString id = item->data(0, Qt::UserRole).toString();

	if (id.isEmpty())
		return;

	const QKeySequence keys = QKeySequence::fromString(item->text(1),
		QKeySequence::NativeText);

	QString clash;

	if (taken(id, keys, &clash)) {
		QMessageBox::warning(this, tr("Keyboard Shortcuts"),
			tr("%1 is already taken by \"%2\".")
				.arg(keys.toString(QKeySequence::NativeText), clash));

		/* Only this cell goes back. Rebuilding the table would throw the
		 * scroll position away and leave the user at the top of the list. */
		filling_ = true;
		item->setText(1, pending_.value(id)
			.toString(QKeySequence::NativeText));
		filling_ = false;
		return;
	}

	pending_[id] = keys;
}

bool ShortcutsDialog::taken(const QString &id, const QKeySequence &keys,
	QString *label) const
{
	if (keys.isEmpty())
		return false;

	for (auto it = pending_.constBegin(); it != pending_.constEnd(); ++it) {
		if (it.key() == id || it.value() != keys)
			continue;

		if (label)
			*label = labels_.value(it.key());

		return true;
	}

	return false;
}

void ShortcutsDialog::restore_defaults()
{
	for (const Shortcuts::Row &row : Shortcuts::get().rows())
		pending_[row.id] = row.builtin;

	fill();
}

void ShortcutsDialog::save()
{
	Shortcuts::get().commit(pending_);
	accept();
}

}  // namespace dialogs
}  // namespace pv
