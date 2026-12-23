##
## This file is part of the PulseView project.
##
## Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
## Copyright (C) 2012-2013 Alexandru Gagniuc <mr.nuke.me@gmail.com>
## Copyright (C) 2020 Soeren Apel <soeren@apelpie.net>
##
## This program is free software: you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation, either version 2 of the License, or
## (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License
## along with this program.  If not, see <http://www.gnu.org/licenses/>.
##

cmake_minimum_required(VERSION 3.5)

project(pulseview C CXX)

include(GNUInstallDirs)

# Let AUTOMOC and AUTOUIC process GENERATED files.
if(POLICY CMP0071)
	cmake_policy(SET CMP0071 NEW)
endif()

# Only interpret if() arguments as variables or keywords when unquoted.
if(POLICY CMP0054)
	cmake_policy(SET CMP0054 NEW)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/CMake")

#===============================================================================
#= User Options
#-------------------------------------------------------------------------------

option(DISABLE_WERROR "Build without -Werror" TRUE)
option(ENABLE_SIGNALS "Build with UNIX signals" TRUE)
option(ENABLE_STACKTRACE "Enable stack trace when crashing" FALSE)
option(ENABLE_DECODE "Build with libsigrokdecode" TRUE)
option(ENABLE_FLOW "Build with libsigrokflow" FALSE)
option(ENABLE_TESTS "Enable unit tests" FALSE)
option(STATIC_PKGDEPS_LIBS "Statically link to (pkg-config) libraries" FALSE)

if(WIN32)
	# On Windows/MinGW we need to statically link to libraries.
	# This option is user configurable, but enable it by default on win32.
	# DISABLED: Qt5-static injects -static which conflicts with dynamic GLib linking
	# set(STATIC_PKGDEPS_LIBS TRUE)

	# Windows does not support UNIX signals.
	set(ENABLE_SIGNALS FALSE)
endif()

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING
	"Choose the type of build (None, Debug, Release, RelWithDebInfo, MinSizeRel)."
	FORCE)
endif()

#===============================================================================
#= Documentation
#-------------------------------------------------------------------------------

# add_subdirectory(manual)  # Disabled: not needed for CH32H417 build

#===============================================================================
#= Dependencies
#-------------------------------------------------------------------------------

list(APPEND PKGDEPS glib-2.0>=2.28.0)
list(APPEND PKGDEPS glibmm-2.4>=2.28.0)

if(ENABLE_FLOW)
	list(APPEND PKGDEPS gstreamermm-1.0>=1.8.0)
	list(APPEND PKGDEPS libsigrokflow>=0.1.0)
endif()

set(LIBSR_CXX_BINDING "libsigrokcxx>=0.5.2")
list(APPEND PKGDEPS "${LIBSR_CXX_BINDING}")

if(ENABLE_DECODE)
	list(APPEND PKGDEPS libsigrokdecode>=0.5.2)
endif()

# libsigrokandroidutils now lives in android/utils, so it is compiled in
# rather than linked from an external install.

find_package(PkgConfig)
pkg_check_modules(LIBSRCXX ${LIBSR_CXX_BINDING})
if(NOT LIBSRCXX_FOUND OR NOT LIBSRCXX_VERSION)
	message(FATAL_ERROR "libsigrok C++ bindings missing, check libsigrok's 'configure' output (missing dependencies?)")
endif()
pkg_check_modules(PKGDEPS REQUIRED ${PKGDEPS})

set(CMAKE_AUTOMOC TRUE)

#===============================================================================
#= Qt version
#= The application builds against Qt 6 by default; pick Qt 5 with
#= -DQT_VERSION_MAJOR=5 (build.sh does it for you with --qt5).
#-------------------------------------------------------------------------------

set(QT_VERSION_MAJOR "6" CACHE STRING "Qt major version to build against (5 or 6)")
set_property(CACHE QT_VERSION_MAJOR PROPERTY STRINGS "5" "6")

if(QT_VERSION_MAJOR STREQUAL "6")
	set(QT_MIN_VERSION 6.2)
	# Qt 6 renamed the commands and dropped the version prefix.
	set(QT_QT6 TRUE)
	# Qt 6 does not build with anything below C++17.
	set(QT_CXX_STANDARD "c++17")
elseif(QT_VERSION_MAJOR STREQUAL "5")
	set(QT_MIN_VERSION 5.3)
	set(QT_QT6 FALSE)
	set(QT_CXX_STANDARD "c++14")
else()
	message(FATAL_ERROR "QT_VERSION_MAJOR must be 5 or 6 (got '${QT_VERSION_MAJOR}')")
endif()

find_package(Qt${QT_VERSION_MAJOR} ${QT_MIN_VERSION} COMPONENTS Core Gui LinguistTools Widgets Svg REQUIRED)

message(STATUS "Qt version: ${Qt${QT_VERSION_MAJOR}_VERSION}")

# Qt DBus is how the color scheme of a Linux desktop is read: the
# desktops announce it through the freedesktop portal, and Qt 6 only
# reports one of its own where its platform theme follows the desktop.
# Nowhere else is it needed, so it is only looked for where it is used.
if(UNIX AND NOT APPLE)
	find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS DBus)
endif()

#= The FluentUI3 style of the widget style setting. It is built as a
#= static library rather than loaded as a style plugin because the Qt
#= in use is static. It is added here and not further down because the
#= application sets its own C++ standard with add_definitions() below,
#= and a sub-directory only picks up what is set at the point where it
#= is added.
add_subdirectory(3rdparty/fluentui3style)

