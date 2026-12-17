#!/usr/bin/env bash
# Uninstall an app picked in the launcher ("rm NAME" + Enter). Runs in a terminal, asks before every step.
#   remove-app.sh DESKTOP_FILE "Display name"
# A distribution package: removed with the distribution's own tool (PKG_REMOVE in scripts/distro.sh), along
# with the dependencies nothing else needs, then the package cache is cleaned. Flatpak: flatpak uninstall
# --delete-data.
# Finally offers to delete the app's own folders in ~/.config, ~/.local/share, ~/.cache, ~/.local/state.
set -u
SWAYMINIMAL_DIR=$(dirname "$(readlink -f "$0")")/..
. "$SWAYMINIMAL_DIR/scripts/distro.sh"
desktop=$1 name=$2
id=$(basename "$desktop" .desktop)

bold=$'\e[1m' red=$'\e[31m' dim=$'\e[2m' off=$'\e[0m'
ask() { local a; read -r -p "$1 [y/N] " a; [[ $a == [yY]* ]]; }
done_wait() { echo; read -r -s -n1 -p "${dim}Press any key to close${off}"; exit "${1:-0}"; }

echo "${bold}Remove ${name}${off}  ${dim}(${desktop})${off}"
echo

kind="" pkg="" version=""
if [[ $desktop == */flatpak/exports/* ]]; then
  kind=flatpak pkg=$id
elif read -r pkg version < <(pkg_owner "$desktop") && [[ $pkg ]]; then
  kind=native
else
  echo "${red}$desktop does not belong to any installed package or Flatpak.${off}"
  echo "It is a local shortcut; delete it by hand if you want it gone."
  done_wait 1
fi

# folder names the app may use for its own data (exact names only, checked case-insensitively)
names=("$pkg" "$id" "${id##*.}" "$name")
dirs=()
for base in "$HOME/.config" "$HOME/.local/share" "$HOME/.cache" "$HOME/.local/state" "$HOME/.var/app"; do
  [[ -d $base ]] || continue
  for n in "${names[@]}"; do
    [[ -n $n && $n != */* ]] || continue
    while IFS= read -r d; do
      [[ " ${dirs[*]} " == *" $d "* ]] || dirs+=("$d")
    done < <(find "$base" -mindepth 1 -maxdepth 1 -type d -iname "$n" 2>/dev/null)
  done
done

if [[ $kind == native ]]; then
  echo "Package: ${bold}$pkg${off} $version"
  echo "Will also remove dependencies nothing else needs. ${PKG_REMOVE[0]} lists everything before it asks."
else
  echo "Flatpak: ${bold}$pkg${off}"
fi
echo
ask "Uninstall ${name}?" || { echo "Cancelled."; done_wait; }
echo

if [[ $kind == native ]]; then
  sudo "${PKG_REMOVE[@]}" "$pkg" || { echo "${red}${PKG_REMOVE[0]} did not remove $pkg.${off}"; done_wait 1; }
  echo
  echo "${bold}Cleaning the package cache${off} (cached files of packages that are no longer installed)"
  sudo "${PKG_CLEAN[@]}"
else
  flatpak uninstall --delete-data -y "$pkg" || { echo "${red}flatpak did not remove $pkg.${off}"; done_wait 1; }
  flatpak uninstall --unused -y
fi

if (( ${#dirs[@]} )); then
  echo
  echo "${bold}Leftover user data:${off}"
  for d in "${dirs[@]}"; do printf '  %s  %s\n' "$(du -sh "$d" 2>/dev/null | cut -f1)" "$d"; done
  if ask "Delete these folders too?"; then rm -rf -- "${dirs[@]}" && echo "Deleted."; else echo "Kept."; fi
fi

echo
echo "${bold}${name} removed.${off}"
done_wait
