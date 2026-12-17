#!/usr/bin/env bash
# Screenshots to ~/Pictures/Screenshots, also copied to the clipboard, with a notification showing the file.
#   region    drag a rectangle                    window    click a window
#   output    click a monitor                     active    the focused monitor, at once
#   annotate  drag a rectangle, then draw on it in satty (it saves and copies from its toolbar)
# Window and monitor names come from the panels program (helpers/panels/wm.c, sway IPC): no jq needed.
DIR=$(dirname "$(readlink -f "$0")")/..
PANELS=$DIR/.generated/bin/panels
dest=$HOME/Pictures/Screenshots
mkdir -p "$dest"
out=$dest/Screenshot-$(date '+%Y%m%d-%H%M%S').png

case ${1:-region} in
  region)   geo=$(slurp -d) || exit 0 ;;
  window)   geo=$("$PANELS" --rects | slurp -r) || exit 0 ;;
  output)   geo=$(slurp -o -r) || exit 0 ;;
  active)   o=$("$PANELS" --output) || exit 1 ;;
  annotate) geo=$(slurp -d) || exit 0
            grim -g "$geo" - | exec satty --filename - --output-filename "$out" ;;
  *) echo "usage: screenshot.sh region|window|output|active|annotate" >&2; exit 2 ;;
esac

if [[ ${o:-} ]]; then grim -o "$o" "$out"; else grim -g "$geo" "$out"; fi || exit 1
wl-copy --type image/png < "$out"
busctl --user call org.freedesktop.Notifications /org/freedesktop/Notifications org.freedesktop.Notifications \
  Notify susssasa{sv}i swayminimal 0 "$out" "Screenshot saved" "Saved in ${out/#$HOME/\~} and copied to the clipboard." \
  0 0 3000 >/dev/null 2>&1
