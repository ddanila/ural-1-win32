#!/bin/bash
set -eu
export WINEPREFIX="$PWD/build/smoke-wine" WINEARCH=win32 WINEDEBUG=-all
if [[ $# == 0 ]]; then
    rm -f build/resources.txt
    build/reference build/host.bin
    timeout 100 xvfb-run -a -s '-screen 0 1024x768x24' bash -ec '
        wine32 build/compare.exe build/wat.bin
        cmp build/host.bin build/wat.bin
        wine32 build/operator.exe
        wine32 build/effects.exe
        wine32 build/jobs.exe
        wine32 build/inspect.exe
        wine32 build/stress.exe
    '
    grep -Fx "32 cycles, 0 outstanding, 0 errors" build/resources.txt
    python3 tests/fixtures.py
    for res in 1024x768 640x480 800x600 1280x960 1920x1080; do
        timeout 100 xvfb-run -a -s "-screen 0 ${res}x24" bash "$0" "$res"
    done
    timeout 90 xvfb-run -a -s "-screen 0 1024x768x24" bash tests/navigation.sh
    timeout 90 xvfb-run -a -s "-screen 0 1024x768x24" bash tests/preferences.sh
    exit
fi
res=$1
dir=$(mktemp -d build/smoke.XXXXXX)
cp build/URAL1.EXE "$dir/"
wine32 explorer "/desktop=Ural,$res" "$dir/URAL1.EXE" &
pid=$!
trap 'import -window root "build/$res-failure.png" || true; kill "$pid" 2>/dev/null || true' EXIT
timeout 65 xdotool search --onlyvisible --sync --name '^Ural-1$' >/dev/null
shot() {
    sleep .5
    import -window root "build/$res-$1.png"
}
xdotool mousemove 0 0
context_help() {
    if [[ $res == 1024x768 ]]; then
        xdotool key 67
        shot "$1-help"
        xdotool key Escape
        sleep .25
    fi
}
shot ready
xdotool key 67
shot help
xdotool key Escape
sleep .2
xdotool key 1 plus plus
shot zoom
xdotool key Right Right Down Down
shot pan
xdotool key minus 0
shot fit
xdotool key alt+h a
shot about
xdotool key Escape
sleep .3
width=${res%x*}
if ((width >= 1024)); then
    # Restore, drag the lower right corner and maximize again.
    xdotool mousemove 250 15 click --repeat 2 --delay 80 1
    shot restored
    xdotool mousemove 1022 722 mousedown 1
    for n in {1..10}; do xdotool mousemove $((1022-n*28)) $((722-n*20)); sleep .05; done
    xdotool mouseup 1 mousemove 0 0
    shot resized
    xdotool mousemove 250 15 click --repeat 2 --delay 80 1 mousemove 0 0
    shot maximize
else
    # On a compact desktop the restored window extends past the screen.
    xdotool mousemove 250 15 click --repeat 2 --delay 80 1
    sleep .3
    xdotool mousemove 250 15 click --repeat 2 --delay 80 1 mousemove 0 0
    shot maximize
fi
xdotool key alt+m f alt+m i
timeout 15 xdotool search --onlyvisible --sync --name '^Printer - 2 lines' >/dev/null
shot division
xdotool mousemove $((width-200)) 68 click 1
context_help printer
xdotool key alt+F4
sleep .3
xdotool key alt+p 2 alt+m i
sleep .7
# F7 on the test X server.
xdotool key --delay 100 73 73 73 73 73
xdotool key ctrl+p
timeout 10 xdotool search --onlyvisible --sync --name '^Printer - 3 lines' >/dev/null
shot addition
xdotool key alt+F4
sleep .3
xdotool key alt+v t
timeout 10 xdotool search --onlyvisible --sync --name '^Tape drives$' >/dev/null
xdotool key alt+b
shot drives
context_help drives
xdotool key Escape
sleep .2
wait_for() {
    timeout 12 xdotool search --onlyvisible --sync --name "$1" >/dev/null
}
xdotool key alt+p l
wait_for '^Software library - 105 entries, 16 runnable'
shot library
context_help library
xdotool type square
xdotool key alt+l
wait_for '^Listing - transliterated'
shot listing
context_help listing
xdotool key alt+n
shot next
xdotool key --delay 120 Escape Escape alt+p l
wait_for '^Software library'
xdotool type era-demo
xdotool key Return
wait_for '^Ural-1 - Verified - era-demo'
shot translator
xdotool key alt+p c
wait_for '^Ural-1( \*)?$'
xdotool key alt+p t 1
wait_for '^Ural-1 - Ready - Guide 1'
xdotool key alt+m f alt+m i
sleep .7
shot guide
context_help guide
xdotool key --delay 100 73 73 73 73 73
wait_for '^Ural-1 - Verified - Guide 1'
xdotool key alt+p c
wait_for '^Ural-1( \*)?$'
xdotool key alt+p l
wait_for '^Software library'
xdotool type era-demo
xdotool key alt+d
wait_for '^Ural-1 Debugger'
xdotool type 0020
xdotool key alt+e 71
sleep .6
shot debugger
xdotool key alt+l
wait_for '^Listing - PC 0020'
xdotool key 73
wait_for '^Listing - PC 0021'
shot mapped
xdotool key Escape
sleep .25
xdotool key ctrl+d alt+t
shot trace
context_help trace
xdotool key alt+b
shot rules
xdotool key --delay 100 Escape 71
wait_for '^Ural-1 - Verified - era-demo'
xdotool key alt+p c
wait_for '^Ural-1( \*)?$'
xdotool key alt+f x
wait "$pid"
trap - EXIT
python3 tests/screens.py "$res"
