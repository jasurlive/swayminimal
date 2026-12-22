#!/usr/bin/env bash
# swayminimal installer: sway + the swayminimal desktop on Arch, Debian/Ubuntu, Fedora or openSUSE.
#
#   git clone <repo> ~/swayminimal && cd ~/swayminimal && ./install.sh
#
# Run it as your normal user (it asks for sudo). Safe to run again: it only adds what is missing.
# Packages come from your distribution's own repos (packages/<distro>.txt). Nothing already installed is
# upgraded: no full system upgrade is needed or done.
#   --tty-login    no login screen: plain TTY login on tty1 (sway starts from ~/.bash_profile)
#   --no-autostart with --tty-login: don't start sway at the TTY login (start it yourself: swayminimal-session)
#   --reset-sway   replace ~/.config/sway with swayminimal's defaults again (the old one is backed up)
#   --reset-kitty  replace ~/.config/kitty/kitty.conf with swayminimal's again (the old one is backed up)
#   --no-gpu       don't install GPU drivers
#   -y, --yes      don't ask questions
set -euo pipefail

DIR="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
LINK="$HOME/.local/share/swayminimal"   # stable path every config uses, wherever the repo was cloned
SWAY="$HOME/.config/sway"
STATE="${XDG_STATE_HOME:-$HOME/.local/state}/swayminimal"
AUTOSTART=1 TTYLOGIN=0 RESET_SWAY=0 RESET_KITTY=0 GPU=1 YES=0

for a in "$@"; do
  case $a in
    --no-autostart) AUTOSTART=0 ;;
    --tty-login) TTYLOGIN=1 ;;
    --reset-sway) RESET_SWAY=1 ;;
    --reset-kitty) RESET_KITTY=1 ;;
    --no-gpu) GPU=0 ;;
    -y|--yes) YES=1 ;;
    -h|--help) sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown option: $a (see --help)"; exit 2 ;;
  esac
done

c_b=$'\e[1;34m' c_y=$'\e[1;33m' c_r=$'\e[1;31m' c_0=$'\e[0m'
step() { printf '\n%s==>%s %s\n' "$c_b" "$c_0" "$*"; }
warn() { printf '%s warning:%s %s\n' "$c_y" "$c_0" "$*"; }
die()  { printf '%s error:%s %s\n' "$c_r" "$c_0" "$*" >&2; exit 1; }
ask()  { (( YES )) && return 0; local r; read -rp "$1 [Y/n] " r; [[ ${r,,} != n* ]]; }
stamp() { date +%Y%m%d-%H%M%S; }

SWAYMINIMAL_DIR=$DIR
. "$DIR/scripts/distro.sh"

# ------------------------------------------------------------------ checks
[[ $EUID != 0 ]] || die "run as your normal user, not root (it uses sudo where needed)"
if [[ -z $DISTRO ]]; then
  echo "swayminimal has package lists for Arch, Debian/Ubuntu, Fedora and openSUSE; this is $(. /etc/os-release; echo "${PRETTY_NAME:-unknown}")."
  echo "Install these from your distribution, then run ./install.sh again (it will stop here once more: link and"
  echo "configure by hand as described in GUIDE.md), or check them with: swayminimal status"
  echo
  echo "Programs (either name where two are given):"
  printf '  %s\n' "${NEED_BINS[@]//|/ or }"
  echo "Libraries with headers (pkg-config names):"
  printf '  %s\n' "${NEED_LIBS[@]}" "pam (security/pam_appl.h)"
  exit 1
fi
command -v sudo >/dev/null || die "sudo is missing: install it as root and add $USER to the wheel or sudo group"
step "Asking for sudo once (kept alive while installing)"
sudo -v || die "sudo failed: is $USER allowed to use sudo?"
while true; do sudo -n true; sleep 50; kill -0 "$$" 2>/dev/null || exit; done 2>/dev/null &
KEEPALIVE=$!
trap 'kill $KEEPALIVE 2>/dev/null' EXIT

# ------------------------------------------------------------------ packages
# Debian/Ubuntu: refresh the package index (installs nothing) so the names below can be found
[[ $DISTRO == debian ]] && { sudo apt-get update -qq || warn "apt-get update failed; trying with the index there is"; }

