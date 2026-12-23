/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnalyzer is based on PulseView.
 *
 * Copyright (C) 2017 Soeren Apel <soeren@apelpie.net>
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

#ifndef PULSEVIEW_PV_GLOBALSETTINGS_HPP
#define PULSEVIEW_PV_GLOBALSETTINGS_HPP

#include <map>

#include <glib.h>
#include <glibmm/variant.h>

#include <QPalette>
#include <QSettings>
#include <QString>
#include <QVariant>

#include "util.hpp"

class QStyle;

using std::map;
using std::pair;
using std::vector;

namespace pv {

/* The value of Key_General_Theme is an index into this list. */
extern const vector<QString> Themes;

/*
 * The widget style the themes are made for: it is the one that paints with
 * the palette on every platform, and the one the application starts out
 * with. The other styles the build carries are offered as well; see
 * Settings.
 */
extern const QString Style_Fusion;
extern const QString Style_Fluent;

enum UiTheme {
	/* Follow the color scheme the desktop reports. */
	Theme_System = 0,
	Theme_Light = 1,
	Theme_Dark = 2
};


class GlobalSettingsInterface
{
public:
	virtual void on_setting_changed(const QString &key, const QVariant &value) = 0;
};


class GlobalSettings : public QSettings
{
	Q_OBJECT

public:
	static const QString Key_General_Language;
	static const QString Key_General_Theme;
	static const QString Key_General_ThemeScheme;
	static const QString Key_General_Style;
	static const QString Key_General_SaveWithSetup;
	static const QString Key_General_StartAllSessions;
	static const QString Key_General_KeepFilteredOnly;
	static const QString Key_General_NoInstructionNotice;
	static const QString Key_View_ZoomToFitDuringAcq;
	static const QString Key_View_ZoomToFitAfterAcq;
	static const QString Key_View_TriggerIsZeroTime;
	static const QString Key_View_ColoredBG;
	static const QString Key_View_StickyScrolling;
	static const QString Key_View_AllowVerticalDragging;
	static const QString Key_View_ShowSamplingPoints;
	static const QString Key_View_FillSignalHighAreas;
	static const QString Key_View_FillSignalHighAreaColor;
	static const QString Key_View_ShowAnalogMinorGrid;
	static const QString Key_View_ConversionThresholdDispMode;
	static const QString Key_View_DefaultDivHeight;
	static const QString Key_View_DefaultLogicHeight;
	static const QString Key_View_SubWindowWidth;
	static const QString Key_View_ShowHoverMarker;
	/* Whether a running or armed capture covers the trace with the capture
	 * and trigger cover ("Waiting for trigger", "Capturing ..."). */
	static const QString Key_View_ShowCaptureMask;
	static const QString Key_View_SnapDistance;
	static const QString Key_View_CursorFillColor;
	static const QString Key_View_CursorShowInterval;
	static const QString Key_View_CursorShowFrequency;
	static const QString Key_View_CursorShowSamples;
	static const QString Key_Dec_InitialStateConfigurable;
	static const QString Key_Dec_ExportFormat;
	static const QString Key_Dec_AlwaysShowAllRows;
	static const QString Key_Dec_ColoredAnnotations;
	static const QString Key_Dec_Favorites;
	static const QString Key_Dec_FavoritesSeeded;
	static const QString Key_Log_BufferSize;
	static const QString Key_Log_NotifyOfStacktrace;
	
	static const QString Key_ThresholdLevel;
	static const QString Key_LedBrightness;
	static const QString Key_KeyStartStop;

	enum ConvThrDispMode {
		ConvThrDispMode_None = 0,
		ConvThrDispMode_Background,
		ConvThrDispMode_Dots
	};

public:
	GlobalSettings();

	void save_internal_defaults();
	void set_defaults_where_needed();
	void set_bright_theme_default_colors();
	void set_dark_theme_default_colors();
	void follow_theme_default_colors(bool dark);

	static bool current_theme_is_dark();
	void apply_theme();

	/*
	 * Makes a style of the one the setting names, in the way the style of
	 * the application is made. A window that needs a style of its own has
	 * to have one made: handing over the style of the application hands
	 * over its ownership as well, and the one it is handed to deletes it
	 * along with itself, leaving the application without a style.
	 */
	QStyle *create_style();

	void apply_language();

	static void add_change_handler(GlobalSettingsInterface *cb);
	static void remove_change_handler(GlobalSettingsInterface *cb);

	void setValue(const QString& key, const QVariant& value);

	/**
	 * Begins the tracking of changes. All changes will
	 * be recorded until stop_tracking() is called.
	 * The change tracking is global and doesn't support nesting.
	 */
	void start_tracking();

	/**
	 * Ends the tracking of changes without any changes to the settings.
	 */
	void stop_tracking();

	/**
	 * Ends the tracking of changes, undoing the changes since the
	 * change tracking began.
	 */
	void undo_tracked_changes();

	static void store_gvariant(QSettings &settings, GVariant *v);
	static GVariant* restore_gvariant(QSettings &settings);

	static void store_variantbase(QSettings &settings, Glib::VariantBase v);
	static Glib::VariantBase restore_variantbase(QSettings &settings);

	static void store_timestamp(QSettings &settings, const char *name, const pv::util::Timestamp &ts);
	static pv::util::Timestamp restore_timestamp(QSettings &settings, const char *name);

private:
	static vector<GlobalSettingsInterface*> callbacks_;

	static bool tracking_;
	static map<QString, QVariant> tracked_changes_;

	/* The palette Qt reported at startup, i.e. the one the platform asked for. */
	static QPalette default_palette_;

	static bool is_dark_theme_;

	/*
	 * Whether apply_theme() has run at least once. The first run has to
	 * treat the scheme as new even though it matches the initial value of
	 * is_dark_theme_ (a light scheme), because a color that was written
	 * under the other scheme is only corrected there.
	 */
	static bool theme_applied_;
};

} // namespace pv

#endif // PULSEVIEW_PV_GLOBALSETTINGS_HPP
