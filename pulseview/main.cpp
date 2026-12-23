/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#ifdef ENABLE_DECODE
#include <libsigrokdecode/libsigrokdecode.h> /* First, so we avoid a _POSIX_C_SOURCE warning. */
#endif

#include <cstdint>
#include <fstream>
#include <getopt.h>
#include <vector>
#include <iostream>
#include <fstream>
#ifdef ENABLE_FLOW
#include <gstreamermm.h>
#include <libsigrokflow/libsigrokflow.hpp>
#endif

#include <libsigrokcxx/libsigrokcxx.hpp>

#include <QCheckBox>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>
#include <QTextStream>

#include "config.h"

#ifdef ENABLE_SIGNALS
#include "signalhandler.hpp"
#endif

#ifdef ENABLE_STACKTRACE
#include <signal.h>
#include <boost/stacktrace.hpp>
#include <QStandardPaths>
#endif

#include "pv/application.hpp"
#include "pv/devicemanager.hpp"
#include "pv/platform_hooks.hpp"
#include "pv/globalsettings.hpp"
#include "pv/logging.hpp"
#include "pv/mainwindow.hpp"
#include "pv/session.hpp"
#include "pv/util.hpp"
#include "pv/data/segment.hpp"

#ifdef ANDROID
#include <libsigrokandroidutils/libsigrokandroidutils.h>
#include "android/assetreader.hpp"
#include "android/loghandler.hpp"
#endif

#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#include <QtPlugin>
#ifdef QT_STATIC
Q_IMPORT_PLUGIN(QWindowsIntegrationPlugin)
Q_IMPORT_PLUGIN(QSvgPlugin)
#endif
#endif

using std::exception;
using std::ifstream;
using std::ofstream;
using std::shared_ptr;
using std::string;
#define CH569_VID 0x1a86
#define CH569_PID 0x8025
#define CH32H417_VID 0x1a86
#define CH32H417_PID 0x5537

#if ENABLE_STACKTRACE
QString stacktrace_filename;

void signal_handler(int signum)
{
	::signal(signum, SIG_DFL);
	boost::stacktrace::safe_dump_to(stacktrace_filename.toLocal8Bit().data());
	::raise(SIGABRT);
}

void process_stacktrace(QString temp_path)
{
	const QString stacktrace_outfile = temp_path + "/pv_stacktrace.txt";

	ifstream ifs(stacktrace_filename.toLocal8Bit().data());
	ofstream ofs(stacktrace_outfile.toLocal8Bit().data(),
		ofstream::out | ofstream::trunc);

	boost::stacktrace::stacktrace st =
		boost::stacktrace::stacktrace::from_dump(ifs);
	ofs << st;

	ofs.close();
	ifs.close();

	QFile f(stacktrace_outfile);
	f.open(QFile::ReadOnly | QFile::Text);
	QTextStream fs(&f);
	QString stacktrace = fs.readAll();
	stacktrace = stacktrace.trimmed().replace('\n', "<br />");

	qDebug() << QObject::tr("Stack trace of previous crash:");
	qDebug() << "---------------------------------------------------------";
	// Note: qDebug() prints quotation marks for QString output, so we feed it char*
	qDebug() << stacktrace.toLocal8Bit().data();
	qDebug() << "---------------------------------------------------------";

	f.close();

	// Remove stack trace so we don't process it again the next time we run
	QFile::remove(stacktrace_filename.toLocal8Bit().data());

	// Show notification dialog if permitted
	pv::GlobalSettings settings;
	if (settings.value(pv::GlobalSettings::Key_Log_NotifyOfStacktrace).toBool()) {
		QCheckBox *cb = new QCheckBox(QObject::tr("Don't show this message again"));

		QMessageBox msgbox;
		msgbox.setText(QObject::tr("When %1 last crashed, it created a stack trace.\n" \
			"A human-readable form has been saved to disk and was written to " \
			"the log. You may access it from the settings dialog.").arg(PV_TITLE));
		msgbox.setIcon(QMessageBox::Icon::Information);
		msgbox.addButton(QMessageBox::Ok);
		msgbox.setCheckBox(cb);

		QObject::connect(cb, &QCheckBox::stateChanged, [](int state){
			pv::GlobalSettings settings;
			settings.setValue(pv::GlobalSettings::Key_Log_NotifyOfStacktrace,
				!state); });

		msgbox.exec();
	}
}
#endif

