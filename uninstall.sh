#!/usr/bin/env bash
# swayminimal uninstaller: undoes install.sh and puts back what it moved aside (your earlier sway, kitty and
# helix configs), so ./install.sh can be tried again from scratch.
#
#   ./uninstall.sh            # asks once, then removes everything swayminimal put on the system
#
# Run it as your normal user (it asks for sudo). Reboot afterwards.
#   --packages    also remove the packages install.sh installed (only those: nothing that was there before;
#                 your package tool lists them and asks)
#   --purge       also delete this repo folder (settings.json included)
#   -y, --yes     don't ask
set -euo pipefail

DIR="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
LINK="$HOME/.local/share/swayminimal"
SWAY="$HOME/.config/sway"
KITTY="$HOME/.config/kitty/kitty.conf"
STATE="${XDG_STATE_HOME:-$HOME/.local/state}/swayminimal"
PACKAGES=0 PURGE=0 YES=0

for a in "$@"; do
  case $a in
    --packages) PACKAGES=1 ;;
    --purge) PURGE=1 ;;
    -y|--yes) YES=1 ;;
    -h|--help) sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown option: $a (see --help)"; exit 2 ;;
  esac
done

c_b=$'\e[1;34m' c_y=$'\e[1;33m' c_r=$'\e[1;31m' c_0=$'\e[0m'
step() { printf '\n%s==>%s %s\n' "$c_b" "$c_0" "$*"; }
warn() { printf '%s warning:%s %s\n' "$c_y" "$c_0" "$*"; }
die()  { printf '%s error:%s %s\n' "$c_r" "$c_0" "$*" >&2; exit 1; }
rmv()  { [[ -e $1 || -L $1 ]] || return 0; rm -rf -- "$1"; echo "  removed $1"; }
newest() { ls -1d "$@" 2>/dev/null | sort | tail -n1; }   # names end in a sortable date

[[ $EUID != 0 ]] || die "run as your normal user, not root (it uses sudo where needed)"
SWAYMINIMAL_DIR=$DIR
. "$DIR/scripts/distro.sh"

# ------------------------------------------------------------------ confirm
prev=$(sed -n 's/^backup=//p' "$SWAY/.swayminimal" 2>/dev/null || true)
EXTRA=""
(( PACKAGES )) && EXTRA+="  - the packages install.sh installed ($(wc -l < "$STATE/installed-packages" 2>/dev/null || echo 0))"$'\n'
(( PURGE )) && EXTRA+="  - the repo itself: $DIR"$'\n'
cat <<EOF
This removes swayminimal from this system:
  - the login screen (greetd) and the tty1 autostart in ~/.bash_profile
  - $SWAY $( [[ -n $prev && -d $prev ]] && echo "(your earlier config $prev is put back)" || echo "(sway falls back to its own default config)")
  - kitty.conf and the helix config links (earlier ones put back), the fonts, GTK and Qt theme files,
    the Firefox file-dialog tweak
  - the lock screen's PAM file, the hotspot helper and its polkit rule
  - $LINK, ~/.local/bin/swayminimal*, caches, state, $DIR/.generated and settings.json
${EXTRA}Kept: $( ((PACKAGES)) || echo "system packages, ")enabled services (NetworkManager, bluetooth, ...).
EOF
if (( ! YES )); then read -rp "Continue? [y/N] " r; [[ ${r,,} == y* ]] || { echo "nothing changed"; exit 0; }; fi

step "Asking for sudo"
sudo -v || die "sudo failed"

# ------------------------------------------------------------------ stop the running shell
step "Stopping swayminimal"
[[ -x $DIR/bin/swayminimal ]] && "$DIR/bin/swayminimal" stop 2>/dev/null || true
pkill -f "$DIR/(\.generated|helpers|scripts|bin)/" 2>/dev/null || true   # helpers still running from the repo

# ------------------------------------------------------------------ login
step "Login: back to the plain TTY login on tty1"
sudo "$DIR/bin/swayminimal-greeter" uninstall
f="$HOME/.bash_profile"
if grep -qs '^# swayminimal autostart' "$f"; then
  sed -i '/^# swayminimal autostart/,/^fi$/d' "$f"
  echo "  removed the tty1 autostart from $f"
fi

# ------------------------------------------------------------------ sway config
step "sway config"
if [[ -d $SWAY && ! -f $SWAY/.swayminimal ]]; then
  warn "$SWAY was not installed by swayminimal (no .swayminimal marker): left alone."
  warn "if it includes swayminimal's keybinds or runs 'swayminimal start', remove those lines yourself"
else
  rmv "$SWAY"
  if [[ -n $prev && -d $prev ]]; then mv "$prev" "$SWAY"; echo "  restored $prev -> $SWAY"
  else echo "  sway uses its default config (/etc/sway/config) from now on"; fi
fi

# ------------------------------------------------------------------ kitty, helix
step "kitty and helix configs"
if [[ -f $KITTY ]] && grep -q '^include .*swayminimal/kitty/defaults.conf' "$KITTY"; then
  rmv "$KITTY"
  kbak=$(newest "$KITTY".pre-swayminimal-*)
  if [[ -n $kbak ]]; then mv "$kbak" "$KITTY"; echo "  restored $kbak"; fi
  rmdir "${KITTY%/*}" 2>/dev/null || true
  pgrep -x kitty >/dev/null && pkill -USR1 -x kitty || true
else
  echo "  kitty.conf is not swayminimal's, left alone"
