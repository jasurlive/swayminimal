# Sourced by install.sh, uninstall.sh, bin/swayminimal and scripts/remove-app.sh: which distribution
# family this is (from /etc/os-release) and its package tool. DISTRO: arch | debian | fedora | opensuse | "".
DISTRO=""
for _id in $( . /etc/os-release 2>/dev/null; echo "${ID:-} ${ID_LIKE:-}" ); do
  case $_id in
    arch) DISTRO=arch ;;
    debian|ubuntu) DISTRO=debian ;;
    fedora|rhel) DISTRO=fedora ;;
    opensuse*|suse) DISTRO=opensuse ;;
    *) continue ;;
  esac
  break
done
unset _id

# install / remove / clean commands (as arrays: run with sudo "${PKG_INSTALL[@]}" pkg...). Install asks nothing
# (install.sh asked first; on Debian debconf asks nothing either) and never upgrades: no database sync,
# apt --no-upgrade, and install.sh passes only what not_installed printed. Remove asks first and takes the dependencies nothing else needs along; clean
# drops cached package files.
# pkg_owner FILE: the package that installed FILE (with its version), empty when none did.
case $DISTRO in
  arch)     PKG_INSTALL=(pacman -S --needed --noconfirm); PKG_REMOVE=(pacman -Rns); PKG_CLEAN=(pacman -Sc --noconfirm)
            pkg_owner() { pacman -Qo "$1" 2>/dev/null | awk '{print $(NF-1), $NF}'; } ;;
  debian)   PKG_INSTALL=(env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-upgrade); PKG_REMOVE=(apt-get purge --autoremove); PKG_CLEAN=(apt-get autoclean)
            pkg_owner() { local p; p=$(dpkg -S "$1" 2>/dev/null | head -n1 | cut -d: -f1) && [[ $p ]] \
                            && echo "$p $(dpkg-query -W -f '${Version}' "$p")"; } ;;
  fedora)   PKG_INSTALL=(dnf install -y); PKG_REMOVE=(dnf remove); PKG_CLEAN=(dnf clean packages)
            pkg_owner() { rpm -qf --qf '%{NAME} %{VERSION}-%{RELEASE}\n' "$1" 2>/dev/null | head -n1 | grep -v ' is not owned'; } ;;
  opensuse) PKG_INSTALL=(zypper -n install); PKG_REMOVE=(zypper remove --clean-deps); PKG_CLEAN=(zypper clean)
            pkg_owner() { rpm -qf --qf '%{NAME} %{VERSION}-%{RELEASE}\n' "$1" 2>/dev/null | head -n1 | grep -v ' is not owned'; } ;;
  *)        PKG_INSTALL=(); PKG_REMOVE=(); PKG_CLEAN=()
            pkg_owner() { :; } ;;
esac

# packages/$DISTRO.txt: packages [TAG]: the untagged names, or those tagged @TAG (gpu, intel, amd, nvidia, optional)
packages() {
  [[ $DISTRO ]] && awk -v t="${1:+@$1}" '!/^[[:space:]]*#/ && NF { tag = ($2 ~ /^@/) ? $2 : ""; if (tag == t) print $1 }' \
    "${SWAYMINIMAL_DIR:?}/packages/$DISTRO.txt"
}

# not_installed NAME...: the names that are not installed (install.sh passes only these, so nothing is upgraded)
# unavailable NAME...: the names this release's repos don't have (skipped with a warning)
# PAM_STACK: /etc/pam.d/swayminimal-lock, the distribution's usual password check (as `login` / swaylock use)
case $DISTRO in
  arch)
    not_installed() { pacman -T "$@" 2>/dev/null; }
    unavailable() { comm -23 <(printf '%s\n' "$@" | sort -u) <(pacman -Slq 2>/dev/null | sort -u); }
    PAM_STACK=$'auth include login\naccount include login' ;;
  debian)
    not_installed() { local p; for p; do [[ $(dpkg-query -W -f '${db:Status-Status}' "$p" 2>/dev/null) == installed ]] || echo "$p"; done; }
    unavailable() { local p; for p; do [[ $(apt-cache policy "$p" 2>/dev/null | awk '/Candidate:/ {print $2}') =~ ^(|\(none\))$ ]] && echo "$p"; done; return 0; }
    PAM_STACK=$'@include common-auth\n@include common-account' ;;
  fedora)
    not_installed() { local p; for p; do rpm -q --whatprovides "$p" >/dev/null 2>&1 || echo "$p"; done; }
    unavailable() { comm -23 <(printf '%s\n' "$@" | sort -u) <(dnf -q repoquery --qf '%{name}\n' "$@" 2>/dev/null | sort -u); }
    PAM_STACK=$'auth include system-auth\naccount include system-auth' ;;
  opensuse)
    not_installed() { local p; for p; do rpm -q --whatprovides "$p" >/dev/null 2>&1 || echo "$p"; done; }
    unavailable() { local p; for p; do zypper -q -n --no-refresh info "$p" 2>/dev/null | grep -q '^Name' || echo "$p"; done; }
    PAM_STACK=$'auth include common-auth\naccount include common-account' ;;
esac

# what swayminimal needs, checked without a package manager (bin/swayminimal status, install.sh)
# (a|b: either name; helix is "helix" on Arch and "hx" elsewhere)
NEED_BINS=(sway waybar greetd wpctl kitty nmcli dnsmasq iw hostapd nft grim slurp wl-copy satty qt6ct
           gcc pkg-config busctl
           # your tools (packages/*.txt, last block)
           zoxide "helix|hx" zip unzip bsdtar git gh scp curl python3 upower watch mkfs.fat "mkfs.ntfs" parted
           rsvg-convert aircrack-ng hcxpcapngtool hashcat)
NEED_LIBS=(gtk4 "gtk4-layer-shell-0 >= 1.1" json-glib-1.0 gio-unix-2.0)   # + PAM headers (not every distro ships pam.pc)
missing_needs() {   # prints what is missing, one per line
  local b l PATH=$PATH:/usr/sbin:/sbin   # Debian keeps admin tools (iw, dnsmasq, parted...) out of a user's PATH
  for b in "${NEED_BINS[@]}"; do command -v ${b//|/ } >/dev/null || echo "$b"; done
  for l in "${NEED_LIBS[@]}"; do pkg-config --exists "$l" 2>/dev/null || echo "$l (library)"; done
  [[ -e /usr/include/security/pam_appl.h ]] || echo "pam (library headers)"
  local v; v=$(sway --version 2>/dev/null | grep -oE '[0-9]+\.[0-9]+' | head -n1)   # 1.10: session lock, bindgesture
  [[ -z $v ]] || printf '1.10\n%s\n' "$v" | sort -VC || echo "sway >= 1.10 (this is $v)"
}
