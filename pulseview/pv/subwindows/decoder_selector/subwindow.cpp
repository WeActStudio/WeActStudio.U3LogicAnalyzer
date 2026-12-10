/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnalyzer is based on PulseView.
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

#include <algorithm>

#include <QApplication>
#include <QAction>
#include <QClipboard>
#include <QDebug>
#include <QEvent>
#include <QFontMetrics>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QProxyStyle>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "pv/globalsettings.hpp"
#include "pv/session.hpp"
#include "pv/subwindows/decoder_selector/subwindow.hpp"

#include <libsigrokdecode/libsigrokdecode.h>

namespace {

/*
 * A flat magnifier in the line style of the icons the style draws itself.
 * It is painted rather than shipped as an SVG because the colour has to come
 * from the palette: a fixed one would disappear in the other theme.
 */
QIcon magnifier_icon(const QPalette &palette)
{
	const qreal scale = 2.0;
	QPixmap pm(int(16 * scale), int(16 * scale));
	pm.fill(Qt::transparent);

	QPainter painter(&pm);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.scale(scale, scale);
	QPen pen(palette.color(QPalette::Text), 1.5);
	pen.setCapStyle(Qt::RoundCap);
	painter.setPen(pen);
	painter.drawEllipse(QPointF(6.6, 6.6), 4.4, 4.4);
	painter.drawLine(QPointF(10.0, 10.0), QPointF(13.6, 13.6));
	painter.end();

	return QIcon(pm);
}

}  // namespace
#include "subwindow.hpp"  // Required only for lupdate since above include isn't recognized

#define DECODERS_HAVE_TAGS \
	((SRD_PACKAGE_VERSION_MAJOR > 0) || \
	 (SRD_PACKAGE_VERSION_MAJOR == 0) && (SRD_PACKAGE_VERSION_MINOR > 5))

using std::reverse;

namespace pv {
namespace subwindows {
namespace decoder_selector {

const char *initial_notice =
	QT_TRANSLATE_NOOP("pv::subwindows::decoder_selector::SubWindow",
			"Select a decoder to see its description here.");  // clazy:exclude=non-pod-global-static

const int min_width_margin = 75;


bool QCustomSortFilterProxyModel::filterAcceptsRow(int source_row,
	const QModelIndex& source_parent) const
{
	// Search model recursively

	if (QSortFilterProxyModel::filterAcceptsRow(source_row, source_parent))
		return true;

	const QModelIndex index = sourceModel()->index(source_row, 0, source_parent);

	for (int i = 0; i < sourceModel()->rowCount(index); i++)
		if (filterAcceptsRow(i, index))
			return true;

	return false;
}


/*
 * The disclosure arrow of a branch sits right against the left edge of the
 * view, where it reads as part of the border. Nudge it a few pixels to the
 * right, together with the area that a click on it reacts in: the view asks
 * the style where that area is, so both have to move by the same amount or
 * the arrow would no longer be where it can be clicked.
 */
class NudgedBranchStyle : public QProxyStyle
{
public:
	static const int Nudge = 5;

	explicit NudgedBranchStyle(QStyle *style) : QProxyStyle(style) {}

	QRect subElementRect(SubElement element,
		const QStyleOption *option, const QWidget *widget) const override
	{
		const QRect rect =
			QProxyStyle::subElementRect(element, option, widget);

		if (element != SE_TreeViewDisclosureItem)
			return rect;

		return rect.translated(Nudge, 0);
	}