fi
for f in config.toml ignore; do
  t="$HOME/.config/helix/$f"
  [[ -L $t && $(readlink "$t") == "$LINK"/* ]] || continue
  rmv "$t"
  hbak=$(newest "$t".pre-swayminimal-*)
  if [[ -n $hbak ]]; then mv "$hbak" "$t"; echo "  restored $hbak"; fi
done
rmdir "$HOME/.config/helix" 2>/dev/null || true

# ------------------------------------------------------------------ fonts, GTK, Qt, Firefox
step "Font and theme files"
rmv "$HOME/.config/fontconfig/conf.d/50-swayminimal.conf"
rmdir "$HOME/.config/fontconfig/conf.d" "$HOME/.config/fontconfig" 2>/dev/null || true
rmv "$HOME/.local/share/fonts/swayminimal"
rmdir "$HOME/.local/share/fonts" 2>/dev/null || true
fc-cache -f >/dev/null 2>&1 || true
# GTK settings.ini: drop the keys install.sh / Settings write; the file goes when nothing else is left
for v in 3.0 4.0; do
  ini="$HOME/.config/gtk-$v/settings.ini"
  [[ -f $ini ]] || continue
  sed -i -E '/^(gtk-application-prefer-dark-theme|gtk-icon-theme-name|gtk-cursor-theme-name|gtk-theme-name|gtk-font-name)=/d' "$ini"
  if ! grep -qvE '^\s*(\[Settings\])?\s*$' "$ini"; then rmv "$ini"; rmdir "${ini%/*}" 2>/dev/null || true
  else echo "  cleaned $ini (kept your other settings)"; fi
done
if command -v gsettings >/dev/null; then
  for k in color-scheme gtk-theme icon-theme cursor-theme font-name document-font-name monospace-font-name; do
    gsettings reset org.gnome.desktop.interface "$k" 2>/dev/null || true
  done
  echo "  reset the GNOME interface theme and fonts (gsettings)"
fi
rmv "$HOME/.config/qt6ct"
for d in "$HOME"/.mozilla/firefox/*.default* "$HOME"/.config/mozilla/firefox/*.default*; do
  [[ -f $d/user.js ]] || continue
  sed -i '/widget.use-xdg-desktop-portal.file-picker/d' "$d/user.js"
  [[ -s $d/user.js ]] || rm -f "$d/user.js"
done
for pol in /etc/firefox/policies/policies.json /etc/firefox-esr/policies/policies.json; do
  if [[ -f $pol ]] && [[ $(tr -d ' \n' <"$pol") == '{"policies":{"Preferences":{"widget.use-xdg-desktop-portal.file-picker":{"Value":1,"Status":"default"}}}}' ]]; then
    sudo rm -f "$pol"; sudo rmdir "${pol%/*}" "${pol%/policies/*}" 2>/dev/null || true; echo "  removed $pol"
  fi
done

# ------------------------------------------------------------------ system files
step "Lock screen PAM file, hotspot helper"
sudo rm -rf /etc/pam.d/swayminimal-lock /usr/local/lib/swayminimal /etc/polkit-1/rules.d/50-swayminimal-hotspot.rules
echo "  removed /etc/pam.d/swayminimal-lock, /usr/local/lib/swayminimal and its polkit rule"

# ------------------------------------------------------------------ packages (opt-in; before the state goes)
if (( PACKAGES )); then
  step "Removing the packages install.sh installed"
  rm_pk=()
  mapfile -t pk < <(sort -u "$STATE/installed-packages" 2>/dev/null)
  if (( ${#pk[@]} )); then
    gone=" $(not_installed "${pk[@]}" | tr '\n' ' ') "
    for p in "${pk[@]}"; do [[ $gone == *" $p "* ]] || rm_pk+=("$p"); done
  fi
  if (( ${#rm_pk[@]} )); then
    sudo "${PKG_REMOVE[@]}" "${rm_pk[@]}" \
      || { PACKAGES=0; warn "${PKG_REMOVE[0]} did not remove them (see above): $STATE/installed-packages is kept"; }
  else
    echo "  none (install.sh installed nothing, or they are gone already)"
  fi
fi

# ------------------------------------------------------------------ links, caches, state
step "Commands, caches and state"
for b in "$HOME"/.local/bin/swayminimal*; do
  [[ -L $b && $(readlink "$b") == "$LINK"/* ]] && rmv "$b"
done
[[ -L $LINK ]] && rmv "$LINK"
rmv "$HOME/.cache/swayminimal"
if (( PACKAGES )) || [[ ! -s $STATE/installed-packages ]]; then rmv "$STATE"
else echo "  kept $STATE/installed-packages (./uninstall.sh --packages removes those later)"; fi
rmv "${XDG_RUNTIME_DIR:-/tmp}/swayminimal"
rmv "$DIR/.generated"
rmv "$DIR/settings.json"

# ------------------------------------------------------------------ repo (opt-in, last)
if (( PURGE )); then
  step "Deleting the repo"
  cd "$HOME"
  rm -rf -- "$DIR"; echo "  removed $DIR"
fi

step "Done"
cat <<EOF
  swayminimal is removed. Reboot:   sudo reboot
  tty1 is the plain TTY login now: log in, then run  sway  (with your restored or the default config).
$( ((PURGE)) && echo "  To install again: git clone <repo> && cd swayminimal && ./install.sh" || echo "  To install again: cd $DIR && ./install.sh")
EOF
exit 0