void usage()
{
	fprintf(stdout,
		"Usage:\n"
		"  %s [OPTIONS] [FILE]\n"
		"\n"
		"Help Options:\n"
		"  -h, -?, --help                  Show help option\n"
		"\n"
		"Application Options:\n"
		"  -V, --version                   Show release version\n"
		"  -l, --loglevel                  Set libsigrok/libsigrokdecode loglevel\n"
		"  -d, --driver                    Specify the device driver to use\n"
		"  -D, --dont-scan                 Don't auto-scan for devices, use -d spec only\n"
		"  -i, --input-file                Load input from file\n"
		"  -s, --settings                  Load PulseView session setup from file\n"
		"  -I, --input-format              Input format\n"
		"  -c, --clean                     Don't restore previous sessions on startup\n"
		"  -g, --debug                     Show debug console window (Windows only)\n"
		"\n", PV_BIN_NAME);
}
using namespace std;

/// Set a process environment variable, but only when it is not defined yet
#ifdef _WIN32
static void setEnvIfNotExist(const QString &key, const QString &defaultValue)
{
    // Read the current environment first
    QByteArray existing = qgetenv(key.toLatin1().constData());
    if (!existing.isEmpty())
    {
        // Already defined, do not overwrite
        return;
    }

    // Not defined, set the default value
    BOOL ok = SetEnvironmentVariableW(
        reinterpret_cast<const wchar_t*>(key.utf16()),
        reinterpret_cast<const wchar_t*>(defaultValue.utf16())
    );
    Q_UNUSED(ok);

    // Sync with the MinGW CRT so C code sees it through getenv()
    QString envEntry = QString("%1=%2").arg(key, defaultValue);
    _wputenv(reinterpret_cast<const wchar_t*>(envEntry.utf16()));
}
#else
static void setEnvIfNotExist(const QString &key, const QString &defaultValue)
{
    QByteArray existing = qgetenv(key.toLatin1().constData());
    if (!existing.isEmpty())
        return;

    /* qputenv() updates the CRT environment too, so C code calling
     * getenv() - libsigrokdecode does - picks the value up. */
    qputenv(key.toLatin1().constData(), defaultValue.toLocal8Bit());
}
#endif

int main(int argc, char *argv[])
{
	int ret = 0;
	shared_ptr<sigrok::Context> context;
	string open_file_format, open_setup_file, driver;
	driver = "";
	vector<string> open_files;
	bool restore_sessions = true;
	bool do_scan = false;
	bool show_version = false;
	bool debug_console = false;
	int loglevel = -1;

	// Enable high DPI scaling before creating QApplication. Qt 6 has both
	// of them on all the time and no longer wants to be asked.
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	QApplication::setAttribute(Qt::AA_EnableHighDpiScaling, true);
	QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps, true);
#endif
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
	QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
		Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif

	Application a(argc, argv);

#ifdef Q_OS_MACOS
	// The bundled Python is a plain dylib, so CPython cannot derive its
	// standard library location and falls back to the path it was built
	// against. Point it at the copy inside the bundle instead; the decoders
	// fail to import anything without this.
	{
		const QString py_home = QCoreApplication::applicationDirPath()
			+ QStringLiteral("/../Frameworks/Python.framework/Versions/3.12");
		if (QDir(py_home).exists() && qEnvironmentVariableIsEmpty("PYTHONHOME"))
			qputenv("PYTHONHOME", py_home.toUtf8());
		// Bytecode caches are written next to the sources, which is inside the
		// bundle: it breaks the code signature and fails outright when the app
		// runs from the read-only disk image.
		if (qEnvironmentVariableIsEmpty("PYTHONDONTWRITEBYTECODE"))
			qputenv("PYTHONDONTWRITEBYTECODE", "1");
	}
