# swayminimal

A sway desktop for endless typing and coding.
No wallpaper, no blur, no animations. Your distribution's own packages only: Arch, Debian/Ubuntu, Fedora,
openSUSE.

Running: sway, waybar and one small C program (`panels`) for popups, notifications, OSD, launcher, session
menu, Settings and the desktop. The lock screen (`lock`) runs only while the screen is locked.

## Install

```bash
# first install git with your package manager
git clone https://github.com/jasurlive/swayminimal ~/swayminimal
cd ~/swayminimal && ./install.sh     # then: sudo reboot
```

`install.sh` reads `/etc/os-release`, installs only what is missing from `packages/<distro>.txt` with your
package tool and never upgrades anything already installed, so no full system upgrade is needed. On another
distribution it prints the programs and libraries to install, then stops.

Options: `--tty-login`, `--no-autostart`, `--reset-sway`, `--reset-kitty`, `--no-gpu`, `-y`.

Uninstall: `./uninstall.sh` (puts your earlier sway config back; `--purge` also deletes the repo).
See [GUIDE.md §6](GUIDE.md#6-reset-undo-uninstall).

```bash
swayminimal start | stop | status | restart
```

Logs: `$XDG_RUNTIME_DIR/swayminimal/*.log`. Help: [GUIDE.md](GUIDE.md). Shortcuts: [KEYBINDINGS.md](KEYBINDINGS.md).

## Keys

The ones to learn first. **All shortcuts: [KEYBINDINGS.md](KEYBINDINGS.md)**, or press Super+H.

| Key | What |
|---|---|
| Super+Space | Terminal |
| Super+R | Launcher (`rm NAME` uninstalls) |
| Super+S | Control center |
| Super+I | Settings (type to search) |
| Super+H | Keybinds (view, search, edit) |
| Super+Q | Close window |
| Super+1…0 | Switch workspace |
| Super+Escape | Session menu |
| Super+L | Lock |
| Print | Screenshot a region |

## Parts

| Part | Program | Config |
|---|---|---|
| Compositor | sway | `sway/config`, `sway/keybinds` (installed to `~/.config/sway/`) |
| Bar | waybar | `waybar/` |
| Popups, control center, notifications, OSD, launcher, session menu, desktop | C program (GTK4) | `helpers/panels.c`, `helpers/panels/`, `settings/panels.css` |
| Settings | the same program | `helpers/panels/settings/`, `settings/panels.css`, `settings.json` |
| Lock screen, login screen | C programs (GTK4, PAM / greetd) | `helpers/lock.c`, `helpers/greeter.c`, `helpers/lock/` |
| Screenshots | grim, slurp, satty | `scripts/screenshot.sh` |

Every talk with sway goes through one file, `helpers/panels/wm.c` (sway IPC over `$SWAYSOCK`); shell scripts
use `swaymsg`. Keybind edits are backed up to `~/.config/sway/.pre-swayminimal-backup/` (the newest 10 are kept).
