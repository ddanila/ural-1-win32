#!/bin/bash
# Keep every settings file in an isolated application directory.
set -eu
dir=$(mktemp -d build/layout.XXXXXX)
cp build/URAL1.EXE "$dir/"
ini=$dir/URAL1.INI
start() {
    wine32 explorer /desktop=Layout,1024x768 "$dir/URAL1.EXE" &
    pid=$!
    timeout 20 xdotool search --onlyvisible --sync --name '^Ural-1$' >/dev/null
    xdotool mousemove 0 0
    sleep .5
}
finish() {
    xdotool key alt+f x
    wait "$pid"
}
start
xdotool key ctrl+Tab ctrl+Tab ctrl+shift+Tab Escape 1 Right Down
sleep .5
finish
grep -q '^Zoom=100' "$ini"
grep -Eq '^Left=[1-9]' "$ini"
grep -Eq '^Top=[1-9]' "$ini"
cp "$ini" "$dir/saved"
start
finish
cmp "$ini" "$dir/saved"
printf '[View]\nConsole=5000,8000,740,520,0\nZoom=oops\nStatus=5\nTop=-1\n' >"$ini"
start
finish
grep -q '^Zoom=0' "$ini"
grep -q '^Status=1' "$ini"
grep -Eq '^Console=[0-9]{1,3},[0-9]{1,3},740,520,0' "$ini"
start
xdotool key 1 alt+v r
sleep .4
finish
grep -q '^Zoom=0' "$ini"
grep -Eq '^Console=.*,1' "$ini"
# Reopen every floating window repeatedly, checking keyboard focus after help.
start
for cycle in 1 2 3; do
    xdotool key --delay 100 ctrl+d alt+t Escape alt+v t Escape ctrl+p Escape
    xdotool key --delay 100 alt+p l 67 Escape
    xdotool type square
    xdotool key alt+l
    timeout 6 xdotool search --onlyvisible --sync --name '^Listing - transliterated' >/dev/null
    xdotool key --delay 100 Escape Escape
done
finish
grep -q '^DebuggerTab=1' "$ini"
for view in Library Listing Printer Drives Debugger; do grep -q "^$view=" "$ini"; done
# Start with an explicit opt-in and one valid recent punched tape.
printf '[View]\nRemember=1\nRecent0=0Z:%s\n' "$(realpath decks/guide-add.upt | tr / '\\')" >"$ini"
start
xdotool key --delay 100 alt+f r 1 alt+v b alt+v n alt+m c
sleep .4
import -window root build/preferences.png
finish
grep -q '^Toolbar=1' "$ini"
grep -q '^Animations=0' "$ini"
grep -q '^Confirm=1' "$ini"
grep -q '^Recent0=0Z:' "$ini"
start
xdotool key --delay 100 alt+f r c alt+v r
finish
if grep -q '^Recent0=' "$ini"; then exit 1; fi
grep -q '^Remember=1' "$ini"
grep -q '^Toolbar=0' "$ini"
# The settings destination cannot be opened as a file, even as root.
mv "$ini" "$dir/reset"
mkdir "$ini"
start
xdotool key 1 Right 0
finish
test -d "$ini"
echo 'Layout round trip, bounds, invalid settings, reset and unavailable INI passed'