#endif

	/*
	 * Say which binary is running. The application is often installed next
	 * to a build tree, so "the change is not in the build I started" has to
	 * be answerable from the log alone.
	 */
	{
		const QFileInfo exe_info(QCoreApplication::applicationFilePath());
		qDebug().noquote() << "U3LogicAnalyzer" << PV_VERSION_STRING << "running from"
			<< exe_info.absoluteFilePath() << "built"
			<< exe_info.lastModified().toString("yyyy-MM-dd HH:mm:ss");
	}

	/*
	 * Application wide icon. Without it every window that is not the main
	 * one (dialogs, popups) falls back to the generic icon, and on Linux
	 * the task bar shows the default icon too.
	 */
	a.setWindowIcon(QIcon(":/icons/pulseview.png"));

	/*
	 * The id this window is known by on Wayland, and the name of the
	 * desktop entry that carries the icon and the display name. All of
	 * them have to agree: this value, the installed U3LogicAnalyzer.desktop
	 * and the id in the AppStream metadata. When they do not, the shell
	 * shows the window title and a placeholder icon in the task bar.
	 */
	QGuiApplication::setDesktopFileName(QStringLiteral("U3LogicAnalyzer"));
	
	// Directory that holds the executable: everything shipped with the
	// application sits next to it.
	QString exeDir = QCoreApplication::applicationDirPath();

	/*
	 * SIGROKDECODE_DIR: point libsigrokdecode at the protocol decoders of
	 * this package. Doing it here is what lets the application run without
	 * a wrapper script (no run.sh / run.bat) that exports the variable.
	 * A value coming from the environment always wins.
	 */
	{
		const QStringList decoder_paths = QStringList()
			<< QDir(exeDir).filePath("share/libsigrokdecode/decoders")
			<< QDir(exeDir).filePath("decoders")
			<< QDir(exeDir).filePath("../Resources/decoders")
			<< QDir(exeDir).filePath("../../install/share/libsigrokdecode/decoders")
			<< QDir(exeDir).filePath("../../../install/share/libsigrokdecode/decoders");

		for (const QString &path : decoder_paths) {
			if (QFileInfo(path).isDir()) {
				setEnvIfNotExist("SIGROKDECODE_DIR", path);
				break;
			}
		}
	}

	/*
	 * SIGROK_FIRMWARE_DIR: where libsigrok looks for the firmware a device
	 * needs loaded into it. The FX2 analyzers are the ones that want it -
	 * an FX2 has no flash, so the driver downloads fx2lafw into its RAM
	 * every time the board is powered and scanned, out of these files.
	 * Same idea as the decoders above: shipped next to the executable,
	 * and a value from the environment always wins.
	 */
	{
		const QStringList firmware_paths = QStringList()
			<< QDir(exeDir).filePath("share/sigrok-firmware")
			<< QDir(exeDir).filePath("sigrok-firmware")
			<< QDir(exeDir).filePath("../Resources/sigrok-firmware")
			<< QDir(exeDir).filePath("../../install/share/sigrok-firmware")
			<< QDir(exeDir).filePath("../../../install/share/sigrok-firmware");

		for (const QString &path : firmware_paths) {
			if (QFileInfo(path).isDir()) {
				setEnvIfNotExist("SIGROK_FIRMWARE_DIR", path);
				break;
			}
		}
	}

	#ifdef _WIN32
    // Set the process working directory (equivalent to cd /d %~dp0)
    // SetCurrentDirectoryW(reinterpret_cast<const wchar_t*>(exeDir.utf16()));

    // PYTHONHOME: keep it if set, otherwise use exeDir/python-portable
    QString pythonHomeDefault = QDir(exeDir).filePath("python-portable");
    setEnvIfNotExist("PYTHONHOME", pythonHomeDefault);

    // PATH: the exe directory should always be prepended, so do not skip when set; use the helper above if you want conditional behaviour
    wchar_t pathBuf[32768] = {0};
    DWORD pathLen = GetEnvironmentVariableW(L"PATH", pathBuf, 32768);
    QString oldPath;
    if (pathLen > 0 && pathLen < 32768)
    {
        oldPath = QString::fromWCharArray(pathBuf);
    }
    QString newPath = exeDir + ";" + oldPath;
    setEnvIfNotExist("PATH", newPath); // Note: PATH is almost always defined, so this line has no effect
	#endif
	
#ifdef ENABLE_FLOW
	// Initialise gstreamermm. Must be called before any other GLib stuff.
	Gst::init();

	// Initialize libsigrokflow. Must be called after Gst::init().
	Srf::init();
