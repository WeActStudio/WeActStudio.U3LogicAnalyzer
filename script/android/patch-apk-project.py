"""Patch the project androiddeployqt just generated.

Everything here is regenerated on every build, so the fixes cannot live in the
Qt templates. Each edit is verified by reading the file back; a silent miss is
exactly what produced the "gradle re-downloads 146 MB every time" symptom.

Usage: python patch-apk-project.py <output-directory>
"""

import io
import os
import re
import sys

ALIYUN_REPOS = (
    "        maven { url 'https://maven.aliyun.com/repository/google' }\n"
    "        maven { url 'https://maven.aliyun.com/repository/central' }\n"
    "        maven { url 'https://maven.aliyun.com/repository/public' }"
)
TENCENT_GRADLE = "https\\://mirrors.cloud.tencent.com/gradle/"


def read(path):
    with io.open(path, encoding="utf-8") as f:
        return f.read().replace("\r\n", "\n")


def write(path, text):
    with io.open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def require(cond, what):
    if not cond:
        sys.exit("patch failed: " + what)


def main():
    d = sys.argv[1]

    p = os.path.join(d, "build.gradle")
    s = read(p)
    for indent in ("        ", "    "):
        old = indent + "google()\n" + indent + "mavenCentral()"
        new = "\n".join(line.replace("        ", indent) for line in ALIYUN_REPOS.split("\n"))
        s = s.replace(old, new)
    # The template assigns the raw property string to a boolean and Android 16+
    # rejects a compressed (legacy) payload as "not 16 KB aligned".
    s = s.replace("useLegacyPackaging = legacyPackaging", "useLegacyPackaging = false")
    # resConfig "en" (the template up to Qt 6.11) drops the Chinese
    # application name at packaging time. Qt 6.12 no longer restricts the
    # locales, so there is no line to replace there.
    s = s.replace('resConfig "en"', "resourceConfigurations += ['en', 'zh']")
    write(p, s)
    s = read(p)
    require("maven.aliyun.com" in s, "maven mirrors in build.gradle")
    require("useLegacyPackaging = false" in s, "uncompressed native libraries")
    require('resConfig "en"' not in s, "zh resources")

    g = os.path.join(d, "gradle.properties")
    t = read(g)
    t = re.sub(r"^androidCompileSdkVersion=.*$", "androidCompileSdkVersion=android-36", t, flags=re.M)
    t = re.sub(r"^androidPackageName=.*$", "androidPackageName=com.weactstudio.u3logicanalyzer", t, flags=re.M)
    write(g, t)
    t = read(g)
    require("androidCompileSdkVersion=android-36" in t, "compileSdk 36")
    require("androidPackageName=com.weactstudio.u3logicanalyzer" in t, "package name")

    m = os.path.join(d, "AndroidManifest.xml")
    u = read(m)
    u = re.sub(r'\s*package="[^"]*"', "", u, count=1)
    write(m, u)
    require('package="' not in read(m).split("<application")[0], "manifest package attribute")

    w = os.path.join(d, "gradle/wrapper/gradle-wrapper.properties")
    v = read(w)
    v = v.replace("https\\://services.gradle.org/distributions/", TENCENT_GRADLE)
    write(w, v)
    require(TENCENT_GRADLE in read(w), "gradle distribution mirror")

    print("patched: mirrors, sdk 36, package, gradle wrapper")


if __name__ == "__main__":
    main()
