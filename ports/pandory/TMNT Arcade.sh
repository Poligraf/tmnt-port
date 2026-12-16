#!/bin/sh
# TMNT Arcade for the Pandory DX: the arcade game in the folder tmnt beside this script, with the device's own SDL2
# 2.0.7; what it says goes to tmnt/tmnt.log. Put MAME's tmnt.zip in the folder tmnt before the first start
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/tmnt" || exit 1
chmod +x "./TMNT Arcade" 2>/dev/null
# The picture's size: 1 (the board's 320 x 224) by default, which costs the least; 2, 3 ... bigger, 0 the whole screen
# export TMNT_SCALE=2
# The device's buttons, if SDL does not know them as a game controller: the tmnt.log's lines "Joystick ..." give the
# GUID (SDL_GameControllerDB's format: GUID,name,a:b0,b:b1,... see ports/pandory/README.md), then
# export SDL_GAMECONTROLLERCONFIG="<GUID>,<name>,a:b0,b:b1,x:b3,y:b2,back:b6,start:b7,dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,platform:Linux,"
# Speed: the CPU at its fastest where the system lets this script (root's) say so, and the game's own timing of a
# frame in tmnt.log (a line every 2 seconds: fps, and ms a frame of the game, video, sound, mix and picture); take
# the TMNT_PROFILE line out when it is not wanted
for governor in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
	echo performance > "$governor" 2>/dev/null
done
export TMNT_PROFILE=1
# export TMNT_FRAMESKIP=0  # no skipping of pictures when late
"./TMNT Arcade" > tmnt.log 2>&1
sync
