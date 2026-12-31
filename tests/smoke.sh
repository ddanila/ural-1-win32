#!/bin/bash
set -eu
export WINEPREFIX="$PWD/build/smoke-wine" WINEARCH=win32 WINEDEBUG=-all
if [[ $# == 0 ]]; then
    rm -f build/resources.txt
    timeout 90 xvfb-run -a wine32 build/stress.exe
    grep -Fx "32 cycles, 0 outstanding, 0 errors" build/resources.txt
    for res in 1024x768 1920x1080; do
        timeout 100 xvfb-run -a -s "-screen 0 ${res}x24" bash "$0" "$res"
    done
    exit
fi
res=$1
wine32 explorer "/desktop=Ural,$res" build/URAL1.EXE &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
timeout 65 xdotool search --onlyvisible --sync --name '^Ural-1$' >/dev/null
shot() {
    sleep .5
    import -window root "build/$res-$1.png"
}
xdotool mousemove 0 0
shot off
xdotool key d
shot demo
xdotool key 1 plus plus
shot zoom
xdotool key Right Right Down Down
shot pan
xdotool key minus 0 d
shot fit
xdotool key alt+h a
shot about
xdotool key Escape
sleep .3
# Restore, drag the lower right corner and maximize again.
xdotool mousemove 250 15 click --repeat 2 --delay 80 1
shot restored
xdotool mousemove 1022 722 mousedown 1
for n in {1..10}; do xdotool mousemove $((1022-n*28)) $((722-n*20)); sleep .05; done
xdotool mouseup 1 mousemove 0 0
shot resized
xdotool mousemove 250 15 click --repeat 2 --delay 80 1 mousemove 0 0
shot maximize
xdotool key alt+f x
wait "$pid"
trap - EXIT
python3 tests/screens.py "$res"