#endif

#ifdef _WIN32
	QFont currentFont = a.font();
	currentFont.setFamily("Microsoft YaHei");
	a.setFont(currentFont);
#endif

#ifdef ANDROID
	srau_init_environment();
	pv::AndroidLogHandler::install_callbacks();
	pv::AndroidAssetReader asset_reader;
#endif
	// Parse arguments
	while (true) {
		static const struct option long_options[] = {
			{"help", no_argument, nullptr, 'h'},
			{"version", no_argument, nullptr, 'V'},
			{"loglevel", required_argument, nullptr, 'l'},
			{"driver", required_argument, nullptr, 'd'},
			{"dont-scan", no_argument, nullptr, 'D'},
			{"input-file", required_argument, nullptr, 'i'},
			{"settings", required_argument, nullptr, 's'},
			{"input-format", required_argument, nullptr, 'I'},
			{"clean", no_argument, nullptr, 'c'},
			{"debug", no_argument, nullptr, 'g'},
			{"log-to-stdout", no_argument, nullptr, 's'},
			{nullptr, 0, nullptr, 0}
		};

		const int c = getopt_long(argc, argv,
			"h?VDcl:d:i:s:I:g", long_options, nullptr);
		if (c == -1)
			break;

		switch (c) {
		case 'h':
		case '?':
			usage();
			return 0;

		case 'V':
			show_version = true;
			break;

		case 'l':
		{
			loglevel = atoi(optarg);
			if (loglevel < 0 || loglevel > 5) {
				qDebug() << "ERROR: invalid log level spec.";
				loglevel = -1;
				break;
			}

			if (loglevel >= 5) {
				const QSettings settings;
				qDebug() << "Settings:" << settings.fileName()
					<< "format" << settings.format();
			}
			break;
		}

		case 'd':
			driver = optarg;
			break;

		case 'D':
			do_scan = false;
			break;

		case 'i':
			open_files.emplace_back(optarg);
			break;

		case 's':
			open_setup_file = optarg;
			break;

		case 'I':
			open_file_format = optarg;
			break;

		case 'c':
			restore_sessions = false;
			break;

		case 'g':
			debug_console = true;
			break;
		}
	}
	argc -= optind;
	argv += optind;

	for (int i = 0; i < argc; i++)
		open_files.emplace_back(argv[i]);

#ifdef _WIN32
	if (debug_console) {
		AllocConsole();
		freopen("CONOUT$", "w", stdout);
		freopen("CONOUT$", "w", stderr);
		freopen("CONIN$", "r", stdin);
	}
#endif

	qRegisterMetaType<uint64_t>("uint64_t");
	qRegisterMetaType<pv::util::Timestamp>("util::Timestamp");
	qRegisterMetaType<SharedPtrToSegment>("SharedPtrToSegment");
	qRegisterMetaType<shared_ptr<pv::data::SignalBase>>("shared_ptr<SignalBase>");

	// Prepare the global settings since logging needs them early on
	pv::GlobalSettings settings;
	settings.add_change_handler(&a);  // Only the application object can't register itself
	settings.save_internal_defaults();
	settings.set_defaults_where_needed();
	settings.apply_language();
	settings.apply_theme();

	/* A protocol decoder carries its own description, in as many languages as
	 * it has been translated to, and picks one when its package is imported.
	 * That happens further down, in srd_decoder_load_all(), so the choice has
	 * to be in the environment by then. */
	qputenv("U3_UI_LANG", settings.value(
		pv::GlobalSettings::Key_General_Language).toString().toUtf8());

	pv::logging.init();

	/* In place before the first scan walks the drivers. */
	pv::platform::install_device_transport();

	// Initialise libsigrok
	context = sigrok::Context::create();
	pv::Session::sr_context = context;

	// Apply loglevel after context is created
	if (loglevel >= 0 && loglevel <= 5)
		context->set_log_level(sigrok::LogLevel::get(loglevel));

#if ENABLE_STACKTRACE
	QString temp_path = QStandardPaths::standardLocations(
		QStandardPaths::TempLocation).at(0);
	stacktrace_filename = temp_path + "/pv_stacktrace.dmp";
	qDebug() << "Stack trace file is" << stacktrace_filename;

	::signal(SIGSEGV, &signal_handler);
	::signal(SIGABRT, &signal_handler);

	if (QFileInfo::exists(stacktrace_filename))
		process_stacktrace(temp_path);
