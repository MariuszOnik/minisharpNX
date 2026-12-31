#!/bin/sh
# Adds the arm64 curl and zlib headers to /opt/rgds-sysroot for MiniSharpNX (run as root in WSL, after wsl_arm64_sysroot.sh).
# Only unpacked, never installed. The program is linked against the console's own libcurl (tools/console-libs).
set -e
cd /opt/rgds-debs
apt-get download -qq libcurl4-openssl-dev:arm64 zlib1g-dev:arm64 zlib1g:arm64
for f in libcurl4-openssl-dev_*.deb zlib1g-dev_*.deb zlib1g_*.deb; do dpkg-deb -x "$f" /opt/rgds-sysroot; done
ls /opt/rgds-sysroot/usr/include/aarch64-linux-gnu/curl/curl.h /opt/rgds-sysroot/usr/include/zlib.h