mapfile -t WANT < <(packages)
NVIDIA=0
if (( GPU )); then
  gpus=$(lspci -nn 2>/dev/null | grep -Ei 'vga|3d|display' || true)
  WANT+=($(packages gpu))
  grep -qi intel <<<"$gpus" && WANT+=($(packages intel))
  grep -qiE 'amd|ati|radeon' <<<"$gpus" && WANT+=($(packages amd))
  if grep -qi nvidia <<<"$gpus"; then
    NVIDIA=1
    WANT+=($(packages nvidia))
    # Arch: the DKMS driver builds against your kernel(s)
    [[ $DISTRO == arch ]] && for pb in /usr/lib/modules/*/pkgbase; do [[ -f $pb ]] && WANT+=("$(<"$pb")-headers"); done
  fi
fi

step "Checking packages (packages/$DISTRO.txt)"
mapfile -t NEED < <(not_installed "${WANT[@]}")
mapfile -t SKIP < <( (( ${#NEED[@]} )) && unavailable "${NEED[@]}")
if (( ${#SKIP[@]} )); then
  warn "not in your distribution's repos, skipped: ${SKIP[*]}"
  echo "  (what needs them won't work until you install them another way; swayminimal status lists what is missing)"
  mapfile -t NEED < <(printf '%s\n' "${NEED[@]}" | grep -vxF -f <(printf '%s\n' "${SKIP[@]}"))
fi
if (( ${#NEED[@]} )); then
  echo "  to install (${#NEED[@]}): ${NEED[*]}"
  PKG_TOOL=${PKG_INSTALL[0]}; [[ $PKG_TOOL == env ]] && PKG_TOOL=${PKG_INSTALL[2]}   # Debian: env DEBIAN_FRONTEND=... apt-get
  ask "  Install them with $PKG_TOOL?" || die "nothing installed. Run ./install.sh again when ready."
  log=$(mktemp) rc=0
  sudo "${PKG_INSTALL[@]}" "${NEED[@]}" 2>&1 | tee "$log" || rc=$?
  if (( rc )); then
    if [[ $DISTRO == arch ]] && grep -qE 'failed retrieving file|404' "$log"; then
      die "the mirrors no longer have the versions your package database lists: it is older than they are.
       Update the system yourself (sudo pacman -Syu), then run ./install.sh again."
    fi
    die "$PKG_TOOL failed (see above). Fix it and run ./install.sh again."
  fi
  rm -f "$log"
  # what this installer added, for ./uninstall.sh --packages (nothing that was there before)
  mkdir -p "$STATE"; printf '%s\n' "${NEED[@]}" >> "$STATE/installed-packages"
else
  echo "  everything is installed"
fi
if (( NVIDIA )); then
  case $DISTRO in
    arch) warn "NVIDIA: nvidia-open needs a GTX 16xx / RTX 20xx or newer. For older cards install the matching driver yourself." ;;
    *)    warn "NVIDIA: the proprietary driver is not in your distribution's main repos. Install it the way your distribution
       documents (Debian non-free, Ubuntu 'ubuntu-drivers install', Fedora RPM Fusion, openSUSE NVIDIA repo).
       swayminimal-session starts sway with --unsupported-gpu when it is loaded." ;;
  esac
fi
mapfile -t OPTIONAL < <(not_installed $(packages optional))
(( ${#OPTIONAL[@]} )) && echo "  optional, not installed (Settings offers them): ${OPTIONAL[*]}"

# ------------------------------------------------------------------ repo link + commands
step "Linking swayminimal to $LINK"
mkdir -p "$(dirname "$LINK")" "$HOME/.local/bin"
if [[ $(readlink -f "$LINK") != "$DIR" ]]; then
  [[ -e $LINK && ! -L $LINK ]] && die "$LINK exists and is not a link to this repo. Move it away and run again."
  ln -sfn "$DIR" "$LINK"
fi
for b in "$DIR"/bin/*; do ln -sfn "$LINK/bin/${b##*/}" "$HOME/.local/bin/${b##*/}"; done
chmod +x "$DIR"/bin/* "$DIR"/scripts/*.sh "$DIR"/scripts/hotspot-iface

step "Creating folders"
xdg-user-dirs-update 2>/dev/null || true
mkdir -p "$HOME/Pictures/Screenshots"

# ------------------------------------------------------------------ sway config
# ~/.config/sway/config and ./keybinds are yours (Settings edits keybinds); ./outputs is written by
# nwg-displays. A config that was there before is moved aside and comes back with ./uninstall.sh.
step "Installing the sway config to $SWAY"
install_sway() {
  mkdir -p "$SWAY"
  cp "$DIR/sway/config" "$DIR/sway/keybinds" "$SWAY/"
  printf 'installed from %s on %s\n%s\n' "$DIR" "$(date -I)" "${1:+backup=$1}" > "$SWAY/.swayminimal"
}
if [[ -f $SWAY/.swayminimal ]] && (( ! RESET_SWAY )); then
  for f in config keybinds; do [[ -f $SWAY/$f ]] || cp "$DIR/sway/$f" "$SWAY/"; done
  echo "  already installed, kept your edits (--reset-sway to start over)"
elif [[ -f $SWAY/.swayminimal ]]; then
  bak="$SWAY.swayminimal-$(stamp)"
  prev=$(sed -n 's/^backup=//p' "$SWAY/.swayminimal")
  cp -a "$SWAY" "$bak"
  install_sway "$prev"
  echo "  reset; your edited copy is saved in $bak"
elif [[ -d $SWAY && -n $(ls -A "$SWAY" 2>/dev/null) ]]; then
  bak="$SWAY.pre-swayminimal-$(stamp)"
  if ask "  $SWAY already has a config. Move it to $bak and use swayminimal's (./uninstall.sh restores it)?"; then
    mv "$SWAY" "$bak"; install_sway "$bak"; echo "  old config saved in $bak"
  else
    warn "kept your config. To use swayminimal from it, add its keybinds and start it at login:"
    echo "      include $LINK/sway/keybinds"
    echo "      exec $LINK/bin/swayminimal start"
  fi
else
  install_sway
fi
[[ -d $SWAY ]] && touch "$SWAY/outputs"   # the config includes it: an empty file until you arrange monitors

# ------------------------------------------------------------------ terminal (kitty)
step "Installing the kitty terminal config"
KITTY="$HOME/.config/kitty/kitty.conf"
mkdir -p "${KITTY%/*}"
if [[ -f $KITTY ]] && grep -q '^include .*swayminimal/kitty/defaults.conf' "$KITTY" && (( ! RESET_KITTY )); then
  echo "  already installed, defaults come from the repo, kept your edits (--reset-kitty to start over)"
elif [[ -s $KITTY ]]; then
  bak="$KITTY.pre-swayminimal-$(stamp)"
  if (( RESET_KITTY )) || ask "  $KITTY already exists. Move it to $bak and use swayminimal's?"; then
    mv "$KITTY" "$bak"; cp "$DIR/kitty/kitty.conf" "$KITTY"; echo "  old config saved in $bak"
  else
    warn "kept your kitty config. For swayminimal's defaults and colours add to its top:"
    echo "      include ~/.local/share/swayminimal/kitty/defaults.conf"
  fi
else
  cp "$DIR/kitty/kitty.conf" "$KITTY"
fi
pgrep -x kitty >/dev/null && pkill -USR1 -x kitty || true   # live-reload open terminals

# ------------------------------------------------------------------ helix
step "Linking the helix config"
mkdir -p "$HOME/.config/helix"
for f in config.toml ignore; do
  t="$HOME/.config/helix/$f"
  [[ $(readlink -f "$t") == "$DIR/helix/$f" ]] && continue
  [[ -e $t && ! -L $t ]] && { mv "$t" "$t.pre-swayminimal-$(stamp)"; echo "  old $f saved as $t.pre-swayminimal-*"; }
  ln -sfn "$LINK/helix/$f" "$t"
done

# ------------------------------------------------------------------ fonts: Noto Sans everywhere, bundled icon font
mkdir -p "$HOME/.config/fontconfig/conf.d" "$HOME/.local/share/fonts"
ln -sfn "$LINK/fontconfig/50-swayminimal.conf" "$HOME/.config/fontconfig/conf.d/50-swayminimal.conf"
ln -sfn "$LINK/fonts" "$HOME/.local/share/fonts/swayminimal"   # Symbols Nerd Font (bar and popup icons)
fc-cache -f >/dev/null 2>&1 || true

# ------------------------------------------------------------------ dark theme for GTK/Qt apps
mkdir -p "$HOME/.config/gtk-3.0" "$HOME/.config/gtk-4.0"
for v in 3.0 4.0; do
  f="$HOME/.config/gtk-$v/settings.ini"
  [[ -f $f ]] || printf '[Settings]\ngtk-application-prefer-dark-theme=1\ngtk-icon-theme-name=Papirus-Dark\ngtk-cursor-theme-name=Adwaita\n' > "$f"
done
# Firefox: its built-in GTK file dialog ignores the dark theme; use the portal's (xdg-desktop-portal-gtk) instead
for d in "$HOME"/.mozilla/firefox/*.default* "$HOME"/.config/mozilla/firefox/*.default*; do
  [[ -d $d ]] || continue
  grep -qs 'widget.use-xdg-desktop-portal.file-picker' "$d/user.js" ||
    echo 'user_pref("widget.use-xdg-desktop-portal.file-picker", 1);' >> "$d/user.js"
done
# profiles made later (first start after install) get it from a system policy, unless one already exists
# (Debian's firefox-esr reads its own folder)
for pol in /etc/firefox/policies/policies.json /etc/firefox-esr/policies/policies.json; do
  [[ $pol != */firefox-esr/* || -d /usr/lib/firefox-esr ]] || continue
  [[ -e $pol ]] || { sudo mkdir -p "${pol%/*}" && printf '%s\n' \
    '{ "policies": { "Preferences": { "widget.use-xdg-desktop-portal.file-picker": { "Value": 1, "Status": "default" } } } }' \
    | sudo tee "$pol" >/dev/null; } || warn "could not write $pol"
done
# Qt apps: dark palette through qt6ct (swayminimal-session sets QT_QPA_PLATFORMTHEME=qt6ct)
mkdir -p "$HOME/.config/qt6ct"
f="$HOME/.config/qt6ct/qt6ct.conf"
grep -qs '^\[Appearance\]' "$f" || { printf '[Appearance]\ncolor_scheme_path=/usr/share/qt6ct/colors/darker.conf\ncustom_palette=true\nicon_theme=Papirus-Dark\nstandard_dialogs=default\nstyle=Fusion\n\n'; cat "$f" 2>/dev/null; } > "$f.new" && mv "$f.new" "$f"

# ------------------------------------------------------------------ build + settings render
step "Building swayminimal and rendering its settings"
"$DIR/bin/swayminimal" build || die "building the C helpers failed: see \$XDG_RUNTIME_DIR/swayminimal/helpers-build.log"
"$DIR/bin/swayminimal-settings" --apply || warn "settings render failed; it is retried at every start"

# ------------------------------------------------------------------ system: services, lock screen, hotspot
step "Enabling services"
has_unit() { systemctl list-unit-files "$1" 2>/dev/null | grep -q "^$1"; }
# NetworkManager drives the Wi-Fi popup: hand networking over to it from the other managers on next boot
for s in systemd-networkd iwd dhcpcd netctl; do
  if systemctl is-enabled -q "$s" 2>/dev/null; then
    warn "$s is enabled; disabling it so NetworkManager manages the network after reboot"
    sudo systemctl disable "$s" 2>/dev/null || true
  fi
done
sudo systemctl enable NetworkManager.service
systemctl is-active -q NetworkManager || systemctl is-active -q systemd-networkd || systemctl is-active -q iwd \
  || systemctl is-active -q dhcpcd || sudo systemctl start NetworkManager.service || true
for s in bluetooth.service power-profiles-daemon.service tuned-ppd.service; do
  has_unit "$s" && sudo systemctl enable "$s" 2>/dev/null || true
done
systemctl --user enable pipewire.socket pipewire-pulse.socket wireplumber.service 2>/dev/null || true

# Bluetooth starts off: BlueZ powers adapters on at boot unless AutoEnable=false ([Policy] in main.conf).
# swayminimal also switches it off at every login (bin/swayminimal); the control center toggles it.
bt=/etc/bluetooth/main.conf
if [[ -f $bt ]]; then
  if grep -q '^[[:space:]]*AutoEnable[[:space:]]*=' "$bt"; then
    sudo sed -i 's/^[[:space:]]*AutoEnable[[:space:]]*=.*/AutoEnable=false/' "$bt"
  elif grep -q '^\[Policy\]' "$bt"; then
    sudo sed -i '/^\[Policy\]/a AutoEnable=false' "$bt"
  else
    printf '\n[Policy]\nAutoEnable=false\n' | sudo tee -a "$bt" >/dev/null
  fi
else
  printf '[Policy]\nAutoEnable=false\n' | sudo install -D -m 644 /dev/stdin "$bt"
fi

# lock screen password check (helpers/lock.c): the distribution's usual stack
printf '# swayminimal lock screen (helpers/lock.c), installed by install.sh\n%s\n' "$PAM_STACK" \
  | sudo install -D -m 644 /dev/stdin /etc/pam.d/swayminimal-lock

# Hotspot while staying on Wi-Fi: a root-owned copy of the interface helper, runnable by administrators
# (wheel or sudo group) without a password
sudo install -D -o root -g root -m 755 "$DIR/scripts/hotspot-iface" /usr/local/lib/swayminimal/hotspot-iface \
  && printf '%s\n' \
  '// swayminimal: Settings → Network → Hotspot runs the hotspot next to the Wi-Fi connection through this helper' \
  'polkit.addRule(function (action, subject) {' \
  '  if (action.id == "org.freedesktop.policykit.exec" &&' \
  '      action.lookup("program") == "/usr/local/lib/swayminimal/hotspot-iface" &&' \
  '      subject.local && subject.active && (subject.isInGroup("wheel") || subject.isInGroup("sudo")))' \
  '    return polkit.Result.YES;' \
  '});' | sudo install -D -m 644 /dev/stdin /etc/polkit-1/rules.d/50-swayminimal-hotspot.rules \
  || warn "could not install the hotspot helper; the hotspot will disconnect Wi-Fi while it's on"

# ------------------------------------------------------------------ login: the lock screen as the login screen
# greetd + a bare sway + helpers/greeter.c on tty1, the same look and theme as the lock screen.
# --tty-login: plain TTY instead.
for dm in gdm gdm3 sddm lightdm ly lxdm; do
  systemctl is-enabled -q "$dm" 2>/dev/null && warn "$dm is enabled and takes tty1; disable it: sudo systemctl disable $dm"
done
f="$HOME/.bash_profile"
if (( TTYLOGIN )); then
  if "$DIR/bin/swayminimal-greeter" status | grep -q 'greeter: installed'; then
    step "Removing the swayminimal login screen (back to the TTY login)"
    sudo "$DIR/bin/swayminimal-greeter" uninstall
  fi
  if (( AUTOSTART )); then
    step "Starting sway at login on tty1 (~/.bash_profile)"
    if grep -qs '^# swayminimal autostart' "$f"; then
      echo "  already there"
    else
      printf '\n# swayminimal autostart: log in on tty1 -> sway\nif [[ -z $WAYLAND_DISPLAY && $(tty) == /dev/tty1 ]]; then\n  exec %s\nfi\n' \
        "$LINK/bin/swayminimal-session" >> "$f"
    fi
    [[ ${SHELL##*/} == bash ]] || warn "your login shell is $SHELL, not bash: add 'exec swayminimal-session' on tty1 to its profile yourself"
  fi
else
  step "Installing the login screen (greetd)"
  sudo "$DIR/bin/swayminimal-greeter" install
  # greetd starts sway now: a TTY autostart would start a second one on a tty login
  if grep -qs '^# swayminimal autostart' "$f"; then
    sed -i '/^# swayminimal autostart/,/^fi$/d' "$f"
    echo "  removed the tty1 autostart from $f"
  fi
fi

# ------------------------------------------------------------------ done
step "Done"
cat <<EOF
  swayminimal is installed. Reboot and log in:   sudo reboot
$( (( TTYLOGIN && ! AUTOSTART )) && echo "  (no autostart: after logging in on tty1, run swayminimal-session)")

  Keys:  Super+Space  terminal · Super+R launcher · Super+S control center · Super+I settings
         Super+H all keybinds · Super+L lock · Super+Q close · Super+Esc power menu
  Commands are linked in ~/.local/bin (swayminimal, swayminimal-settings, ...). Undo: ./uninstall.sh
EOF
if [[ -n ${SWAYSOCK:-} && -f $SWAY/.swayminimal ]]; then
  ask "  sway is running: reload it and start swayminimal now?" && {
    swaymsg reload >/dev/null; "$DIR/bin/swayminimal" start; }
fi