#endif

#ifdef ANDROID
	context->set_resource_reader(&asset_reader);
#endif
	do {

#ifdef ENABLE_DECODE
#ifdef __APPLE__
		if (qEnvironmentVariableIsEmpty("SIGROKDECODE_DIR")) {
			const QString decoder_dir = QDir(a.applicationDirPath())
				.filePath("../Resources/decoders");
			if (QDir(decoder_dir).exists())
				qputenv("SIGROKDECODE_DIR",
					QFileInfo(decoder_dir).canonicalFilePath().toUtf8());
		}
#endif
#ifdef ANDROID
		/* The interpreter is linked into libsigrokdecode; the standard
		 * library it reads at start, and the scripts the decoders are
		 * written in, travel in the package and are unpacked here. */
		const bool python_ready = pv::platform::prepare_decoders();
#else
		const bool python_ready = true;
#endif
		const bool decoders_ready = python_ready && srd_init(nullptr) == SRD_OK;
		if (!decoders_ready) {
			qDebug() << "ERROR: libsigrokdecode init failed.";
		} else {
			/*
			 * The decoder library takes its log callback only once it
			 * is up. Asked for before srd_init() it answers "Library
			 * is not initialized." and the messages go nowhere; the
			 * level libsigrok was given is carried over here as well
			 * (see Logging::install_srd_handler()).
			 */
#ifdef ANDROID
			pv::AndroidLogHandler::install_srd_callback();
#endif
			pv::logging.install_srd_handler();
			srd_decoder_load_all();
		}
#endif

#ifndef ENABLE_STACKTRACE
		try {
#endif

		// Create the device manager, initialise the drivers
		if (!pv::MainWindow::checkSystemRequirements()) {
        	return 0;
    	}
		/* Linux: offer to install the udev access rules before scanning. */
		pv::MainWindow::checkUdevRules();
		pv::DeviceManager device_manager(context, driver, false);

		a.collect_version_info(device_manager);
		if (show_version) {
			a.print_version_info();
		} else {
			// Initialise the main window
			// pv::MainWindow w(device_manager);
			pv::MainWindow w;
			w.show();

			pv::util::apply_window_theme(&w, settings.current_theme_is_dark());
			// if (restore_sessions){
			// 	w.restore_sessions();
			// }
			if (open_files.empty()){
				w.add_default_session();
				w.add_default_setting();
				if (restore_sessions){
					w.restore_sessions();
				}
			}
			else{
				for (string& open_file : open_files)
					w.add_session_with_file(open_file, open_file_format, open_setup_file);

				/*
				 * A page holding a file has no board, but the poll is what
				 * notices one being plugged in afterwards, and nothing else
				 * starts it on this path.
				 */
				w.start_hot_plug();
			}

			/* Say so when a SIMD set the build accelerates with is missing. */
			pv::MainWindow::checkInstructionSupport(&w);

#ifdef ENABLE_SIGNALS
			if (SignalHandler::prepare_signals()) {
				SignalHandler *const handler = new SignalHandler(&w);
				QObject::connect(handler, SIGNAL(int_received()), &w, SLOT(close()));
				QObject::connect(handler, SIGNAL(term_received()), &w, SLOT(close()));
				QObject::connect(handler, SIGNAL(usr1_received()), &w, SLOT(on_run_stop_clicked()));
			} else
				qWarning() << "Could not prepare signal handler.";
#endif
			// Run the application
			ret = a.exec();
		}
#ifndef ENABLE_STACKTRACE
		} catch (exception& e) {
			qDebug() << "Exception:" << e.what();
		}
#endif

#ifdef ENABLE_DECODE
		// Destroy libsigrokdecode
		if (decoders_ready)
			srd_exit();
#endif

	} while (false);

	/*
	 * Let the backend go here, while Qt and the DLLs are still up. Left to
	 * the pointers themselves, the last reference is a static that dies
	 * after both, and that sr_exit() is what crashed on the way out.
	 */
	pv::Session::sr_context.reset();
	context.reset();

	return ret;
}
