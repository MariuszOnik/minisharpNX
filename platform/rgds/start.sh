#!/bin/sh
# MiniSharpNX Studio (the C#-like language with its editor, from D:\Programowanie\minisharpNx) on BananaOS.
# Programs live in /data/dev/msnx-home, outside the app folder, because rgds deploy replaces the app folder.
HOME_DIR=/data/dev/msnx-home
mkdir -p "$HOME_DIR"
cd "$(dirname "$0")" || exit 1
chmod +x ./studio
echo READY
./studio "$HOME_DIR"
rc=$?
echo "studio exit code $rc"
exit $rc
