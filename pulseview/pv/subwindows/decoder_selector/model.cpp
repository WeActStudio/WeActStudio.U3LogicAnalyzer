/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2018 Soeren Apel <soeren@apelpie.net>
 * Copyright (C) 2026 Q2H2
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
#include <QString>

#include "subwindow.hpp"

#include <libsigrokdecode/libsigrokdecode.h>

#define DECODERS_HAVE_TAGS \
	((SRD_PACKAGE_VERSION_MAJOR > 0) || \
	 (SRD_PACKAGE_VERSION_MAJOR == 0) && (SRD_PACKAGE_VERSION_MINOR > 5))

using std::make_shared;

namespace pv {
namespace subwindows {
namespace decoder_selector {

/*
 * Every tag the decoders in this tree use. It is only here so that lupdate
 * sees the strings and puts them in the .ts files; the lookup below goes by
 * content, so the list does not have to be complete. A decoder shipped with a
 * tag that is missing here keeps showing it untranslated, which is why adding
 * one is a text change in the .ts and nothing else.
 */
static const char *const tag_context =
	"pv::subwindows::decoder_selector::DecoderTags";
static const char *const known_tags[] = {
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Analog/digital"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Audio"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Automotive"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Clock/timing"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Debug/trace"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Display"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Embedded/industrial"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Encoding"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "IC"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "IR"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Lighting"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Memory"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Networking"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "PC"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "RFID"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Remote Control"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Retro computing"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Security/crypto"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Sensor"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Util"),
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::DecoderTags", "Wireless/RF"),
};

QString translate_tag(const char *tag)
{
	/* Only lupdate reads the array; this keeps it from being dropped. */
	Q_UNUSED(known_tags);

	if (!tag || !*tag)
		return QString();

	/* translate() answers the input unchanged when the .qm has no entry. */
	return QCoreApplication::translate(tag_context, tag);
}

DecoderCollectionModel::DecoderCollectionModel(QObject* parent) :
	QAbstractItemModel(parent)
{
	vector<QVariant> header_data;
	header_data.emplace_back(tr("Decoder"));     // Column #0
	header_data.emplace_back(tr("Name"));        // Column #1
	header_data.emplace_back(tr("ID"));          // Column #2
	root_ = make_shared<DecoderCollectionItem>(header_data);
	root_->setRank(Rank_TagGroup);

	// Note: the groups below are sub-items of the root item

	vector<QVariant> item_data;

	// The favorites come first and stay there: they are the ones that were
	// picked out of the list, so they are the ones to reach without scrolling.
	item_data.emplace_back(tr("Favorites"));
	// Add dummy entries to make the row count the same as the
	// sub-item size, or else we can't query sub-item data
	item_data.emplace_back();
	item_data.emplace_back();
	favorite_group_ = make_shared<DecoderCollectionItem>(item_data, root_);
	favorite_group_->setRank(Rank_FavoriteGroup);
	root_->appendSubItem(favorite_group_);

	// "All decoders" is the second fixed group. It is a full copy of the
	// list, so it is built here rather than from the settings.
	item_data.clear();
	item_data.emplace_back(tr("All Decoders"));
	item_data.emplace_back();
	item_data.emplace_back();
	all_group_ = make_shared<DecoderCollectionItem>(item_data, root_);
	all_group_->setRank(Rank_AllGroup);
	root_->appendSubItem(all_group_);

	for (GSList* li = (GSList*)srd_decoder_list(); li; li = li->next) {
		const srd_decoder *const d = (srd_decoder*)li->data;
		assert(d);

		// Add decoder to the "all decoders" group
		append_decoder(all_group_, d);

		// Add decoder to all relevant groups using the tag information
#if DECODERS_HAVE_TAGS
		for (GSList* ti = (GSList*)d->tags; ti; ti = ti->next) {
			const QString tag = translate_tag((char*)ti->data);
			const QVariant tag_var = QVariant(tag);

			// Find tag group and create it if it doesn't exist yet
			shared_ptr<DecoderCollectionItem> group_item =
				root_->findSubItem(tag_var, 0);

			if (!group_item) {
				item_data.clear();
				item_data.emplace_back(tag);
				// Add dummy entries to make the row count the same as the
				// sub-item size, or else we can't query sub-item data
				item_data.emplace_back();
				item_data.emplace_back();
				group_item = make_shared<DecoderCollectionItem>(item_data, root_);
				group_item->setRank(Rank_TagGroup);
				root_->appendSubItem(group_item);
				tag_groups_.push_back({QString::fromUtf8((char*)ti->data),
					group_item});
			}

			append_decoder(group_item, d);
		}
#endif
	}
}

void DecoderCollectionModel::append_decoder(
	shared_ptr<DecoderCollectionItem> group, const srd_decoder* d)
{
	vector<QVariant> item_data;
	item_data.emplace_back(QString::fromUtf8(d->name));
	item_data.emplace_back(QString::fromUtf8(d->longname));
	item_data.emplace_back(QString::fromUtf8(d->id));

	shared_ptr<DecoderCollectionItem> item =
		make_shared<DecoderCollectionItem>(item_data, group);
	item->setRank(Rank_Decoder);

	group->appendSubItem(item);
}

void DecoderCollectionModel::load_favorites(const QStringList& ids)
{
	for (const QString& id : ids) {
		const srd_decoder* d = srd_decoder_get_by_id(id.toUtf8().constData());

		/* A decoder that this installation does not carry any more must not
		 * take the group down with it; the next save drops the entry. */
		if (!d || is_favorite(id) || (d->id == nullptr))
			continue;

		const int row = favorite_group_->subItemCount();
		beginInsertRows(index(favorite_group_->row(), 0), row, row);
		append_decoder(favorite_group_, d);
		endInsertRows();
	}
}

bool DecoderCollectionModel::is_favorite(const QString& id) const
{
	for (int i = 0; i < favorite_group_->subItemCount(); i++)
		if (favorite_group_->subItem(i)->data(2).toString() == id)
			return true;

	return false;
}

void DecoderCollectionModel::set_favorite(const QString& id, bool on)
{
	if (on == is_favorite(id))
		return;

	if (on) {
		const srd_decoder* d = srd_decoder_get_by_id(id.toUtf8().constData());
		if (!d)
			return;

		const int row = favorite_group_->subItemCount();
		beginInsertRows(index(favorite_group_->row(), 0), row, row);
		append_decoder(favorite_group_, d);
		endInsertRows();
	} else {
		int row = -1;
		for (int i = 0; i < favorite_group_->subItemCount(); i++)
			if (favorite_group_->subItem(i)->data(2).toString() == id) {
				row = i;
				break;
			}
		if (row < 0)
			return;

		beginRemoveRows(index(favorite_group_->row(), 0), row, row);
		favorite_group_->removeSubItem(row);
		endRemoveRows();
	}

	Q_EMIT favorites_changed(favorites());
}

QStringList DecoderCollectionModel::favorites() const
{
	QStringList ids;

	for (int i = 0; i < favorite_group_->subItemCount(); i++)
		ids << favorite_group_->subItem(i)->data(2).toString();

	return ids;
}

QModelIndex DecoderCollectionModel::favorites_group_index() const
{
	return index(favorite_group_->row(), 0);
}

QVariant DecoderCollectionModel::data(const QModelIndex& index, int role) const
{
	if (!index.isValid())
		return QVariant();

	DecoderCollectionItem* item =
		static_cast<DecoderCollectionItem*>(index.internalPointer());

	if (role == Qt::DisplayRole)
		return item->data(index.column());

	if (role == SortRankRole)
		return item->rank();

	/* An empty group does not say how anything gets into it. */
	if ((role == Qt::ToolTipRole) && (index.column() == 0) &&
		(item == favorite_group_.get()))
		return tr("Right-click a decoder to add it here.");

	if ((role == Qt::FontRole) && (index.parent().isValid()) && (index.column() == 0))
	{
		QFont font;
		font.setItalic(true);
		return QVariant(font);
	}

	return QVariant();
}

Qt::ItemFlags DecoderCollectionModel::flags(const QModelIndex& index) const
{
	if (!index.isValid())
		return Qt::NoItemFlags;

	return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QVariant DecoderCollectionModel::headerData(int section, Qt::Orientation orientation,
	int role) const
{
	if ((orientation == Qt::Horizontal) && (role == Qt::DisplayRole))
		return root_->data(section);

	return QVariant();
}

void DecoderCollectionModel::retranslate()
{
	root_->setData(0, tr("Decoder"));
	root_->setData(1, tr("Name"));
	root_->setData(2, tr("ID"));
	Q_EMIT headerDataChanged(Qt::Horizontal, 0, 2);

	favorite_group_->setData(0, tr("Favorites"));
	all_group_->setData(0, tr("All Decoders"));

	for (const shared_ptr<DecoderCollectionItem>& group :
		{favorite_group_, all_group_}) {
		const QModelIndex group_index = index(group->row(), 0);
		Q_EMIT dataChanged(group_index, group_index);
	}

	/* The tag groups follow the same rule: the tag itself does not change,
	 * only the text it is shown with, so the row index is enough to find
	 * them again. */
	for (const auto &group : tag_groups_) {
		const shared_ptr<DecoderCollectionItem> &item = group.second;
		const int row = item->row();

		item->setData(0, translate_tag(group.first.toUtf8().constData()));

		const QModelIndex group_index = index(row, 0);
		Q_EMIT dataChanged(group_index, group_index);
	}

	relabel_decoders(QModelIndex());
}

void DecoderCollectionModel::relabel_decoders(const QModelIndex& parent_idx)
{
	const int rows = rowCount(parent_idx);

	for (int row = 0; row < rows; row++) {
		const QModelIndex name_idx = index(row, 1, parent_idx);
		DecoderCollectionItem* item =
			static_cast<DecoderCollectionItem*>(name_idx.internalPointer());
		const QString id = item->data(2).toString();

		if (!id.isEmpty()) {
			for (GSList* li = (GSList*)srd_decoder_list(); li; li = li->next) {
				const srd_decoder* d = (const srd_decoder*)li->data;
				if (!d || !d->id || id != QString::fromUtf8(d->id))
					continue;
				item->setData(1, QString::fromUtf8(d->longname));
				Q_EMIT dataChanged(name_idx, name_idx);
				break;
			}
		}

		if (rowCount(name_idx) > 0)
			relabel_decoders(name_idx);
	}
}

QModelIndex DecoderCollectionModel::index(int row, int column,
	const QModelIndex& parent_idx) const
{
	if (!hasIndex(row, column, parent_idx))
		return QModelIndex();

	DecoderCollectionItem* parent = root_.get();

	if (parent_idx.isValid())
		parent = static_cast<DecoderCollectionItem*>(parent_idx.internalPointer());

	DecoderCollectionItem* subItem = parent->subItem(row).get();

	return subItem ? createIndex(row, column, subItem) : QModelIndex();
}

QModelIndex DecoderCollectionModel::parent(const QModelIndex& index) const
{
	if (!index.isValid())
		return QModelIndex();

	DecoderCollectionItem* subItem =
		static_cast<DecoderCollectionItem*>(index.internalPointer());

	shared_ptr<DecoderCollectionItem> parent = subItem->parent();

	return (parent == root_) ? QModelIndex() :
		createIndex(parent->row(), 0, parent.get());
}

int DecoderCollectionModel::rowCount(const QModelIndex& parent_idx) const
{
	DecoderCollectionItem* parent = root_.get();

	if (parent_idx.column() > 0)
		return 0;

	if (parent_idx.isValid())
		parent = static_cast<DecoderCollectionItem*>(parent_idx.internalPointer());

	return parent->subItemCount();
}

int DecoderCollectionModel::columnCount(const QModelIndex& parent_idx) const
{
	if (parent_idx.isValid())
		return static_cast<DecoderCollectionItem*>(
			parent_idx.internalPointer())->columnCount();
	else
		return root_->columnCount();
}
bool QCustomSortFilterProxyModel::lessThan(const QModelIndex& left,
	const QModelIndex& right) const
{
	const int left_rank = left.data(DecoderCollectionModel::SortRankRole).toInt();
	const int right_rank = right.data(DecoderCollectionModel::SortRankRole).toInt();

	if (left_rank != right_rank)
		return left_rank < right_rank;

	return QSortFilterProxyModel::lessThan(left, right);
}


} // namespace decoder_selector
} // namespace subwindows
} // namespace pv