if(WIN32)
	# MXE workaround: Use pkg-config to find the Qt libs.
	# https://github.com/mxe/mxe/issues/1642
	# Not required (and doesn't work) on MSYS2.
	if(NOT DEFINED ENV{MSYSTEM})
		pkg_check_modules(QTALL REQUIRED
			Qt${QT_VERSION_MAJOR}Widgets>=${QT_MIN_VERSION}
			Qt${QT_VERSION_MAJOR}Gui>=${QT_MIN_VERSION}
			Qt${QT_VERSION_MAJOR}Svg>=${QT_MIN_VERSION})
	endif()
endif()

set(QT_LIBRARIES Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Svg)

set(BOOSTCOMPS filesystem serialization system)
if(ENABLE_TESTS)
	list(APPEND BOOSTCOMPS unit_test_framework)
endif()

# Boost.System has been header-only since 1.69 and its CMake package
# was removed in Boost 1.89, so retry without it when the first
# find_package() call fails on newer Boost releases.
macro(find_boost_required _minver)
	# Boost has carried a CMake package of its own since 1.70, and the
	# FindBoost module that was used before it was taken out of CMake in
	# 3.30 (CMP0167), where it first warns and is then gone. So Boost is
	# asked for its own package first, and the module is only used where
	# there is none, which is how an old distribution looks.
	find_package(Boost ${_minver} QUIET CONFIG COMPONENTS ${BOOSTCOMPS})
	if(NOT Boost_FOUND)
		list(REMOVE_ITEM BOOSTCOMPS system)
		find_package(Boost ${_minver} QUIET CONFIG COMPONENTS ${BOOSTCOMPS})
	endif()
	if(NOT Boost_FOUND)
		find_package(Boost ${_minver} QUIET COMPONENTS ${BOOSTCOMPS})
	endif()
	if(NOT Boost_FOUND)
		list(REMOVE_ITEM BOOSTCOMPS system)
		find_package(Boost ${_minver} COMPONENTS ${BOOSTCOMPS} REQUIRED)
	endif()
endmacro()

if(ENABLE_STACKTRACE)
	include(FindBacktrace)
	if (Backtrace_FOUND)
		set(_Boost_STACKTRACE_BACKTRACE_HEADERS "boost/stacktrace.hpp")
		list(APPEND BOOSTCOMPS stacktrace_backtrace)
	else()
		set(_Boost_STACKTRACE_BASIC_HEADERS     "boost/stacktrace.hpp")
		list(APPEND BOOSTCOMPS stacktrace_basic)
	endif()
	find_boost_required(1.65.1)
else()
	find_boost_required(1.55)
endif()

# Find the platform's thread library (needed for C++11 threads).
# This will set ${CMAKE_THREAD_LIBS_INIT} to the correct, OS-specific value.
find_package(Threads REQUIRED)

# Check for explicit link against libatomic
#
# Depending on the toolchain, linking a program using atomic functions may need
# "-latomic" explicitly passed to the linker
#
# This check first tests if atomics are available in the C-library, if not and
# libatomic exists, then it runs the same test with -latomic added to the
# linker flags.