	void drawPrimitive(PrimitiveElement element,
		const QStyleOption *option, QPainter *painter,
		const QWidget *widget) const override
	{
		if (element != PE_IndicatorBranch) {
			QProxyStyle::drawPrimitive(element, option, painter, widget);
			return;
		}

		QStyleOption nudged(*option);
		nudged.rect = option->rect.translated(Nudge, 0);
		QProxyStyle::drawPrimitive(element, &nudged, painter, widget);
	}
};


void QCustomTreeView::currentChanged(const QModelIndex& current,
	const QModelIndex& previous)
{
	QTreeView::currentChanged(current, previous);

	current_changed(current);
}


QModelIndex QCustomTreeView::row_index_at(const QPoint& pos) const
{
	QModelIndex index = indexAt(pos);

	if (!index.isValid())
		// Nothing is drawn there, but the row still spans the full width.
		index = indexAt(QPoint(qMax(1, columnWidth(0) / 2), pos.y()));

	// A click anywhere on the row has to act on the row, and expanding only
	// works on the first column: the last column stretches over the empty
	// room to the right of the text, so its index would be a dead end.
	if (index.isValid() && index.column() != 0)
		index = index.sibling(index.row(), 0);

	return index;
}


void QCustomTreeView::mousePressEvent(QMouseEvent* event)
{
	// Remember what the press hit, so that the release can tell whether
	// the view has reacted on its own in the meantime (it does when the
	// branch indicator is clicked).
	press_index_ = row_index_at(event->pos());
	press_was_expanded_ = press_index_.isValid() && isExpanded(press_index_);

	QTreeView::mousePressEvent(event);
}


void QCustomTreeView::mouseDoubleClickEvent(QMouseEvent* event)
{
	// The release that follows this one belongs to the double click; the
	// first click of the pair has already opened or closed the category.
	if ((event->button() == Qt::LeftButton) &&
		row_index_at(event->pos()).isValid())
		drop_next_release_ = true;

	QTreeView::mouseDoubleClickEvent(event);
}


void QCustomTreeView::mouseReleaseEvent(QMouseEvent* event)
{
	QTreeView::mouseReleaseEvent(event);

	if (drop_next_release_) {
		drop_next_release_ = false;
		return;
	}

	// A category opens and closes on a single click. Decoders are leaves
	// and keep the behaviour they had; a click on the branch indicator is
	// left to the view, which is what the state comparison is for.
	const QModelIndex index = row_index_at(event->pos());

	if ((event->button() != Qt::LeftButton) || !index.isValid() ||
		(index != press_index_) || (model()->rowCount(index) == 0) ||
		(isExpanded(index) != press_was_expanded_))
		return;

	setExpanded(index, !isExpanded(index));
}


SubWindow::SubWindow(Session& session, QWidget* parent) :
	SubWindowBase(session, parent),
	splitter_(new QSplitter()),
	tree_view_(new QCustomTreeView()),
	info_box_(new QWidget()),
	info_label_header_(new QLabel()),
	info_label_body_(new QLabel()),
	info_label_footer_(new QLabel()),
	model_(new DecoderCollectionModel()),
	sort_filter_model_(new QCustomSortFilterProxyModel())
{
	QVBoxLayout* root_layout = new QVBoxLayout(this);
	root_layout->setContentsMargins(0, 0, 0, 0);
	root_layout->addWidget(splitter_);

	QWidget* upper_container = new QWidget();
	QVBoxLayout* upper_layout = new QVBoxLayout(upper_container);
	upper_layout->setContentsMargins(0, 5, 0, 0);
	QLineEdit* filter = new QLineEdit();
	upper_layout->addWidget(filter);
	upper_layout->addWidget(tree_view_);

	splitter_->setOrientation(Qt::Vertical);
	splitter_->addWidget(upper_container);
	splitter_->addWidget(info_box_);

	filter->setClearButtonEnabled(true);
	filter_icon_ = filter->addAction(magnifier_icon(filter->palette()),
		QLineEdit::LeadingPosition);


	sort_filter_model_->setSourceModel(model_);
	sort_filter_model_->setSortCaseSensitivity(Qt::CaseInsensitive);
	sort_filter_model_->setFilterCaseSensitivity(Qt::CaseInsensitive);
	sort_filter_model_->setFilterKeyColumn(-1);

	tree_view_->setModel(sort_filter_model_);

	// The branch arrows of the view are drawn and clicked through the
	// style, so the nudge is applied there, in a style of the view's own.
	// The style it wraps is made rather than taken from the application:
	// a proxy takes over the style it is handed and deletes it along with
	// itself, and the style of the application is the one every other
	// widget in the window is drawn with.
	{
		GlobalSettings settings;
		NudgedBranchStyle *branch_style =
			new NudgedBranchStyle(settings.create_style());
		branch_style->setParent(tree_view_);
		tree_view_->setStyle(branch_style);
	}
	tree_view_->setRootIsDecorated(true);
	/* Without this the view asks for the width of its widest column, and the
	 * dock treats that as the room it needs: one long decoder name then
	 * decided how wide the whole side window opened. */
	tree_view_->setSizeAdjustPolicy(QAbstractScrollArea::AdjustIgnored);
	// A category is opened and closed with a single click (see
	// QCustomTreeView), so the double click must not do it a second time.
	tree_view_->setExpandsOnDoubleClick(false);
	tree_view_->setSortingEnabled(true);
	tree_view_->sortByColumn(0, Qt::AscendingOrder);

	// Hide the columns that hold the detailed item information
	tree_view_->hideColumn(2);  // ID

	// Ensure that all decoder tag names are fully visible by default
	tree_view_->resizeColumnToContents(0);

	tree_view_->setIndentation(10);

#if (!DECODERS_HAVE_TAGS)
	tree_view_->expandAll();
	tree_view_->setItemsExpandable(false);
#endif

	QScrollArea* info_label_body_container = new QScrollArea();
	info_label_body_container->setWidget(info_label_body_);
	info_label_body_container->setWidgetResizable(true);
	info_label_body_container->setStyleSheet("QScrollArea { padding: 8px; }");

	info_box_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	QVBoxLayout* info_box_layout = new QVBoxLayout(info_box_);
	info_box_layout->setContentsMargins(8, 8, 8, 8);
	info_box_layout->addWidget(info_label_header_);
	info_box_layout->addWidget(info_label_body_container);
	info_box_layout->addWidget(info_label_footer_);
	info_box_layout->setAlignment(Qt::AlignTop);
	Qt::TextInteractionFlags flags = Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard;
	info_label_header_->setWordWrap(true);
	info_label_header_->setTextInteractionFlags(flags);
	info_label_body_->setWordWrap(true);
	info_label_body_->setTextInteractionFlags(flags);
	info_label_body_->setText(QString(tr(initial_notice)));
	info_label_body_->setAlignment(Qt::AlignTop);
	info_label_footer_->setWordWrap(true);
	info_label_footer_->setTextInteractionFlags(flags);

	connect(filter, SIGNAL(textChanged(const QString&)),
		this, SLOT(on_filter_changed(const QString&)));
	connect(filter, SIGNAL(returnPressed()),
		this, SLOT(on_filter_return_pressed()));

	connect(tree_view_, SIGNAL(current_changed(const QModelIndex&)),
		this, SLOT(on_item_changed(const QModelIndex&)));
	connect(tree_view_, SIGNAL(activated(const QModelIndex&)),
		this, SLOT(on_item_activated(const QModelIndex&)));

	tree_view_->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(tree_view_, SIGNAL(customContextMenuRequested(const QPoint&)),
		this, SLOT(show_context_menu(const QPoint&)));

	GlobalSettings settings;
	const QStringList favorite_ids =
		settings.value(GlobalSettings::Key_Dec_Favorites).toStringList();
	model_->load_favorites(favorite_ids);
	connect(model_, SIGNAL(favorites_changed(const QStringList&)),
		this, SLOT(on_favorites_changed(const QStringList&)));

	/* Opened on start when it holds something: the group sits at the top to be
	 * reached without a click, and a closed group would not show what is in
	 * it. */
	if (!favorite_ids.isEmpty()) {
		const QModelIndex group = favorite_group_index();
		if (group.isValid())
			tree_view_->setExpanded(group, true);
	}

	connect(this, SIGNAL(new_decoders_selected(vector<const srd_decoder*>)),
		&session, SLOT(on_new_decoders_selected(vector<const srd_decoder*>)));

	// Place the keyboard cursor in the filter QLineEdit initially
	filter->setFocus();
}

int SubWindow::minimum_width() const
{
	QFontMetrics m(info_label_body_->font());
	const int label_width = util::text_width(m, tr(initial_notice));

	return label_width + min_width_margin;
}

vector<const char*> SubWindow::get_decoder_inputs(const srd_decoder* d) const
{
	vector<const char*> ret_val;

	for (GSList* li = d->inputs; li; li = li->next)
		ret_val.push_back((const char*)li->data);

	return ret_val;
}

vector<const srd_decoder*> SubWindow::get_decoders_providing(const char* output,
	const vector<const srd_decoder*>& exclude) const
{
	vector<const srd_decoder*> ret_val;

	for (GSList* li = (GSList*)srd_decoder_list(); li; li = li->next) {
		const srd_decoder* d = (srd_decoder*)li->data;
		assert(d);

		if (!d->outputs)
			continue;

		// A decoder that the stack already holds cannot supply it again.
		if (std::find(exclude.begin(), exclude.end(), d) != exclude.end())
			continue;

		const int maxlen = 1024;

		// d->outputs is a list, and a decoder may provide more than one
		// type, so every entry of it has to be looked at.
		for (GSList* ol = d->outputs; ol; ol = ol->next)
			if (strncmp((const char*)ol->data, output, maxlen) == 0) {
				ret_val.push_back(d);
				break;
			}
	}

	return ret_val;
}

void SubWindow::on_item_changed(const QModelIndex& index)
{
	QString decoder_name, id, longname, desc, doc, tags;

	// If the parent isn't valid, a category title was clicked
	if (index.isValid() && index.parent().isValid()) {
		QModelIndex id_index = index.model()->index(index.row(), 2, index.parent());
		decoder_name = index.model()->data(id_index, Qt::DisplayRole).toString();

		if (decoder_name.isEmpty())
			return;

		const srd_decoder* d = srd_decoder_get_by_id(decoder_name.toUtf8());

		id = QString::fromUtf8(d->id);
		longname = QString::fromUtf8(d->longname);
		desc = QString::fromUtf8(d->desc);
		doc = QString::fromUtf8(srd_decoder_doc_get(d)).trimmed();

#if DECODERS_HAVE_TAGS
		for (GSList* li = (GSList*)d->tags; li; li = li->next) {
			const QString tag = translate_tag((char*)li->data);
			QString s = (li == (GSList*)d->tags) ?
				tag : QString(tr(", %1")).arg(tag);
			tags.append(s);
		}
#endif
	} else
		doc = QString(tr(initial_notice));

	if (!id.isEmpty())
		info_label_header_->setText(
			QString("<span style='font-size:large'><b>%1 (%2)</b></span><br><i>%3</i>")
			.arg(longname, id, desc));
	else
		info_label_header_->clear();

	info_label_body_->setText(doc);

	if (!tags.isEmpty())
		info_label_footer_->setText(tr("<p align='right'>Tags: %1</p>").arg(tags));
	else
		info_label_footer_->clear();
}

void SubWindow::on_item_activated(const QModelIndex& index)
{
	if (!index.isValid())
		return;

	QModelIndex id_index = index.model()->index(index.row(), 2, index.parent());
	QString decoder_name = index.model()->data(id_index, Qt::DisplayRole).toString();

	const srd_decoder* chosen_decoder = srd_decoder_get_by_id(decoder_name.toUtf8());
	if (chosen_decoder == nullptr)
		return;

	vector<const srd_decoder*> decoders;
	decoders.push_back(chosen_decoder);

	// If the decoder only depends on logic inputs, we add it and are done
	vector<const char*> inputs = get_decoder_inputs(decoders.front());
	if (inputs.size() == 0) {
		qWarning() << "Protocol decoder" << decoder_name << "cannot have 0 inputs!";
		return;
	}

	if (strcmp(inputs.at(0), "logic") == 0) {
		new_decoders_selected(decoders);
		return;
	}

	// Check if we can automatically fulfill the stacking requirements.
	// A decoder that the stack already holds is never offered again:
	// arm_tpiu wants uart and provides uart at the same time, so without
	// that rule the same question comes back for ever and the stack never
	// reaches a decoder whose input is logic.
	const unsigned int max_stack_depth = 10;

	while (!inputs.empty() && (strcmp(inputs.front(), "logic") != 0)) {
		if (decoders.size() >= max_stack_depth) {
			qWarning() << "Decoder stack got deeper than" << max_stack_depth
				<< "decoders, stopping here";
			break;
		}

		const vector<const srd_decoder*> prov_decoders =
			get_decoders_providing(inputs.front(), decoders);

		if (prov_decoders.size() == 0) {
			// Emit warning and add the stack that we could gather so far
			qWarning() << "Protocol decoder" << QString::fromUtf8(decoders.back()->id) \
				<< "has input that no other decoder provides:" << QString::fromUtf8(inputs.front());
			break;
		}

		const srd_decoder* chosen = nullptr;

		if (prov_decoders.size() == 1) {
			chosen = prov_decoders.front();
		} else {
			// Let user decide which one to use
			QString caption = QString(tr("Protocol decoder <b>%1</b> requires input type <b>%2</b> " \
				"which several decoders provide.<br>Choose which one to use:<br>"))
					.arg(QString::fromUtf8(decoders.back()->id), QString::fromUtf8(inputs.front()));

			QStringList items;
			for (const srd_decoder* d : prov_decoders)
				items << QString::fromUtf8(d->id) + " (" + QString::fromUtf8(d->longname) + ")";
			bool ok_clicked;
			QString item = QInputDialog::getItem(this, tr("Choose Decoder"),
				tr(caption.toUtf8()), items, 0, false, &ok_clicked);

			if ((!ok_clicked) || (item.isEmpty()))
				return;

			chosen = srd_decoder_get_by_id(item.section(' ', 0, 0).toUtf8());
		}

		if (!chosen) {
			qWarning() << "Protocol decoder chosen for input type"
				<< QString::fromUtf8(inputs.front()) << "could not be found";
			return;
		}

		decoders.push_back(chosen);
		inputs = get_decoder_inputs(chosen);
	}

	// Reverse decoder list and add the stack
	reverse(decoders.begin(), decoders.end());
	new_decoders_selected(decoders);
}

void SubWindow::on_filter_changed(const QString& text)
{
	sort_filter_model_->setFilterFixedString(text);

	// Expand the "All Decoders" category/tag if the user filtered
	tree_view_->setExpanded(tree_view_->model()->index(0, 0), !text.isEmpty());
}

void SubWindow::on_filter_return_pressed()
{
	int num_visible_decoders = 0;
	QModelIndex last_valid_index;

	QModelIndex index = tree_view_->model()->index(0, 0);

	while (index.isValid()) {
		QModelIndex id_index = index.model()->index(index.row(), 2, index.parent());
		QString decoder_name = index.model()->data(id_index, Qt::DisplayRole).toString();
		if (!decoder_name.isEmpty()) {
			last_valid_index = index;
			num_visible_decoders++;
		}
		index = tree_view_->indexBelow(index);
	}

	// If only one decoder matches the filter, apply it when the user presses enter
	if (num_visible_decoders == 1)
		tree_view_->activated(last_valid_index);
}

QModelIndex SubWindow::favorite_group_index() const
{
	return sort_filter_model_->mapFromSource(model_->favorites_group_index());
}

void SubWindow::on_favorites_changed(const QStringList& ids)
{
	GlobalSettings settings;
	settings.setValue(GlobalSettings::Key_Dec_Favorites, ids);

	/* The group is worth opening once something is in it: the reason to pick
	 * a decoder out of the list is to reach it quickly the next time. */
	const QModelIndex group = favorite_group_index();
	if (group.isValid())
		tree_view_->setExpanded(group, !ids.isEmpty());
}

void SubWindow::show_context_menu(const QPoint& pos)
{
	const QModelIndex index = tree_view_->indexAt(pos);

	/* The ID lives in column 2 and only decoder rows carry one, so an empty
	 * string here means the click was on a group or on empty space. */
	QString decoder_id;
	if (index.isValid() && index.parent().isValid())
		decoder_id = index.model()->index(index.row(), 2, index.parent())
			.data(Qt::DisplayRole).toString();

	QMenu menu(this);

	/* A right-click menu says what a command is called, not what it does;
	 * the two entries that change something outside this window get a line of
	 * their own for that. */
	menu.setToolTipsVisible(true);

	if (!decoder_id.isEmpty()) {
		QAction* add_action = menu.addAction(tr("Add to Decoder Stack"));
		add_action->setToolTip(tr("Same as double-clicking the decoder."));
		connect(add_action, &QAction::triggered, this, [this, index]() {
			on_item_activated(index);
		});

		const bool favorite = model_->is_favorite(decoder_id);
		QAction* favorite_action = menu.addAction(
			favorite ? tr("Remove from Favorites") : tr("Add to Favorites"));
		favorite_action->setToolTip(tr("The decoder is then one click away in the Favorites group."));
		connect(favorite_action, &QAction::triggered, this,
			[this, decoder_id, favorite]() {
				model_->set_favorite(decoder_id, !favorite);
			});

		QAction* copy_action = menu.addAction(tr("Copy ID"));
		copy_action->setToolTip(tr("Copies the decoder ID, for the -P option of the command line tools."));
		connect(copy_action, &QAction::triggered, this, [decoder_id]() {
			QApplication::clipboard()->setText(decoder_id);
		});

		menu.addSeparator();
	}

	QAction* expand_action = menu.addAction(tr("Expand All"));
	connect(expand_action, &QAction::triggered, tree_view_, &QTreeView::expandAll);

	QAction* collapse_action = menu.addAction(tr("Collapse All"));
	connect(collapse_action, &QAction::triggered, tree_view_, &QTreeView::collapseAll);

	menu.exec(tree_view_->viewport()->mapToGlobal(pos));
}

void SubWindow::changeEvent(QEvent *event)
{
	if (event->type() == QEvent::LanguageChange) {
		model_->retranslate();

		/* The description of a selected decoder comes from the decoder, which
		 * picked its language by the time this arrives: ask it again so the
		 * pane follows the change instead of waiting for the next click. */
		const QModelIndex current = tree_view_->currentIndex();
		if (current.isValid())
			on_item_changed(current);

		/* The notice is the only text here that this window owns. */
		if (info_label_header_->text().isEmpty())
			info_label_body_->setText(QString(tr(initial_notice)));
	}

	/* The magnifier is a painted pixmap, so a theme switch leaves it in the
	 * colours of the old palette until it is painted again. */
	if (event->type() == QEvent::PaletteChange && filter_icon_)
		filter_icon_->setIcon(magnifier_icon(palette()));

	SubWindowBase::changeEvent(event);
}

} // namespace decoder_selector
} // namespace subwindows
} // namespace pv
