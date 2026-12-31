#!/bin/sh
# MiniSharp Studio started from its own tile in the BananaOS menu ([minisharp] in /data/banana/systems.conf).
# Both panels as one 1024x1536 window, drawn by the GPU straight onto them (BananaOS SDL2 patch 0002: offscreen +
# stack + an OpenGL ES renderer): the code on top, the buttons and the keyboard on the bottom (touch) screen.
# The offscreen window never gets the input focus: without ALLOW_BACKGROUND_EVENTS SDL drops the pad's events.
# One screen (kmsdrm, the bottom panel): tile-jeden-ekran.sh.
D=/data/dev
mkdir -p "$D/logs" "$D/msnx-home"
exec > "$D/logs/msnx-tile.log" 2>&1
export HOME=$D/home XDG_RUNTIME_DIR=/run
export TZ="CET-1CEST,M3.5.0,M10.5.0/3"   # Polish time for the clock (the console keeps UTC)
export SDL_VIDEODRIVER=offscreen SDL_BANANA_PANELS=stack SDL_BANANA_TOP=DSI-2 SDL_RENDER_DRIVER=opengles2
export SDL_TOUCH_MOUSE_EVENTS=1 SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1
export MS_STUDIO_KONSOLA=1 MS_STUDIO_SIZE=1024x1536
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
