/*
 * This file is part of the PulseView project.
 *
 * Copyright (C) 2014 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#ifndef PULSEVIEW_PV_DIALOGS_STOREPROGRESS_HPP
#define PULSEVIEW_PV_DIALOGS_STOREPROGRESS_HPP

#include <atomic>
#include <memory>
#include <set>

#include <QProgressDialog>

#include <pv/storesession.hpp>

using std::atomic;
using std::map;
using std::pair;
using std::shared_ptr;
using std::string;

namespace pv {

class Session;

namespace dialogs {

class StoreProgress : public QProgressDialog
{
	Q_OBJECT

public:
	StoreProgress(const QString &file_name,
		const shared_ptr<sigrok::OutputFormat> output_format,
		const map<string, Glib::VariantBase> &options,
		const pair<uint64_t, uint64_t> sample_range,
		const Session &session, QWidget *parent = nullptr);

	virtual ~StoreProgress();

	void run();

Q_SIGNALS:
	/*
	 * The file is on disk - a content:// document included - and the save
	 * was not cancelled. Who asked for it takes the name and the place of
	 * the file over then; a save that failed or was cancelled leaves the
	 * page as it was.
	 */
	void saved();

private:
	void show_error();

	void closeEvent(QCloseEvent*);

private Q_SLOTS:
	void on_progress_updated();
	void on_cancel();

private:
	/* What the save dialog handed over, and where the session is actually
	 * written. The two differ only for a content:// document. */
	QString target_name_;
	QString local_name_;
	QString error_text_;
	/* The save is over: the progress signals still queued behind the last
	 * one must not start a second commit or a second error box. */
	bool finished_ = false;
	/* The user cancelled the save or closed the dialog: what the writer
	 * left behind is not carried over to the document. */
	bool cancelled_ = false;

	pv::StoreSession session_;
	atomic<bool> showing_error_;
};

}  // namespace dialogs
}  // namespace pv

#endif // PULSEVIEW_PV_DIALOGS_STOREPROGRESS_HPP
