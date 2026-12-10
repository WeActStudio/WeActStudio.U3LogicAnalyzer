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

#ifndef PULSEVIEW_PV_SUBWINDOWS_DECODERSELECTOR_SUBWINDOW_HPP
#define PULSEVIEW_PV_SUBWINDOWS_DECODERSELECTOR_SUBWINDOW_HPP

#include <vector>

#include <QAbstractItemModel>
#include <QLabel>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QString>
#include <QTreeView>

#include "pv/subwindows/subwindowbase.hpp"

using std::shared_ptr;

namespace pv {
namespace subwindows {
namespace decoder_selector {

/*
 * Category names come from the decoders themselves: each decoder lists its
 * tags as plain English strings inside libsigrokdecode, so neither lupdate nor
 * this code ever sees them as literals at the call site. translate_tag() looks
 * the string up by content in a context of its own, which keeps a decoder
 * added later - with a tag nobody has translated - showing that tag as it is
 * instead of an empty row.
 */
QString translate_tag(const char *tag);

/*
 * The view sorts every level by the title in column 0, which would scatter the
 * two groups this window maintains itself - they have to stay above the tags
 * whatever the language calls them. The rank is what the sort looks at first;
 * everything with the same rank still goes in alphabetical order.
 */
enum DecoderItemRank {
	Rank_FavoriteGroup = 0,
	Rank_AllGroup = 1,
	Rank_TagGroup = 2,
	Rank_Decoder = 3
};

class DecoderCollectionItem
{
public:
	DecoderCollectionItem(const vector<QVariant>& data,
		shared_ptr<DecoderCollectionItem> parent = nullptr);

	void appendSubItem(shared_ptr<DecoderCollectionItem> item);
	void removeSubItem(int row);

	shared_ptr<DecoderCollectionItem> subItem(int row) const;
	shared_ptr<DecoderCollectionItem> parent() const;
	shared_ptr<DecoderCollectionItem> findSubItem(const QVariant& value, int column);

	int subItemCount() const;
	int columnCount() const;
	int row() const;
	QVariant data(int column) const;
	void setData(int column, const QVariant& value);

	int rank() const;
	void setRank(int rank);

private:
	vector< shared_ptr<DecoderCollectionItem> > subItems_;
	vector<QVariant> data_;
	shared_ptr<DecoderCollectionItem> parent_;
	int rank_;
};


class DecoderCollectionModel : public QAbstractItemModel
{
	Q_OBJECT

public:
	/* Rank of a row for the view's sort; see DecoderItemRank. */
	static const int SortRankRole = Qt::UserRole + 1;

	DecoderCollectionModel(QObject* parent = nullptr);

	QVariant data(const QModelIndex& index, int role) const override;
	Qt::ItemFlags flags(const QModelIndex& index) const override;

	QVariant headerData(int section, Qt::Orientation orientation,
		int role = Qt::DisplayRole) const override;
	QModelIndex index(int row, int column,
		const QModelIndex& parent_idx = QModelIndex()) const override;

	QModelIndex parent(const QModelIndex& index) const override;

	int rowCount(const QModelIndex& parent_idx = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent_idx = QModelIndex()) const override;

	/* Favorites are decoder IDs kept in the settings; the group holds a copy
	 * of the rows so that it can be read and changed on its own. */
	void load_favorites(const QStringList& ids);
	bool is_favorite(const QString& id) const;
	void set_favorite(const QString& id, bool on);
	QStringList favorites() const;
	QModelIndex favorites_group_index() const;

	/* The header and the group titles are translated once, when the model is
	 * built. Switching the language leaves them in the old one unless they
	 * are written again here. */
	void retranslate();

Q_SIGNALS:
	void favorites_changed(const QStringList& ids);

private:
	void append_decoder(shared_ptr<DecoderCollectionItem> group,
		const srd_decoder* d);

	/* The long name is translated by the decoder itself, so every entry has
	 * to be read again once the language changed. */
	void relabel_decoders(const QModelIndex& parent_idx);

	shared_ptr<DecoderCollectionItem> root_;
	shared_ptr<DecoderCollectionItem> favorite_group_;
	shared_ptr<DecoderCollectionItem> all_group_;

	/* A tag group's name only exists at run time, so the item cannot work
	 * out its own text again; the tag it came from is kept here. */
	std::vector<std::pair<QString, shared_ptr<DecoderCollectionItem>>> tag_groups_;
};


class QCustomSortFilterProxyModel : public QSortFilterProxyModel
{
protected:
	bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const;
	bool lessThan(const QModelIndex& left, const QModelIndex& right) const;
};

class QCustomTreeView : public QTreeView
{
	Q_OBJECT

public:
	void currentChanged(const QModelIndex& current, const QModelIndex& previous);

protected:
	void mousePressEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void mouseDoubleClickEvent(QMouseEvent* event) override;

Q_SIGNALS:
	void current_changed(const QModelIndex& current);

private:
	/* indexAt() only answers inside a column, so a click on the empty room
	 * to the right of the last column finds nothing. Clicks there belong to
	 * the row all the same. */
	QModelIndex row_index_at(const QPoint& pos) const;

	QModelIndex press_index_;
	bool press_was_expanded_ = false;
	/* A double click arrives as two presses and two releases. The first
	 * release has already toggled the category, so the second one has to be
	 * dropped, otherwise the pair cancel out and a double click looks dead. */
	bool drop_next_release_ = false;
};

class SubWindow : public SubWindowBase
{
	Q_OBJECT

public:
	explicit SubWindow(Session &session, QWidget *parent = nullptr);

	int minimum_width() const;

	/**
	 * Returns a list of input types that a given protocol decoder requires
	 * ("logic", "uart", etc.)
	 */
	vector<const char*> get_decoder_inputs(const srd_decoder* d) const;

	/**
	 * Returns a list of protocol decoder IDs which provide a given output
	 * ("uart", "spi", etc.). The decoders in 'exclude' are left out: one
	 * that is already in the stack cannot supply an input of its own, or
	 * the same question would be asked again and again.
	 */
	vector<const srd_decoder*> get_decoders_providing(const char* output,
		const vector<const srd_decoder*>& exclude = vector<const srd_decoder*>()) const;

Q_SIGNALS:
	void new_decoders_selected(vector<const srd_decoder*> decoders);

public Q_SLOTS:
	void on_item_changed(const QModelIndex& index);
	void on_item_activated(const QModelIndex& index);

	void on_filter_changed(const QString& text);
	void on_filter_return_pressed();

protected:
	void changeEvent(QEvent *event) override;

private Q_SLOTS:
	void show_context_menu(const QPoint& pos);
	void on_favorites_changed(const QStringList& ids);

private:
	QModelIndex favorite_group_index() const;

	QSplitter* splitter_;
	QCustomTreeView* tree_view_;
	QWidget* info_box_;
	QLabel* info_label_header_;
	QLabel* info_label_body_;
	QLabel* info_label_footer_;
	DecoderCollectionModel* model_;
	QCustomSortFilterProxyModel* sort_filter_model_;
	QAction* filter_icon_ = nullptr;
};

} // namespace decoder_selector
} // namespace subwindows
} // namespace pv

#endif // PULSEVIEW_PV_SUBWINDOWS_DECODERSELECTOR_SUBWINDOW_HPP

