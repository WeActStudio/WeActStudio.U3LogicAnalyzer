"""Writes the pkg-config wrapper used by the cross builds.

The wrapper pins the search path to one ABI's prefix. Written from a real
script file because the backslashes do not survive heredoc plus sed.
"""
import io
import sys

deps = sys.argv[1]
out = sys.argv[2]

win = deps.replace("/j", "J:").replace("/", "\\")

content = (
    "@echo off\r\n"
    "set PKG_CONFIG_LIBDIR=" + win + "\\lib\\pkgconfig\r\n"
    "set PKG_CONFIG_PATH=\r\n"
    '"D:\\msys64\\mingw64\\bin\\pkg-config.exe" %*\r\n'
)

with io.open(out, "w", encoding="utf-8", newline="") as f:
    f.write(content)
