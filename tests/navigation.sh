#!/bin/bash
# Real accelerators and common dialogs in an isolated application directory.
set -eu
dir=$(mktemp -d build/navigation.XXXXXX)
cp build/URAL1.EXE "$dir/"
wine32 explorer /desktop=Navigation,1024x768 "$dir/URAL1.EXE" &
pid=$!
trap 'import -window root build/navigation-failure.png || true; kill "$pid" 2>/dev/null || true' EXIT
visible() {
    timeout 12 xdotool search --onlyvisible --sync --name "$1" >/dev/null
}
key() {
    xdotool key --delay 90 "$@"
}
visible '^Ural-1$'
key ctrl+shift+s
visible '^Save As'
path="Z:$(realpath "$dir" | tr / '\\')\try.u1s"
key ctrl+a
xdotool type "$path"
key Return
visible '^Ural-1 - try.u1s$'
test -s "$dir/try.u1s"
key ctrl+k 2 2 1 3 4 5 Return 73
visible '^Ural-1 - try.u1s \*$'
key ctrl+shift+s
visible '^Ural-1 - try.u1s$'
cp "$dir/try.u1s" "$dir/saved"
key 73 alt+f x
visible '^Save session$'
key Escape
visible '^Ural-1 - try.u1s \*$'
key ctrl+shift+o
visible '^Open$'
xdotool type "$path"
key Return
visible '^Open session$'
key y
visible '^Save session$'
key n
visible '^Ural-1 - try.u1s$'
cmp "$dir/saved" "$dir/try.u1s"
key alt+p l
visible '^Software library'
key ctrl+f
xdotool type 'squ are'
visible '^Software library - 7 entries, 1 runnable'
key alt+l
visible '^Listing - transliterated'
key ctrl+g
visible '^Go to source line'
key ctrl+a 2 5 0 Return ctrl+f
visible '^Find in listing'
key 0 0 0 Return 69 shift+69 Escape Escape ctrl+d ctrl+f
visible '^Find in drum'
key 0 0 0 0 0 0 Return shift+76 e
visible '^Ural-1 - try.u1s \*$'
key shift+76 e
visible '^Ural-1 - try.u1s$'
key alt+t ctrl+f
visible '^Find in trace'
key Escape Escape
# A newer file and an incomplete v1 file must both leave this session in place.
printf 'U1S\0\2\0\0\0' >"$dir/new.u1s"
printf 'U1S\0\1\0\0\0' >"$dir/bad.u1s"
for name in new bad; do
    key ctrl+shift+o
    visible '^Open$'
    xdotool type "Z:$(realpath "$dir" | tr / '\\')\\$name.u1s"
    key Return
    visible '^Open session$'
    key Return
    visible '^Ural-1 - try.u1s$'
done
key alt+m u alt+m f shift+71
sleep .8
key ctrl+p
visible '^Printer - 2 lines'
key alt+F4
key alt+f x
visible '^Save session$'
key n
visible '^Printer output$'
key Escape
visible '^Ural-1 - try.u1s \*$'
key ctrl+shift+s
visible '^Ural-1 - try.u1s$'
key alt+f x
wait "$pid"
grep -q '^WarnPaper=1' "$dir/URAL1.INI"
trap - EXIT
echo 'Session save, cancel, reopen, library, listing and debugger navigation passed'
