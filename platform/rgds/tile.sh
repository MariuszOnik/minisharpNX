#!/bin/sh
# MiniSharp Studio started from its own tile in the BananaOS menu ([minisharp] in /data/banana/systems.conf).
# The same settings as msnx-dev/rgds.json: the GPU (kmsdrm) on the bottom, touch screen, 1024x768.
D=/data/dev
mkdir -p "$D/logs" "$D/msnx-home"
exec > "$D/logs/msnx-tile.log" 2>&1
export HOME=$D/home XDG_RUNTIME_DIR=/run
export SDL_VIDEODRIVER=kmsdrm SDL_VIDEO_DISPLAY_PRIORITY=DSI-1 SDL_TOUCH_MOUSE_EVENTS=1
export MS_STUDIO_KONSOLA=1 MS_STUDIO_SIZE=1024x768
export SDL_GAMECONTROLLERCONFIG="190000004b4800000111000000010000,RetroGame Joypad,a:b1,b:b0,back:b8,guide:b10,dpdown:b14,dpleft:b15,dpright:b16,dpup:b13,leftshoulder:b4,leftstick:b11,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:b7,start:b9,x:b2,y:b3,platform:Linux,"
export MS_PAD_MAP="RetroGame Joypad,a:b1,b:b0,back:b8,guide:b10,dpdown:b14,dpleft:b15,dpright:b16,dpup:b13,leftshoulder:b4,leftstick:b11,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:b7,start:b9,x:b2,y:b3,platform:Linux,"
cd "$(dirname "$0")" || exit 1
chmod +x ./studio
"./studio" "$D/msnx-home" &
P=$!
trap 'kill -TERM $P 2>/dev/null' TERM INT HUP
wait $P; S=$?
while kill -0 $P 2>/dev/null; do wait $P; S=$?; done
echo "studio exit code $S"
sync
exit $S