# Helper for checking for atomics
function(check_working_cxx_atomics varname additional_lib)
  include(CheckCXXSourceCompiles)
  include(CMakePushCheckState)
  cmake_push_check_state()
  set(CMAKE_REQUIRED_FLAGS "-std=c++11")
  set(CMAKE_REQUIRED_LIBRARIES "${additional_lib}")
  set(CMAKE_REQUIRED_QUIET 1)
  CHECK_CXX_SOURCE_COMPILES("
#include <atomic>
std::atomic<int> x;
int main() {
  return std::atomic_fetch_add_explicit(&x, 1, std::memory_order_seq_cst);
}
" ${varname})
  cmake_pop_check_state()
endfunction(check_working_cxx_atomics)

# First check if atomics work without the library.
# If not, check if the library exists, and atomics work with it.
check_working_cxx_atomics(HAVE_CXX_ATOMICS_WITHOUT_LIB "")
if(HAVE_CXX_ATOMICS_WITHOUT_LIB)
  message(STATUS "Atomics provided by the C-library - yes")
else()
  message(STATUS "Atomics provided by the C-library - no")
  find_library(LIBATOMIC_LIBRARY NAMES atomic PATH_SUFFIXES lib)
  if(LIBATOMIC_LIBRARY)
    check_working_cxx_atomics(HAVE_CXX_ATOMICS_WITH_LIB "${LIBATOMIC_LIBRARY}")
    if (HAVE_CXX_ATOMICS_WITH_LIB)
      message(STATUS "Atomics provided by libatomic - yes")
    else()
      message(STATUS "Atomics provided by libatomic - no")
      message(FATAL_ERROR "Compiler must support std::atomic!")
    endif()
  else()
    message(FATAL_ERROR "Compiler appears to require libatomic, but cannot find it.")
  endif()
endif()

# Check availability of features which depend on library versions.
# TODO Ideally use check_symbol_exists() instead, reduce boilerplate.
if(ENABLE_DECODE)
	include(CheckCSourceCompiles)
	include(CMakePushCheckState)
	cmake_push_check_state()
	set(CMAKE_REQUIRED_INCLUDES "${PKGDEPS_INCLUDE_DIRS}")
	set(CMAKE_REQUIRED_LIBRARIES "sigrokdecode")
	foreach (LPATH ${PKGDEPS_LIBRARY_DIRS})
		list(APPEND CMAKE_REQUIRED_LINK_OPTIONS "-L${LPATH}")
	endforeach ()
	check_c_source_compiles("
	#include <libsigrokdecode/libsigrokdecode.h>
	int main(int argc, char *argv[])
	{
		(void)argc;
		(void)argv;
		return srd_session_send_eof(NULL);
	}
	" HAVE_SRD_SESSION_SEND_EOF)
	cmake_pop_check_state()
endif()

#===============================================================================
#= System Introspection
#-------------------------------------------------------------------------------

include(memaccess)
memaccess_check_unaligned_le(HAVE_UNALIGNED_LITTLE_ENDIAN_ACCESS)

#===============================================================================
#= Config Header
#-------------------------------------------------------------------------------

set(PV_TITLE U3LogicAnalyzer)
set(PV_VERSION_STRING "0.3.1")

set(PV_GLIBMM_VERSION ${PKGDEPS_glibmm-2.4_VERSION})

include(GetGitRevisionDescription)

# Append the revision hash unless we are exactly on a tagged release.
git_describe(PV_TAG_VERSION_STRING --match "pulseview-${PV_VERSION_STRING}" --exact-match)
if(NOT PV_TAG_VERSION_STRING)
	get_git_head_revision(PV_REVSPEC PV_HASH)
	# A source tarball carries no .git. The hash then comes from the caller
	# (-DPV_GIT_HASH) or from the .git-revision file the packer wrote, so a
	# build from an archive still names the commit in the window title.
	if(NOT PV_HASH)
		if(DEFINED PV_GIT_HASH AND PV_GIT_HASH)
			set(PV_HASH "${PV_GIT_HASH}")
		elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git-revision")
			file(READ "${CMAKE_CURRENT_SOURCE_DIR}/.git-revision" PV_HASH)
			string(STRIP "${PV_HASH}" PV_HASH)
		endif()
	endif()
	if(PV_HASH)
		string(SUBSTRING "${PV_HASH}" 0 7 PV_SHORTHASH)
		set(PV_VERSION_STRING "${PV_VERSION_STRING}-git-${PV_SHORTHASH}")
	endif()

	# Non-tagged releases use the unstable manual
	set(PV_MANUAL_VERSION "unstable")
else()
	# Tagged releases use a fixed manual version
	set(PV_MANUAL_VERSION ${PV_VERSION_STRING})
endif()

if(PV_VERSION_STRING MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(-[-0-9a-z]*)?$")
	set(PV_VERSION_MAJOR ${CMAKE_MATCH_1})
	set(PV_VERSION_MINOR ${CMAKE_MATCH_2})
	set(PV_VERSION_MICRO ${CMAKE_MATCH_3})
	set(PV_VERSION_SUFFIX ${CMAKE_MATCH_4})
endif()

# The Windows resource version is four integers and cannot carry the
# "-git-<hash>" suffix PV_VERSION_STRING may end up with. That suffix still
# reaches the user through the window title, which formats PV_VERSION_STRING.
# "DEFINED", not a bare test: a major version of 0 reads as false in if().
if(DEFINED PV_VERSION_MAJOR)
	set(PV_VERSION_QUAD_COMMA "${PV_VERSION_MAJOR},${PV_VERSION_MINOR},${PV_VERSION_MICRO},0")
	set(PV_VERSION_QUAD_DOT "${PV_VERSION_MAJOR}.${PV_VERSION_MINOR}.${PV_VERSION_MICRO}.0")
else()
	set(PV_VERSION_QUAD_COMMA 0,0,0,0)
	set(PV_VERSION_QUAD_DOT 0.0.0.0)
endif()

message(STATUS "${PV_TITLE} version: ${PV_VERSION_STRING}")

configure_file (
	${PROJECT_SOURCE_DIR}/config.h.in
	${PROJECT_BINARY_DIR}/config.h
)

#===============================================================================
#= Sources
#-------------------------------------------------------------------------------

set(pulseview_SOURCES
	main.cpp
	pv/application.cpp
	pv/devicemanager.cpp
	pv/globalsettings.cpp
	pv/logging.cpp
	pv/mainwindow.cpp
	pv/metadata_obj.cpp
	pv/session.cpp
	pv/shortcuts.cpp
	pv/storesession.cpp
	pv/usbapi.cpp
	pv/util.cpp
	pv/binding/binding.cpp
	pv/binding/inputoutput.cpp
	pv/binding/device.cpp
	pv/data/analog.cpp
	pv/data/analogsegment.cpp
	pv/data/logic.cpp
	pv/data/logicsegment.cpp
	pv/data/mathsignal.cpp
	pv/data/signalbase.cpp
	pv/data/signaldata.cpp
	pv/data/segment.cpp
	pv/devices/device.cpp
	pv/devices/file.cpp
	pv/devices/hardwaredevice.cpp
	pv/devices/inputfile.cpp
	pv/devices/sessionfile.cpp
	pv/dialogs/agent_prompts.cpp
	pv/dialogs/connect.cpp
	pv/dialogs/decoder_channel_dialog.cpp
	pv/dialogs/iapdialog.cpp
	pv/dialogs/inputoutputoptions.cpp
	pv/dialogs/settings.cpp
	pv/dialogs/shortcutsdialog.cpp
	pv/dialogs/storeprogress.cpp
	pv/popups/deviceoptions.cpp
	pv/popups/channels.cpp
	pv/prop/bool.cpp
	pv/prop/double.cpp
	pv/prop/enum.cpp
	pv/prop/int.cpp
	pv/prop/property.cpp
	pv/prop/string.cpp
	pv/subwindows/subwindowbase.cpp
	pv/toolbars/mainbar.cpp
	pv/views/trace/analogsignal.cpp
	pv/views/trace/cursor.cpp
	pv/views/trace/cursorpair.cpp
	pv/views/trace/flag.cpp
	pv/views/trace/header.cpp
	pv/views/trace/mathsignal.cpp
	pv/views/trace/marginwidget.cpp
	pv/views/trace/logicsignal.cpp
	pv/views/trace/ruler.cpp
	pv/views/trace/signal.cpp
	pv/views/trace/timeitem.cpp
	pv/views/trace/timemarker.cpp
	pv/views/trace/trace.cpp
	pv/views/trace/tracegroup.cpp
	pv/views/trace/tracepalette.cpp
	pv/views/trace/tracetreeitem.cpp
	pv/views/trace/tracetreeitemowner.cpp
	pv/views/trace/triggermarker.cpp
	pv/views/trace/view.cpp
	pv/views/trace/viewitem.cpp
	pv/views/trace/viewitemowner.cpp
	pv/views/trace/viewitempaintparams.cpp
	pv/views/trace/viewport.cpp
	pv/views/trace/viewwidget.cpp
	pv/views/viewbase.cpp
	pv/views/trace/standardbar.cpp
	pv/widgets/colorbutton.cpp
	pv/widgets/colorpopup.cpp
	pv/widgets/devicetoolbutton.cpp
	pv/widgets/exportmenu.cpp
	pv/widgets/flowlayout.cpp
	pv/widgets/importmenu.cpp
	pv/widgets/popup.cpp
	pv/widgets/popuptoolbutton.cpp
	pv/widgets/splitbutton.cpp
	pv/widgets/sweeptimingwidget.cpp
	pv/widgets/timestampspinbox.cpp
	pv/widgets/wellarray.cpp
	pv/widgets/hovertoolbutton.cpp
)

# This list includes only QObject derived class headers.
set(pulseview_HEADERS
	pv/exprtk.hpp
	pv/logging.hpp
	pv/globalsettings.hpp
	pv/mainwindow.hpp
	pv/metadata_obj.hpp
	pv/session.hpp
	pv/shortcuts.hpp
	pv/storesession.hpp
	pv/binding/device.hpp
	pv/data/analog.hpp
	pv/data/analogsegment.hpp
	pv/data/logic.hpp
	pv/data/logicsegment.hpp
	pv/data/mathsignal.hpp
	pv/data/signalbase.hpp
	pv/dialogs/agent_prompts.hpp
	pv/dialogs/connect.hpp
	pv/dialogs/decoder_channel_dialog.hpp
	pv/dialogs/iapdialog.hpp
	pv/dialogs/inputoutputoptions.hpp
	pv/dialogs/settings.hpp
	pv/dialogs/shortcutsdialog.hpp
	pv/dialogs/storeprogress.hpp
	pv/popups/channels.hpp
	pv/popups/deviceoptions.hpp
	pv/prop/bool.hpp
	pv/prop/double.hpp
	pv/prop/enum.hpp
	pv/prop/int.hpp
	pv/prop/property.hpp
	pv/prop/string.hpp
	pv/subwindows/subwindowbase.hpp
	pv/toolbars/mainbar.hpp
	pv/views/trace/analogsignal.hpp
	pv/views/trace/cursor.hpp
	pv/views/trace/flag.hpp
	pv/views/trace/header.hpp
	pv/views/trace/logicsignal.hpp
	pv/views/trace/mathsignal.hpp
	pv/views/trace/marginwidget.hpp
	pv/views/trace/ruler.hpp
	pv/views/trace/signal.hpp
	pv/views/trace/timeitem.hpp
	pv/views/trace/timemarker.hpp
	pv/views/trace/trace.hpp
	pv/views/trace/tracegroup.hpp
	pv/views/trace/tracetreeitem.hpp
	pv/views/trace/triggermarker.hpp
	pv/views/trace/view.hpp
	pv/views/trace/viewitem.hpp
	pv/views/trace/viewport.hpp
	pv/views/trace/viewwidget.hpp
	pv/views/viewbase.hpp
	pv/views/trace/standardbar.hpp
	pv/widgets/colorbutton.hpp
	pv/widgets/colorpopup.hpp
	pv/widgets/devicetoolbutton.hpp
	pv/widgets/exportmenu.hpp
	pv/widgets/flowlayout.hpp
	pv/widgets/importmenu.hpp
	pv/widgets/popup.hpp
	pv/widgets/popuptoolbutton.hpp
	pv/widgets/splitbutton.hpp
	pv/widgets/sweeptimingwidget.hpp
	pv/widgets/timestampspinbox.hpp
	pv/widgets/wellarray.hpp
)

set(pulseview_RESOURCES
	pulseview.qrc
)

if(ENABLE_SIGNALS)
	list(APPEND pulseview_SOURCES signalhandler.cpp)
	list(APPEND pulseview_HEADERS signalhandler.hpp)
endif()

if(ENABLE_DECODE)
	list(APPEND pulseview_SOURCES
		pv/binding/decoder.cpp
		pv/data/decodesignal.cpp
		pv/data/decode/annotation.cpp
		pv/data/decode/decoder.cpp
		pv/data/decode/row.cpp
		pv/data/decode/rowdata.cpp
		pv/subwindows/decoder_selector/item.cpp
		pv/subwindows/decoder_selector/model.cpp
		pv/subwindows/decoder_selector/subwindow.cpp
		pv/views/decoder_binary/view.cpp
		pv/views/decoder_binary/QHexView.cpp
		pv/views/tabular_decoder/model.cpp
		pv/views/tabular_decoder/view.cpp
		pv/views/trace/decodetrace.cpp
		pv/widgets/decodergroupbox.cpp
		pv/widgets/decodermenu.cpp
	)

	list(APPEND pulseview_HEADERS
		pv/data/decodesignal.hpp
		pv/subwindows/decoder_selector/subwindow.hpp
		pv/views/decoder_binary/view.hpp
		pv/views/decoder_binary/QHexView.hpp
		pv/views/tabular_decoder/view.hpp
		pv/views/trace/decodetrace.hpp
		pv/widgets/decodergroupbox.hpp
		pv/widgets/decodermenu.hpp
	)
endif()

if(WIN32)
	# Use the sigrok icon for the pulseview.exe executable.
	set(CMAKE_RC_COMPILE_OBJECT "${CMAKE_RC_COMPILER} -O coff -I${CMAKE_CURRENT_SOURCE_DIR} <SOURCE> <OBJECT>")
	enable_language(RC)
	# Generated, not checked in: the version lives in one place only.
	configure_file(
		${CMAKE_CURRENT_SOURCE_DIR}/pulseviewico.rc.in
		${PROJECT_BINARY_DIR}/pulseviewico.rc
		@ONLY)
	list(APPEND pulseview_SOURCES ${PROJECT_BINARY_DIR}/pulseviewico.rc)
endif()

if(ANDROID)
	list(APPEND pulseview_SOURCES
		android/assetreader.cpp
		android/loghandler.cpp
		pv/android/android_platform.cpp
		pv/android/cursor_bridge.cpp
		pv/android/androidusb.cpp
		pv/android/density.cpp
		android/utils/lib/envsetup.cpp
		android/utils/lib/jvm_glue.cpp
	)
	# Carried in-tree so the build does not need the upstream
	# sigrok-androidutils checkout.
	include_directories(android/utils/lib)
else()
	# The other half of the platform hooks: every entry point there does
	# nothing, which is what the desktop wants.
	list(APPEND pulseview_SOURCES pv/platform_desktop.cpp)
endif()

if(QT_QT6)
	qt_add_resources(pulseview_RESOURCES_RCC ${pulseview_RESOURCES})
else()
	qt5_add_resources(pulseview_RESOURCES_RCC ${pulseview_RESOURCES})
endif()

#===============================================================================
#= Translations
#-------------------------------------------------------------------------------

file(GLOB TS_FILES ${CMAKE_SOURCE_DIR}/l10n/*.ts)
set_property(SOURCE ${TS_FILES} PROPERTY OUTPUT_LOCATION ${CMAKE_BINARY_DIR}/l10n)
if (NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
	configure_file("translations.qrc" "translations.qrc" COPYONLY)
endif ()

if(QT_QT6)
	# Qt 6 dropped the command that runs lupdate and lrelease in one go, and
	# refreshing the .ts files as part of the build rewrites them behind the
	# developer's back; build.sh runs lrelease itself instead.
	qt_add_translation(QM_FILES ${TS_FILES})
else()
	qt5_add_translation(QM_FILES ${TS_FILES})
	qt5_create_translation(QM_FILES ${pulseview_SOURCES} ${TS_FILES})
endif()

if(QT_QT6)
	qt_add_resources(pulseview_RESOURCES_RCC ${CMAKE_BINARY_DIR}/translations.qrc)
else()
	qt5_add_resources(pulseview_RESOURCES_RCC ${CMAKE_BINARY_DIR}/translations.qrc)
endif()

#===============================================================================
#= Global Definitions
#-------------------------------------------------------------------------------

add_definitions(-DQT_NO_KEYWORDS)
add_definitions(-D__STDC_LIMIT_MACROS)
add_definitions(-Wall -Wextra)
add_definitions(-std=${QT_CXX_STANDARD})
add_definitions(-DBOOST_MATH_DISABLE_FLOAT128=1)
add_definitions(-DGLIBMM_STATIC_COMPILATION -DGLIB_STATIC_COMPILATION)
# The MinGW headers declare a global 'byte' typedef that clashes with
# std::byte, which C++17 brings in. Qt 5 can be built without it, but Qt 6
# requires std::byte and refuses to compile when this is defined.
if(NOT QT_QT6)
	add_definitions(-D_HAS_STD_BYTE=0)
endif()
if(WIN32)
	add_definitions(-Wa,-mbig-obj -O3)
endif()

if(ENABLE_FLOW)
	add_definitions(-DENABLE_FLOW)
endif()

if(ENABLE_DECODE)
	add_definitions(-DENABLE_DECODE)
endif()

if(NOT DISABLE_WERROR)
	add_definitions(-Werror)
endif()

if(ENABLE_SIGNALS)
	add_definitions(-DENABLE_SIGNALS)
endif()

if(ENABLE_STACKTRACE)
	add_definitions(-DENABLE_STACKTRACE -no-pie -fno-pie)
	if (Backtrace_FOUND)
		add_definitions(-DBOOST_STACKTRACE_USE_BACKTRACE)
	endif()
endif()

#===============================================================================
#= Global Include Directories
#-------------------------------------------------------------------------------

include_directories(
	${CMAKE_CURRENT_BINARY_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}
	${Boost_INCLUDE_DIRS}
)

# hidapi headers for IAP / mainbar (pv/dialogs/iapdialog.cpp, pv/toolbars/mainbar.hpp).
# Resolve the directory that *contains* hidapi/hidapi.h so the sources can
# consistently use #include <hidapi/hidapi.h> on every platform / distro layout.
find_package(PkgConfig QUIET)
# Only some distributions ship a "hidapi" package: Debian and Ubuntu name
# the two back ends it is made of, so every name is tried.
foreach(_hidapi_module hidapi hidapi-libusb hidapi-hidraw)
	if(PkgConfig_FOUND)
		pkg_check_modules(HIDAPI_PC QUIET ${_hidapi_module})
	endif()
	if(HIDAPI_PC_INCLUDE_DIRS)
		break()
	endif()
endforeach()
set(_hidapi_include_dir "")
foreach(_hidapi_dir ${HIDAPI_PC_INCLUDE_DIRS})
	get_filename_component(_hidapi_parent "${_hidapi_dir}" DIRECTORY)
	if(EXISTS "${_hidapi_parent}/hidapi/hidapi.h")
		set(_hidapi_include_dir "${_hidapi_parent}")
		break()
	endif()
	if(EXISTS "${_hidapi_dir}/hidapi/hidapi.h")
		set(_hidapi_include_dir "${_hidapi_dir}")
		break()
	endif()
endforeach()
if(NOT _hidapi_include_dir)
	# find_path() does nothing when a variable of that name is already
	# set, not even when it is set to an empty string, so the search has
	# to go into a name that has not been touched above.
	find_path(_hidapi_include_dir NAMES hidapi/hidapi.h
		HINTS /mingw64/include /opt/homebrew/include)
endif()
if(_hidapi_include_dir)
	include_directories(${_hidapi_include_dir})
	message(STATUS "hidapi include dir: ${_hidapi_include_dir}")
else()
	message(WARNING "hidapi headers not found - the IAP firmware upgrade will not build")
endif()

if(STATIC_PKGDEPS_LIBS)
	include_directories(${PKGDEPS_STATIC_INCLUDE_DIRS})
else()
	include_directories(${PKGDEPS_INCLUDE_DIRS})
endif()

# Workaround for MSYS2: PKGDEPS_INCLUDE_DIRS may be empty even when pkg-config finds packages
# Manually add glib-2.0 and glibmm-2.4 include paths
if(WIN32 AND NOT PKGDEPS_INCLUDE_DIRS)
	# Get include directories from pkg-config for each package separately to avoid failures
	set(DEPS_INCLUDE_DIRS "")

	# glib-2.0
	execute_process(
		COMMAND pkg-config --cflags-only-I glib-2.0
		OUTPUT_VARIABLE GLIB_FLAGS
		OUTPUT_STRIP_TRAILING_WHITESPACE
		RESULT_VARIABLE GLIB_RESULT
		ERROR_QUIET
	)
	if(GLIB_RESULT EQUAL 0 AND GLIB_FLAGS)
		string(REPLACE "-I" "" GLIB_DIRS "${GLIB_FLAGS}")
		separate_arguments(GLIB_DIRS)
		list(APPEND DEPS_INCLUDE_DIRS ${GLIB_DIRS})
	endif()

	# glibmm-2.4
	execute_process(
		COMMAND pkg-config --cflags-only-I glibmm-2.4
		OUTPUT_VARIABLE GLIBMM_FLAGS
		OUTPUT_STRIP_TRAILING_WHITESPACE
		RESULT_VARIABLE GLIBMM_RESULT
		ERROR_QUIET
	)
	if(GLIBMM_RESULT EQUAL 0 AND GLIBMM_FLAGS)
		string(REPLACE "-I" "" GLIBMM_DIRS "${GLIBMM_FLAGS}")
		separate_arguments(GLIBMM_DIRS)
		list(APPEND DEPS_INCLUDE_DIRS ${GLIBMM_DIRS})
	endif()

	# libsigrok
	execute_process(
		COMMAND pkg-config --cflags-only-I libsigrok
		OUTPUT_VARIABLE LIBSIGROK_FLAGS
		OUTPUT_STRIP_TRAILING_WHITESPACE
		RESULT_VARIABLE LIBSIGROK_RESULT
		ERROR_QUIET
	)
	if(LIBSIGROK_RESULT EQUAL 0 AND LIBSIGROK_FLAGS)
		string(REPLACE "-I" "" LIBSIGROK_DIRS "${LIBSIGROK_FLAGS}")
		separate_arguments(LIBSIGROK_DIRS)
		list(APPEND DEPS_INCLUDE_DIRS ${LIBSIGROK_DIRS})
	endif()

	# libusb-1.0
	execute_process(
		COMMAND pkg-config --cflags-only-I libusb-1.0
		OUTPUT_VARIABLE LIBUSB_FLAGS
		OUTPUT_STRIP_TRAILING_WHITESPACE
		RESULT_VARIABLE LIBUSB_RESULT
		ERROR_QUIET
	)
	if(LIBUSB_RESULT EQUAL 0 AND LIBUSB_FLAGS)
		string(REPLACE "-I" "" LIBUSB_DIRS "${LIBUSB_FLAGS}")
		separate_arguments(LIBUSB_DIRS)
		list(APPEND DEPS_INCLUDE_DIRS ${LIBUSB_DIRS})
	endif()

	# hidapi (Windows: hidapi.pc; Linux: hidapi-hidraw / hidapi-libusb)
	execute_process(
		COMMAND pkg-config --cflags-only-I hidapi
		OUTPUT_VARIABLE HIDAPI_FLAGS
		OUTPUT_STRIP_TRAILING_WHITESPACE
		RESULT_VARIABLE HIDAPI_RESULT
		ERROR_QUIET
	)
	if(NOT HIDAPI_RESULT EQUAL 0 OR NOT HIDAPI_FLAGS)
		execute_process(
			COMMAND pkg-config --cflags-only-I hidapi-hidraw hidapi-libusb
			OUTPUT_VARIABLE HIDAPI_FLAGS
			OUTPUT_STRIP_TRAILING_WHITESPACE
			RESULT_VARIABLE HIDAPI_RESULT
			ERROR_QUIET
		)
	endif()
	if(HIDAPI_RESULT EQUAL 0 AND HIDAPI_FLAGS)
		string(REPLACE "-I" "" HIDAPI_DIRS "${HIDAPI_FLAGS}")
		separate_arguments(HIDAPI_DIRS)
		list(APPEND DEPS_INCLUDE_DIRS ${HIDAPI_DIRS})
	else()
		execute_process(
			COMMAND cygpath -m /mingw64/include/hidapi
			OUTPUT_VARIABLE HIDAPI_DIR
			OUTPUT_STRIP_TRAILING_WHITESPACE
			ERROR_QUIET
		)
		if(HIDAPI_DIR)
			list(APPEND DEPS_INCLUDE_DIRS ${HIDAPI_DIR})
		endif()
	endif()

	include_directories(${DEPS_INCLUDE_DIRS})
	message(STATUS "Manually added include dirs: ${DEPS_INCLUDE_DIRS}")
endif()

#===============================================================================
#= Linker Configuration
#-------------------------------------------------------------------------------

link_directories(${Boost_LIBRARY_DIRS})
if(WIN32 OR MINGW)
	link_directories(/mingw64/lib)
endif()

set(PULSEVIEW_LINK_LIBS
	${Boost_LIBRARIES}
	${QT_LIBRARIES}
	${CMAKE_THREAD_LIBS_INIT}
	${LIBATOMIC_LIBRARY}
)

# On Linux the bus watcher takes its entry points straight from the linked
# libusb, so the library has to be on the link line (Linux rejects transitive
# dependencies pulled in via libsigrok). On Windows every call goes through
# libusb-1.0.dll at run time and this only adds an unused import.
pkg_check_modules(LIBUSB_LINK QUIET libusb-1.0)
if(LIBUSB_LINK_FOUND)
	list(APPEND PULSEVIEW_LINK_LIBS ${LIBUSB_LINK_LIBRARIES})
endif()

# Same for hidapi: the IAP dialog talks to the HID IAP device directly.
# Prefer the libusb backend: it reaches the device over USB and does not need
# a /dev/hidraw node, which only exists while usbhid has bound the interface
# (it does not always, for example behind USB passthrough).
pkg_check_modules(HIDAPI_LIBUSB QUIET hidapi-libusb)
if(HIDAPI_LIBUSB_FOUND)
	list(APPEND PULSEVIEW_LINK_LIBS ${HIDAPI_LIBUSB_LIBRARIES})
else()
	pkg_check_modules(HIDAPI_HIDRAW QUIET hidapi-hidraw)
	if(HIDAPI_HIDRAW_FOUND)
		list(APPEND PULSEVIEW_LINK_LIBS ${HIDAPI_HIDRAW_LIBRARIES})
	else()
		pkg_check_modules(HIDAPI_ANY QUIET hidapi)
		if(HIDAPI_ANY_FOUND)
			list(APPEND PULSEVIEW_LINK_LIBS ${HIDAPI_ANY_LIBRARIES})
		endif()
	endif()
endif()

if(STATIC_PKGDEPS_LIBS)
	link_directories(${PKGDEPS_STATIC_LIBRARY_DIRS})
	list(APPEND PULSEVIEW_LINK_LIBS ${PKGDEPS_STATIC_LDFLAGS})
else()
	link_directories(${PKGDEPS_LIBRARY_DIRS})
	if(APPLE)
		list(APPEND PULSEVIEW_LINK_LIBS ${PKGDEPS_LDFLAGS})
	else()
		list(APPEND PULSEVIEW_LINK_LIBS "-Wl,-Bdynamic" ${PKGDEPS_LIBRARIES})
	endif()
endif()

# The style is linked in on every platform: it is what draws the widgets
# when the "FluentUI3" style is picked, and its headers are on the include
# path of the sources that ask it for its name and its palette.
list(APPEND PULSEVIEW_LINK_LIBS fluentui3style)

if(Qt${QT_VERSION_MAJOR}DBus_FOUND)
	list(APPEND PULSEVIEW_LINK_LIBS Qt${QT_VERSION_MAJOR}::DBus)
	add_definitions(-DPV_HAVE_QTDBUS)
endif()

if(WIN32)
	# On Windows we need to statically link the libqsvg imageformat
	# plugin (and the QtSvg component) for SVG graphics/icons to work.
	# We also need QWindowsIntegrationPlugin, Qt5PlatformSupport (only for
	# Qt < 5.8.0), and all Qt libs and their dependencies.
	add_definitions(-DQT_STATICPLUGIN)
	list(APPEND PULSEVIEW_LINK_LIBS Qt${QT_VERSION_MAJOR}::QSvgPlugin)
	list(APPEND PULSEVIEW_LINK_LIBS Qt${QT_VERSION_MAJOR}::QWindowsIntegrationPlugin)
	if(QT_VERSION_MAJOR STREQUAL "5" AND Qt5Gui_VERSION VERSION_LESS 5.8.0)
		list(APPEND PULSEVIEW_LINK_LIBS -lQt5PlatformSupport)
	endif()
	list(APPEND PULSEVIEW_LINK_LIBS ${QTALL_LDFLAGS})
	# Add hidapi for IAP dialog
	list(APPEND PULSEVIEW_LINK_LIBS -lhidapi -lsetupapi -lusb-1.0 -ldwmapi)
elseif(APPLE)
	# The pkg-config lookups above normally cover both libraries; Homebrew's
	# hidapi ships hidapi.pc rather than the -libusb variant, which the last
	# fallback there catches. Only a machine with no .pc file at all needs the
	# bare names, and even then the -L has to come from the environment.
	if(NOT HIDAPI_LIBUSB_FOUND AND NOT HIDAPI_HIDRAW_FOUND AND NOT HIDAPI_ANY_FOUND)
		list(APPEND PULSEVIEW_LINK_LIBS -lhidapi)
	endif()
	if(NOT LIBUSB_LINK_FOUND)
		list(APPEND PULSEVIEW_LINK_LIBS -lusb-1.0)
	endif()
endif()

if(ENABLE_STACKTRACE)
	list(APPEND PULSEVIEW_LINK_LIBS ${CMAKE_DL_LIBS} ${Backtrace_LIBRARIES})
	link_libraries("-no-pie -fno-pie")
endif()

if(ANDROID)
	list(APPEND PULSEVIEW_LINK_LIBS "-llog")
endif()

set(INPUT_FILES_LIST ${pulseview_SOURCES} ${pulseview_RESOURCES_RCC})

# The library the Android package carries is named after the application, and
# not after the project it grew out of: it is the name the loader is given in
# the manifest, the name a crash report shows and the name a symbol file has
# to match. androiddeployqt names the file lib<target>_<abi>.so and ignores
# OUTPUT_NAME, so the target itself is renamed here.
if(ANDROID)
	set(PV_APP_TARGET U3LogicAnalyzer)
else()
	set(PV_APP_TARGET ${PROJECT_NAME})
endif()
if(ANDROID)
	# Qt 6 only writes deployment settings for its own module targets, so the
	# application goes through qt_add_executable even though the result is a
	# shared library on this platform. Qt 5 on Android would need its own
	# manifest (Ministro-era meta-data) and its own dependency set.
	if(NOT QT_QT6)
		message(FATAL_ERROR
			"The Android target requires Qt 6. Qt 5 is still supported for the "
			"desktop builds.")
	endif()
	qt_add_executable(${PV_APP_TARGET} ${INPUT_FILES_LIST})
	# Without this androiddeployqt builds the package from Qt's own manifest,
	# and the USB permission handling in PulseViewActivity never runs.
	set_target_properties(${PV_APP_TARGET} PROPERTIES
		QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
	qt_android_generate_deployment_settings(${PV_APP_TARGET})
else()
	add_executable(${PV_APP_TARGET} ${INPUT_FILES_LIST})
endif()

# PRIVATE is required: qt_add_executable uses the keyword form on
# Android, and mixing the two signatures for one target is an error.
target_link_libraries(${PV_APP_TARGET} PRIVATE ${PULSEVIEW_LINK_LIBS})

if(ANDROID)
	# The window-system interface - the doorway a platform plugin feeds its
	# input through, and what the mouse mode's pointer now uses - sits with
	# Qt's private headers, under the versioned include directory. The
	# Android Qt package exports no GuiPrivate target, so the directory is
	# taken from Qt6::Gui's own include path.
	get_target_property(_pv_qt_gui_includes Qt6::Gui INTERFACE_INCLUDE_DIRECTORIES)
	if(_pv_qt_gui_includes)
		list(GET _pv_qt_gui_includes 0 _pv_qt_gui_include)
		target_include_directories(${PV_APP_TARGET} PRIVATE
			"${_pv_qt_gui_include}/${Qt6_VERSION}")
	endif()
endif()

# Rename output to U3LogicAnalyzer.exe. On Android the target itself already
# carries that name - androiddeployqt locates the library as
# lib<target>_<abi>.so and ignores OUTPUT_NAME.
if(NOT ANDROID)
	set_target_properties(${PV_APP_TARGET} PROPERTIES OUTPUT_NAME U3LogicAnalyzer)
endif()

# The packaged application carries libsigrok/libsigrokcxx/libsigrokdecode
# right next to the executable. Adding $ORIGIN to the RPATH lets the loader
# find them without a wrapper script exporting LD_LIBRARY_PATH, so the
# binary can be started directly (and from a .desktop file).
if(APPLE)
	set_property(TARGET ${PV_APP_TARGET} APPEND PROPERTY BUILD_RPATH "@executable_path/../Frameworks")
	set_target_properties(${PV_APP_TARGET} PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
elseif(UNIX)
	set_property(TARGET ${PV_APP_TARGET} APPEND PROPERTY BUILD_RPATH "\$ORIGIN")
	set_target_properties(${PV_APP_TARGET} PROPERTIES INSTALL_RPATH "\$ORIGIN")
endif()

if(WIN32 AND NOT ${CMAKE_BUILD_TYPE} STREQUAL "Debug")
	# Pass -mwindows so that no "DOS box" opens when PulseView is started.
	set_target_properties(${PV_APP_TARGET} PROPERTIES LINK_FLAGS "-mwindows")
endif()

#===============================================================================
#= Installation
#-------------------------------------------------------------------------------

# Install the executable.
install(TARGETS ${PV_APP_TARGET} DESTINATION bin/)

# Install the manpage.
install(FILES doc/pulseview.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1 COMPONENT doc)

# Install the desktop file.
install(FILES contrib/org.sigrok.PulseView.desktop DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)

# Install the AppData/AppStream file.
install(FILES contrib/org.sigrok.PulseView.appdata.xml DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/metainfo)

# Install the PulseView icons.
install(FILES icons/pulseview.png DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/48x48/apps)
install(FILES icons/pulseview.svg DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps)

# Generate Windows installer script.
configure_file(contrib/pulseview_cross.nsi.in ${CMAKE_CURRENT_BINARY_DIR}/contrib/pulseview_cross.nsi @ONLY)

#===============================================================================
#= Packaging (handled by CPack)
#-------------------------------------------------------------------------------

set(CPACK_PACKAGE_VERSION_MAJOR ${PV_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PV_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PV_VERSION_MICRO})
set(CPACK_PACKAGE_DESCRIPTION_FILE ${CMAKE_CURRENT_SOURCE_DIR}/README)
set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/COPYING)
set(CPACK_SOURCE_IGNORE_FILES ${CMAKE_CURRENT_BINARY_DIR} ".gitignore" ".git")
set(CPACK_SOURCE_PACKAGE_FILE_NAME "${CMAKE_PROJECT_NAME}-${PV_VERSION_STRING}")
set(CPACK_SOURCE_GENERATOR "TGZ")

include(CPack)

#===============================================================================
#= Tests
#-------------------------------------------------------------------------------

if(ENABLE_TESTS)
	add_subdirectory(test)
	enable_testing()
	add_test(test ${CMAKE_CURRENT_BINARY_DIR}/test/pulseview-test)
endif()
