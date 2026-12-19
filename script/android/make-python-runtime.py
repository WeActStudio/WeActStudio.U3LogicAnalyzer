#!/usr/bin/env python3
"""Collect what the protocol decoders need at run time.

libsigrokdecode carries its own Python interpreter, but an interpreter without
a standard library aborts on start. The two pieces it looks for - the library
and the decoder scripts - are taken from the build machine and put beside the
APK so that build-apk.sh can pack them:

    python313.zip   the standard library, importable straight from the archive
    decoders/       the .py files libsigrokdecode loads its decoders from
    decoders.id     a fingerprint of those files, see below

Usage: make-python-runtime.py --lib <Python-3.13/Lib> --decoders <decoders dir>
                              --out <directory>
"""

import argparse
import hashlib
import os
import shutil
import sys
import zipfile

# Directories that are of no use to a decoder: the test suite alone is two
# thirds of the library, and the rest is IDEs, demos and packaging tools.
SKIP_DIRS = {
    "test", "tests", "idlelib", "tkinter", "turtledemo", "ensurepip",
    "lib2to3", "pydoc_data", "venv", "site-packages", "distutils",
    "unittest", "asyncio", "concurrent", "multiprocessing", "curses",
    "dbm", "sqlite3", "wsgiref", "xmlrpc", "http", "urllib", "email",
    "html", "xml", "zoneinfo", "tomllib",
}

# Files that only matter to a source checkout.
SKIP_SUFFIXES = (".pyc", ".pyo", ".exe", ".dll", ".pdb")

# ctypes opens the interpreter as a shared library to reach the C API, and on
# Android it asks for "libpython3.13.so" by name. The interpreter here is
# linked into libsigrokdecode statically - no such file exists, and importing
# ctypes therefore fails, which is what the ir_irmp decoder needs first. The
# symbols are in the library that is already loaded, and PyDLL(None) opens the
# running image, so the name is only tried first and not required.
CTYPES_ORIGINAL = (
    "elif _sys.platform == \"android\":\n"
    "    pythonapi = PyDLL(\"libpython%d.%d.so\" % _sys.version_info[:2])\n"
)
CTYPES_PATCHED = (
    "elif _sys.platform == \"android\":\n"
    "    # Static interpreter: the C API is in the library that is already\n"
    "    # loaded, not in a libpython shared object on the search path.\n"
    "    try:\n"
    "        pythonapi = PyDLL(\"libpython%d.%d.so\" % _sys.version_info[:2])\n"
    "    except OSError:\n"
    "        pythonapi = PyDLL(None)\n"
)


def patch_stdlib(data, arc):
    """Rewrite the one place the standard library assumes a shared libpython."""
    if arc != "ctypes/__init__.py":
        return data
    text = data.decode("utf-8")
    if CTYPES_ORIGINAL not in text:
        # A different Python version moved the code; leaving it as it is would
        # silently bring back the failed import.
        sys.exit("ctypes/__init__.py does not match the expected source")
    return text.replace(CTYPES_ORIGINAL, CTYPES_PATCHED).encode("utf-8")


def build_zip(lib_dir, out_path):
    if not os.path.isdir(lib_dir):
        sys.exit("no standard library at %s" % lib_dir)

    members = []
    for root, dirs, files in os.walk(lib_dir):
        dirs[:] = sorted(d for d in dirs if d not in SKIP_DIRS)
        for name in sorted(files):
            if name.endswith(SKIP_SUFFIXES):
                continue
            full = os.path.join(root, name)
            arc = os.path.relpath(full, lib_dir).replace(os.sep, "/")
            members.append((full, arc))

    # The interpreter linked into libsigrokdecode is built without zlib, and
    # zipimport cannot read a deflated entry without it: the entries are
    # stored as they are. The archive then compresses inside the package,
    # where the compressor is the packager's own.
    #
    # A fixed timestamp keeps the archive identical between builds.
    stamp = (2026, 1, 1, 0, 0, 0)
    patched = []
    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_STORED) as archive:
        for full, arc in members:
            with open(full, "rb") as source:
                data = source.read()
            fixed = patch_stdlib(data, arc)
            if fixed is not data:
                patched.append(arc)
            info = zipfile.ZipInfo(arc, date_time=stamp)
            info.compress_type = zipfile.ZIP_STORED
            info.external_attr = 0o644 << 16
            archive.writestr(info, fixed)

    return len(members), os.path.getsize(out_path), patched


def copy_decoders(source_dir, target_dir):
    if not os.path.isdir(source_dir):
        sys.exit("no decoders at %s" % source_dir)

    if os.path.isdir(target_dir):
        shutil.rmtree(target_dir)

    count = 0
    for root, dirs, files in os.walk(source_dir):
        dirs[:] = sorted(d for d in dirs if d != "__pycache__")
        relative = os.path.relpath(root, source_dir)
        target = target_dir if relative == "." else os.path.join(target_dir, relative)
        os.makedirs(target, exist_ok=True)
        for name in sorted(files):
            if name.endswith(SKIP_SUFFIXES):
                continue
            shutil.copy2(os.path.join(root, name), os.path.join(target, name))
            count += 1

    return count


def decoder_fingerprint(source_dir):
    """A short digest of what the decoders are made of.

    An update replaces the decoder scripts and nothing else, and the standard
    library beside them keeps its size, so a size is not a version. This walks
    the same files copy_decoders() copies, in the same order, and hashes their
    paths and contents; the app compares the digest it unpacked against the one
    the package now carries to decide whether the scripts have to be unpacked
    again. Directories are included so that one emptied by an update still
    counts as a change.
    """
    digest = hashlib.sha256()

    for root, dirs, files in os.walk(source_dir):
        dirs[:] = sorted(d for d in dirs if d != "__pycache__")
        relative = os.path.relpath(root, source_dir)

        if relative != ".":
            digest.update(("d:" + relative.replace(os.sep, "/") + "\n")
                .encode("utf-8"))

        for name in sorted(files):
            if name.endswith(SKIP_SUFFIXES):
                continue

            path = os.path.join(root, name)
            digest.update(("f:" + os.path.relpath(path, source_dir)
                .replace(os.sep, "/") + "\n").encode("utf-8"))

            with open(path, "rb") as handle:
                for block in iter(lambda: handle.read(1 << 16), b""):
                    digest.update(block)

    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--lib", required=True, help="Python Lib directory")
    parser.add_argument("--decoders", required=True, help="libsigrokdecode decoders")
    parser.add_argument("--out", required=True, help="where to put the runtime")
    args = parser.parse_args()

    os.makedirs(args.out, exist_ok=True)

    files, size, patched = build_zip(args.lib, os.path.join(args.out, "python313.zip"))
    decoders = copy_decoders(args.decoders, os.path.join(args.out, "decoders"))

    fingerprint = decoder_fingerprint(args.decoders)
    with open(os.path.join(args.out, "decoders.id"), "w", encoding="utf-8",
              newline="\n") as handle:
        handle.write(fingerprint + "\n")

    print("python313.zip: %d files, %.1f MB" % (files, size / 1048576.0))
    print("decoders:      %d files, fingerprint %s" % (decoders, fingerprint[:16]))
    if patched:
        print("patched:       %s" % ", ".join(patched))


if __name__ == "__main__":
    main()
