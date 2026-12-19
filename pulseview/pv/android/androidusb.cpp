/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on libsigrok.
 *
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <cstdio>

#include <glib.h>
#include <android/log.h>

#include <QCoreApplication>
#include <QJniEnvironment>
#include <qnativeinterface.h>

#include "androidusb.hpp"
#include "../../../libsigrok/src/android_usb.h"

namespace pv {

namespace {

const char *const UsbHelperClass = "org/sigrok/androidutils/UsbHelper";
const char *const UsbHelperName = "org.sigrok.androidutils.UsbHelper";

/*
 * FindClass on a thread that did not enter native code from one of the
 * application classes falls back to the system loader, which cannot see the
 * APK. The activity knows the loader that can, so the lookup goes through it.
 */
jclass load_through_activity(JNIEnv *env)
{
	const auto context = QNativeInterface::QAndroidApplication::context();
	if (!context.isValid())
		return nullptr;

	const jobject context_object = context.object<jobject>();

	const jclass context_class = env->GetObjectClass(context_object);
	if (!context_class)
		return nullptr;

	const jmethodID get_loader = env->GetMethodID(context_class, "getClassLoader",
		"()Ljava/lang/ClassLoader;");
	if (!get_loader)
		return nullptr;

	const jobject loader = env->CallObjectMethod(context_object, get_loader);
	if (!loader)
		return nullptr;

	const jclass loader_class = env->FindClass("java/lang/ClassLoader");
	if (!loader_class)
		return nullptr;

	const jmethodID load_class = env->GetMethodID(loader_class, "loadClass",
		"(Ljava/lang/String;)Ljava/lang/Class;");
	if (!load_class)
		return nullptr;

	const jstring name = env->NewStringUTF(UsbHelperName);
	if (!name)
		return nullptr;

	auto cls = static_cast<jclass>(env->CallObjectMethod(loader, load_class, name));

	env->DeleteLocalRef(name);
	env->DeleteLocalRef(loader);
	env->DeleteLocalRef(loader_class);
	env->DeleteLocalRef(context_class);

	if (env->ExceptionCheck()) {
		env->ExceptionClear();
		return nullptr;
	}

	return cls;
}

/*
 * Kept for the life of the process: the class is part of the application and
 * a global reference keeps it valid on every thread that asks for it.
 */
jclass helper_class(JNIEnv *env)
{
	static jclass cached = nullptr;

	if (cached)
		return cached;

	jclass local = env->FindClass(UsbHelperClass);
	if (!local) {
		env->ExceptionClear();
		local = load_through_activity(env);
	}

	if (!local) {
		env->ExceptionClear();
		__android_log_print(ANDROID_LOG_ERROR, "PV-USB",
			"UsbHelper class not found");
		return nullptr;
	}

	cached = static_cast<jclass>(env->NewGlobalRef(local));
	env->DeleteLocalRef(local);

	return cached;
}

int bridge_enumerate(struct sr_android_usb_dev **devs)
{
	*devs = nullptr;

	QJniEnvironment environment;
	if (!environment.isValid())
		return -1;

	JNIEnv *env = environment.jniEnv();
	jclass cls = helper_class(env);
	if (!cls)
		return -1;

	jmethodID details = env->GetStaticMethodID(cls, "deviceDetails",
		"()[Ljava/lang/String;");
	if (!details) {
		env->ExceptionClear();
		return -1;
	}

	auto rows = static_cast<jobjectArray>(
		env->CallStaticObjectMethod(cls, details));

	if (env->ExceptionCheck()) {
		env->ExceptionDescribe();
		env->ExceptionClear();
		return -1;
	}

	if (!rows)
		return 0;

	const jsize row_count = env->GetArrayLength(rows);
	auto *result = static_cast<struct sr_android_usb_dev *>(
		g_malloc0(sizeof(struct sr_android_usb_dev) * (row_count > 0 ? row_count : 1)));
	int found = 0;

	for (jsize i = 0; i < row_count; i++) {
		auto row = static_cast<jstring>(env->GetObjectArrayElement(rows, i));
		if (!row)
			continue;

		const char *text = env->GetStringUTFChars(row, nullptr);
		if (text) {
			gchar **fields = g_strsplit(text, " ", 5);
			int vid = 0, pid = 0, permitted = 0;

			if (g_strv_length(fields) == 5 &&
				sscanf(fields[1], "%d", &vid) == 1 &&
				sscanf(fields[2], "%d", &pid) == 1 &&
				sscanf(fields[3], "%d", &permitted) == 1) {
				result[found].name = g_strdup(fields[0]);
				result[found].serial = g_strdup(fields[4]);
				result[found].vid = vid;
				result[found].pid = pid;
				result[found].permitted = permitted ? TRUE : FALSE;
				found++;
			}

			g_strfreev(fields);
			env->ReleaseStringUTFChars(row, text);
		}

		env->DeleteLocalRef(row);
	}

	env->DeleteLocalRef(rows);

	__android_log_print(ANDROID_LOG_INFO, "PV-USB",
		"UsbManager reported %d device(s)", found);

	*devs = result;

	return found;
}

void bridge_free_devices(struct sr_android_usb_dev *devs, int count)
{
	if (!devs)
		return;

	for (int i = 0; i < count; i++) {
		g_free(devs[i].name);
		g_free(devs[i].serial);
	}

	g_free(devs);
}

int bridge_open(const char *name)
{
	QJniEnvironment environment;
	if (!environment.isValid())
		return -1;

	JNIEnv *env = environment.jniEnv();
	jclass cls = helper_class(env);
	if (!cls)
		return -1;

	jmethodID open = env->GetStaticMethodID(cls, "open", "(Ljava/lang/String;I)I");
	if (!open) {
		env->ExceptionClear();
		return -1;
	}

	auto jname = env->NewStringUTF(name);
	if (!jname)
		return -1;

	jint fd = env->CallStaticIntMethod(cls, open, jname, 0);

	if (env->ExceptionCheck()) {
		env->ExceptionClear();
		fd = -1;
	}

	env->DeleteLocalRef(jname);

	return static_cast<int>(fd);
}

void bridge_close(const char *name)
{
	QJniEnvironment environment;
	if (!environment.isValid())
		return;

	JNIEnv *env = environment.jniEnv();
	jclass cls = helper_class(env);
	if (!cls)
		return;

	jmethodID close = env->GetStaticMethodID(cls, "closeDevice",
		"(Ljava/lang/String;)V");
	if (!close) {
		env->ExceptionClear();
		return;
	}

	auto jname = env->NewStringUTF(name);
	if (!jname)
		return;

	env->CallStaticVoidMethod(cls, close, jname);

	if (env->ExceptionCheck())
		env->ExceptionClear();

	env->DeleteLocalRef(jname);
}

} // namespace

int android_usb_hotplug_generation()
{
	/* The environment has to outlive the calls below: a temporary would
	 * attach this thread for the length of one statement and detach it -
	 * taking the JNIEnv it handed out with it - before the first use. */
	QJniEnvironment environment;
	if (!environment.isValid())
		return 0;

	JNIEnv *env = environment.jniEnv();
	if (!env)
		return 0;

	jclass cls = helper_class(env);
	if (!cls)
		return 0;

	jmethodID generation = env->GetStaticMethodID(cls, "hotplugGeneration", "()I");
	if (!generation) {
		env->ExceptionClear();
		return 0;
	}

	const jint value = env->CallStaticIntMethod(cls, generation);

	if (env->ExceptionCheck()) {
		env->ExceptionClear();
		return 0;
	}

	return value;
}

void install_android_usb_bridge()
{
	static const struct sr_android_usb_bridge bridge = {
		bridge_enumerate,
		bridge_free_devices,
		bridge_open,
		bridge_close,
	};

	sr_android_usb_set_bridge(&bridge);
}

} // namespace pv
