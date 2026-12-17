# swayminimal guide

How to run swayminimal, change every setting, and recover when something breaks.
For what swayminimal is and how it's built, see [README.md](README.md).

- [1. Everyday use](#1-everyday-use)
- [2. Settings, all of them](#2-settings-all-of-them) (and [customizing the look](#customizing-the-look))
- [3. Keybinds](#3-keybinds)
- [4. Where things live](#4-where-things-live)
- [5. Crashes and problems](#5-crashes-and-problems)
- [6. Reset, undo, uninstall](#6-reset-undo-uninstall)

---

## 1. Everyday use

### Commands

| Command | What it does |
|---|---|
| `swayminimal start` | Starts swayminimal (bar, notifications, OSD, desktop background). Packages are not checked at login: `install.sh` verifies them, and `swayminimal status` lists anything missing. |
| `swayminimal stop` | Stops swayminimal, for this session only. |
| `swayminimal restart` | Restarts everything, including Settings. Run it after editing any file in this folder by hand. |
| `swayminimal respawn NAME` | Restarts one component: `waybar` or `panels` (popups, control center, notifications, OSD, Settings; rebuilt first if its C source changed). |
| `swayminimal build` | Builds the C helpers (`helpers/*.c`, with `helpers/NAME/`) that are older than their source. Exits with an error, and leaves the last built version in place, if one fails to compile; the compiler output is in `helpers-build.log`. `start`, `restart` and `respawn panels` build too, and show a failure as the bar's red error pill. |
| `swayminimal status` | Shows whether swayminimal is active, every process it runs with its memory (PSS: shared libraries split between the processes using them, so the total is real), and anything missing. Programs are checked with `command -v` and libraries with `pkg-config`, never with a package manager. |
| `swayminimal-settings` | Opens Settings. `--page NAME` opens a specific page, and `--apply` regenerates the configs without opening a window. |
| `swayminimal-session` | Starts sway with the environment apps expect (the login screen and the tty1 autostart run it). |

All of these are in `~/.local/share/swayminimal/bin/` and linked into `~/.local/bin/`.

### swayminimal as the default shell

The last line of `~/.config/sway/config` starts swayminimal at every login:

```
exec $hm/bin/swayminimal start
```

### Login screen

tty1 shows the lock screen as a login screen (greetd → a bare sway → `helpers/greeter.c`, a small GTK4
program): clock, date, the user (↑/↓ or the arrows switch users) and a password field, then
`swayminimal-session` starts sway. It shares its look with the lock screen (`helpers/lock/ui.c`,
`helpers/lock/lock.css`): Settings rewrites the login screen's copy
(`/usr/local/share/swayminimal-greeter/lock.css`, owned by you) on every theme change.

```sh
sudo ~/.local/share/swayminimal/bin/swayminimal-greeter install     # also after editing greeter.c or helpers/lock/
sudo ~/.local/share/swayminimal/bin/swayminimal-greeter uninstall   # back to the TTY login
~/.local/share/swayminimal/bin/swayminimal-greeter status
```

Preview without logging out: `swayminimal build && .generated/bin/greeter --test` (from the repo folder;
password `test`, Esc quits). `./install.sh --tty-login` keeps the plain TTY login instead.

### Keys

| Key | Action |
|---|---|
| Super+R | Launcher. Apps are numbered and the most recently used come first. Type `rm NAME` (or `rm NUMBER`) + Enter to uninstall that app: a terminal shows what will go and asks first, then removes the package that owns it with your distribution's package tool (`PKG_REMOVE` in `scripts/distro.sh`: the app and the dependencies nothing else needs), cleans the package cache and offers to delete its folders in ~/.config, ~/.local/share, ~/.cache. Flatpaks use `flatpak uninstall --delete-data`. |
| Super+S | Control center: Wi-Fi, network list, System and toggles on keys 1–6, Lock / Reboot / Shut Down, media (K: play/pause), notifications (C: clear all, X: expand / collapse) |
| Super+W | Wi-Fi popup |
| Super+D | Calendar popup |
| Super+P | Battery / power mode popup |
| Super+C | VS Code (`code`) |
| Super+I | Settings (press again to hide it) |
| Super+H | Keybinds editor |
| Super+L | Lock screen |
| Media, volume and brightness keys | Control playback, volume and brightness, with an OSD |

### Bar clicks

| Click | Opens |
|---|---|
| Clock or date | Calendar with the time, centred under the clock. A click opens it (click again, click outside or Esc to close). Right click: control center. Nothing opens on hover. |
| Battery | Power mode |
| ↓ speed | Network |
| Media capsule (square-dot equalizer while playing, flat dots while paused) | Control center (player). Middle click: play/pause; scroll: next/previous track |
| Bell | Control center |

### Session menu (keys 1–4)

The menu is opened from the control center or with Super+Escape. Its entries:

1. Lock
2. Lock & Suspend
3. Reboot
4. Shut Down

### Control center keys (1–6)

While the control center is open, a number key presses a tile. Each tile shows its number.

1. **Wi-Fi** turns the radio on or off.
2. **›** (next to Wi-Fi) lists networks.
3. **System** opens CPU and memory details.
4. **Bluetooth** powers the adapter on or off (BlueZ over D-Bus).
5. **Caffeine** blocks sleep and lid-close until you turn it off.
6. **Silent** hides notification popups. Notifications still collect in the control center. A right click on the bar's bell does the same.

Also: **K** plays/pauses the current player, **C** clears all notifications. The notification list opens
collapsed (the newest one); click the "N notifications" header to see them all. Click a notification to open
it in its app (or dismiss it when the app offers nothing to open).

### Clicking outside

While a bar popup or the control center is open, a click anywhere outside it closes it. sway can't
pass that click on to the window underneath, so it only closes: click again to use that window.
Settings is an ordinary window: a click outside it goes to what you clicked, and Settings stays open.
Close it with **Esc**, **Super+I** or its close button.

---

## 2. Settings, all of them

Open Settings with **Super+I**. Each change is:

1. saved to `settings.json`,
2. rendered into `.generated/`, then
3. applied live, without a restart.

You can also edit `settings.json` by hand and then run `swayminimal restart`.
Any key that is missing from the file falls back to its default.

### General
| Setting | Key | Default | Notes |
|---|---|---|---|
| Interface font | `general.font` | `Noto Sans` | Used by the bar, panels, notifications, Settings, lock and login screen. |
| Theme | General | Charcoal | Charcoal, Hygge, Spruce, Fjord (all dark), or Tokyo Night. Bar, popups, notifications, OSD, launcher, kitty, lock screen, login screen, sway's window borders and Settings follow it. See [Customizing the look](#customizing-the-look). |

### Bar
| Setting | Key | Range / values | Default |
|---|---|---|---|
| Text size | `bar.font_size` | 11–24 px | 16 |
| Icon size | `bar.icon_size` | 12–32 px | 20 |
| Clock size | `bar.clock_size` | 11–32 px | 18 |
| Weight | `bar.font_weight` | 400 Regular, 500 Medium, 600 Semibold, 700 Bold | 500 |
| 24-hour clock | `bar.clock_24h` | true / false | true |

**Widgets** (`bar.widgets.*`, each one true or false):

| Side | Widgets |
|---|---|
| Left | `workspaces` (sway's binding mode, such as `resize`, shows next to them while it's on) |
| Center | `date`, `clock` |
| Right | `media`, `notifications`, `wifi`, `bluetooth`, `volume`, `tray`, `battery`, `network_speed` |

`tray` shows the icons of apps that offer one, such as Telegram, Discord or Steam.

### Desktop background
No wallpaper and no wallpaper program. The popup program (`helpers/panels.c`) draws the theme's background
colour, the swayminimal logo (`logo.svg`: four tiles, split the way windows tile) and a name (default "swayminimal") on a background layer, once per monitor.
Both follow the theme live.

| Setting | Key | Default | Notes |
|---|---|---|---|
| Name under the logo | `desktop.name` | `swayminimal` | Any text; empty = no text. Saved with Enter or the ✓ button. |
| Logo | `desktop.logo` | On | Off with an empty name: a plain theme colour, nothing else. |

Both apply live (Settings writes `.generated/desktop`; the popup program watches it and redraws the desktop).
The logo is `.generated/logo.png`, drawn by `distro_logo()` in `helpers/panels/settings/render.c` from the
bundled Symbols Nerd Font (`fonts/`): the Arch, Debian, Ubuntu, Fedora or openSUSE glyph from `/etc/os-release`
(`ID`, then `ID_LIKE`), Tux on anything else. Change the wordmark in `settings/panels.css` (`.bg-word`).

### Notifications
| Setting | Key | Range / values | Default |
|---|---|---|---|
| Position | `notifications.position` | `top-` or `bottom-` + `left`/`center`/`right` | `top-right` |
| Show for | `notifications.timeout` | 1–60 s | 3 |
| Do not disturb | — | live toggle | off |

### Lock Screen
Plain theme colour behind the clock and the password card, like the desktop: no image, no blur
(`helpers/lock/lock.css`, recoloured per theme into `.generated/lock.css`). The page has a Lock now button.

The lock screen is `helpers/lock.c`: sway's session lock (the screen stays locked even if the program dies;
`swayminimal-msg lock` then starts it again) and your password checked with PAM
(`/etc/pam.d/swayminimal-lock`, written by `install.sh` with your distribution's usual stack). Media, volume
and brightness keys keep working while locked.

swayminimal has no idle daemon: the screen never locks, turns off or suspends by itself. Lock with **Super+L**.

### Startup
Commands to run at login, stored in `startup.commands` as `{"command": "...", "enabled": true}`.
Anything you would type in a terminal works: an app (`telegram-desktop`), a script (`~/bin/sync.sh`,
or pick one with the folder button) or a shell line (`sleep 5 && discord`).
Each row has a switch (run at login or not), an editable command (press Enter or ✓ to save),
▶ to run it now, and a trash button to remove it.

`swayminimal start` runs the enabled ones **once per login** (per sway session, so also after a
log out and log in), from your home folder, after the bar is up. `swayminimal restart`, or `stop` + `start`,
never starts them a second time in the same session.
Output goes to `$XDG_RUNTIME_DIR/swayminimal/startup.log`.

### Network
- **Airplane mode**: turns Wi-Fi and mobile radios off together.
- **Wi-Fi**: on/off; the current network (signal, password show/copy/change, IP, gateway, DNS, MAC,
  auto-connect, disconnect, forget); nearby networks (connect, password prompt when needed); hidden networks;
  saved networks that are out of range.
- **Ethernet**: every wired adapter, including USB tethering from a phone: connect/disconnect, link speed,
  IP details, auto-connect.
- **Hotspot**: share this computer's internet over Wi-Fi. Name, password (copy button) and band (2.4/5 GHz)
  can be changed; while it's on, the connected devices are listed. If the adapter can join a network and
  host a hotspot at once (`iw list` shows `#{ managed }` and `#{ AP }` together), the hotspot runs on a second
  interface (`ap0`, hostapd + dnsmasq, run by `scripts/hotspot-iface`) on the network's channel and Wi-Fi stays
  connected, so it's shared too; the band then follows the network. Otherwise Wi-Fi disconnects while the hotspot
  is on. Needs `dnsmasq` (and `hostapd` for side by side); `install.sh` installs a root-owned copy of the helper
  in `/usr/local/lib/swayminimal/` and a polkit rule so administrators (the `wheel` or `sudo` group) run it
  without a password.
- **VPN & other connections**: WireGuard, OpenVPN, mobile broadband and Bluetooth tethering profiles, each
  with an on/off switch and remove. **+** imports a WireGuard `.conf` (and `.ovpn` when NetworkManager's
  OpenVPN plugin is installed).
- **Advanced** (inside each connection, or the gear icon) opens in the same window: name, priority, metered,
  IPv4/IPv6 method, manual addresses, gateway, DNS servers, automatic DNS, MTU, MAC address (random/stable),
  hidden network. Save applies it and reconnects if the connection is in use.

### Night light
Not built in: swayminimal ships no night light, to keep it light. If you want one, install `wlsunset` or
`gammastep` from your distribution and add it to Settings → Startup (for example `wlsunset -t 4000 -T 4001 -l 0 -L 0`,
a fixed 4000 K), or run it by hand.

### Keybinds
See [section 3](#3-keybinds).

### System
- **Restart swayminimal**: reloads bar, notifications and OSD (starts it if it isn't running).
- **Shortcuts to other tools** (optional: `install.sh` doesn't install them):

  | Button | Opens | Package |
  |---|---|---|
  | Audio | `pavucontrol` | pavucontrol |
  | Displays | `nwg-displays` (writes `~/.config/sway/outputs`) | nwg-displays |
  | Bluetooth | `blueman-manager` | blueman |

  If a tool isn't installed, Settings names the package to install.

### About
Shows the versions of sway and waybar (`sway --version`, `waybar --version`) and the paths of
`settings.json` and `~/.config/sway/keybinds`.

### Customizing the look

**Pick a theme:** Settings → General → Theme. It applies at once: bar, notifications, control center, OSD,
launcher and session menu, bar popups, Settings, kitty, the lock and login screens and sway's window borders.

**How it works.** The style files in the repo (`waybar/style.css`, `settings/panels.css`,
`helpers/lock/lock.css`) are written in Tokyo Night colours. `helpers/panels/settings/themes.c` gives every one
of those colours a *role* (`primary`, `surface`, `outline`, `on_surface`, …) and, when you pick a theme, writes
copies with each colour swapped for the theme's colour in the same role into `.generated/`. So:

- **Change the layout or shape of something** (sizes, padding, corners): edit its repo file, then
  `swayminimal restart`. Keep using the Tokyo Night colours from `colors/palette.css` in it, and the edit
  works in every theme.
- **Change a theme's colours**: edit its entry in `THEMES` in `helpers/panels/settings/themes.c`: `bg`,
  `bg_elev`, `surface`, `text`, `text_strong`, `muted`, `accent`, `accent_hover`, `danger`. The other roles
  are mixed from these in `roles()`. Then `swayminimal restart` (it rebuilds the C program).
- **Add a theme**: add an entry to `THEMES` in `helpers/panels/settings/themes.c` (themes are dark: the roles
  are mixed for a dark background). It shows up in Settings → General.
- **Terminal colours**: kitty includes `.generated/kitty-colors.conf` (from `kitty_conf()` in `themes.c`,
  ANSI colours in `ANSI_DARK` / `ANSI_TOKYO`). Running kittys reload on a theme change.
- **Window borders**: `.generated/sway-theme` (`client.*` lines from `sway_theme()`), included by
  `~/.config/sway/config`; Settings reloads sway when the theme changes.
- **Solid surfaces**: sway has no blur, shadows or animations, and every shell surface (bar, popups,
  notifications, OSD, launcher) has an opaque background.

**Calendar click area.** An invisible strip from the popup program sits over the date and clock
(`reload_zones()` in `helpers/panels.c`): a click toggles the calendar, a right click opens the control center.
Its size comes from `.generated/clock_zone.json`, recalculated whenever the bar's text, font or widgets
change. Nothing on the bar reacts to hovering: tooltips are off, info opens on click.

**Other apps.** GTK apps are dark too: on every theme change (and at the first start)
Settings sets `gsettings` `color-scheme` and `gtk-theme` (`adw-gtk3-dark` when it is installed, so GTK3 apps
like blueman match the GTK4 ones) and the same keys in `~/.config/gtk-3.0` / `gtk-4.0/settings.ini`. Qt apps use
qt6ct (`QT_QPA_PLATFORMTHEME=qt6ct` in `swayminimal-session`, dark palette in `~/.config/qt6ct/qt6ct.conf`; change
it with the `qt6ct` app). Electron apps (VS Code, Discord, …) follow the dark setting through the desktop portal;
VS Code also needs `"window.titleBarStyle": "custom"` in its settings, or its menu bar stays light on Wayland.

| Generated file | Used by |
|---|---|
| `.generated/theme` | Current theme |
| `.generated/palette.css` | Colour roles (GTK `@define-color`) |
| `.generated/waybar.json`, `waybar.css` | Bar |
| `.generated/panels.css` | Popups, control center, notifications, OSD, launcher, session menu, Settings |
| `.generated/notify.conf` | Notification popup position and seconds on screen (read live by `helpers/panels.c`) |
| `.generated/lock.css` | Lock screen (and the login screen's copy) |
| `.generated/kitty-colors.conf` | kitty |
| `.generated/sway-theme` | sway's window border colours |
| `.generated/logo.png`, `desktop` | Desktop logo and name |
| `.generated/clock_zone.json` | Calendar click area |

---

## 3. Keybinds

The full list of default shortcuts is in [KEYBINDINGS.md](KEYBINDINGS.md).

Super+H opens the editor. From it you can search, edit, record a new key combo, add shortcuts and remove them.
It edits the `bindsym` lines of `~/.config/sway/keybinds`; the comment above a line is its description.

Every save goes through these steps:
1. `~/.config/sway/keybinds` is backed up to `~/.config/sway/.pre-swayminimal-backup/` (the newest 10 backups are kept).
2. The new file is checked with `sway -C`, then sway reloads.
3. If sway reports an error, the old file is put back and sway reloads again.

Some things the editor doesn't do:
- Removed shortcuts are commented out (`# [removed in swayminimal settings]`), not deleted, so you can bring
  them back by uncommenting them.
- Mouse drag (`floating_modifier`) is listed but has to be edited in the file.

Shell actions in `keybinds` call `bin/swayminimal-msg ACTION` (`$msg`), which runs the action in swayminimal.

| Action | Meaning |
|---|---|
| `launcher` | Toggle the launcher |
| `lock` | Lock the screen |
| `settings` | Open Settings |
| `cheatsheet` | Open the keybinds editor |
| `control-center` | Toggle the control center |
| `session` | Open the session menu |
| `media toggle\|next\|previous` | Control playback |
| `volume +5` / `volume -5` / `volume mute` | Change the volume |
| `brightness +5` / `brightness -5` | Change the brightness |
| `caffeine` | Toggle Caffeine |
| `panel calendar\|battery\|network\|wifi\|system` | Open a bar popup (`wifi`: the network list) |
| `wm cycle` | Focus the next window on this workspace (Alt+Tab) |
| `wm workspace:+1\|-1\|empty\|next-on-output` | Next / previous / first empty workspace, next one on this monitor |
| `wm move:+1\|-1` | Move the window to the next / previous workspace and follow it |

---

## 4. Where things live

| What | Where |
|---|---|
| Your settings | `settings.json` |
| Generated configs (never edit these) | `.generated/`, rebuilt from `settings.json` |
| Hand-editable base configs | `waybar/`, `settings/panels.css`, `helpers/lock/lock.css`, `colors/` (written in Tokyo Night colours; themed copies go to `.generated/`) |
| sway config | `~/.config/sway/config`, `keybinds`, `outputs` (yours; the repo's `sway/` holds the defaults) |
| Package lists | `packages/arch.txt`, `debian.txt`, `fedora.txt`, `opensuse.txt` |
| Themes | `helpers/panels/settings/themes.c` |
| Logs | `$XDG_RUNTIME_DIR/swayminimal/*.log` (usually `/run/user/1000/swayminimal/`). The previous run of each log is kept as `NAME.log.1`. |
| "swayminimal is active" flag | `$XDG_RUNTIME_DIR/swayminimal/active` |
| Backups of your keybinds | `~/.config/sway/.pre-swayminimal-backup/` |
| Your sway config from before install | `~/.config/sway.pre-swayminimal-*` (put back by `./uninstall.sh`) |

Log files:

| Log | Component |
|---|---|
| `waybar.log` | Bar |
| `panels.log` | Popups, control center, notifications, OSD, launcher, Settings, desktop and the clock click strip |
| `lock.log` | Lock screen restarts |
| `helpers-build.log` | Build of the C helpers (`helpers/*.c`) |
| `watchdog.log` | Watchdog |

---

## 5. Crashes and problems

### First steps for any problem
```bash
swayminimal status                                   # what is running? anything missing?
ls -lt $XDG_RUNTIME_DIR/swayminimal/                 # which log changed last?
tail -50 $XDG_RUNTIME_DIR/swayminimal/waybar.log     # replace waybar with the component
swayminimal restart                                  # fixes most problems
```

### The watchdog (automatic crash recovery)
While swayminimal is active, a watchdog restarts components that die. It does not poll: it sleeps in the kernel
(`helpers/waitpids.c`) until one of them exits, so it costs nothing while everything runs.
- **A component dies.** The watchdog restarts it and sends a notification titled *"Bar stopped, restarted it"*, with the last error from the log, or `crashed (SIGSEGV)` if the program crashed.
- **It dies 3 times within 60 seconds.** The watchdog stops restarting it and sends a critical notification: *"… keeps crashing, stopped restarting it"*. The notification includes the reason, what to check and the log path. Fix the cause, then run `swayminimal restart`.

To see the crash details, check its core dump: `coredumpctl list waybar`, then `coredumpctl info waybar`.

### Problems by symptom

**No bar or shell at all after login**
- Run `swayminimal start` from a terminal and read its output, then run `swayminimal status`. If it lists
  missing programs or libraries, run `./install.sh` again: it installs only what is missing.
- Check that `~/.config/sway/config` still has the `swayminimal start` line (see [section 1](#swayminimal-as-the-default-shell)).
- No terminal? Press Super+Enter, or whatever your terminal key is. If even that fails, switch to a TTY with
  **Ctrl+Alt+F2** and run `swayminimal start` there, or fix the files from it.

**The bar keeps crashing**
- This usually means a bad edit to `waybar/config.jsonc` or `waybar/style.css`, or an unusual value in Settings → Bar.
- To find out which, set a value back in Settings, or undo the hand edit, then run `swayminimal respawn waybar`.
- Look for the error in `waybar.log`. Waybar names the line it doesn't like.

**Notification "swayminimal: settings could not be applied"**
- Rendering `settings.json` failed, so swayminimal is using the last working generated files.
- Usually a value has the wrong type, for example `"height": "big"`. Fix it in Settings or in the file.
- Test it with `swayminimal-settings --apply`, which prints the error.

**`settings.json` is broken (bad JSON)**
- If settings.json is broken, swayminimal keeps your file and the last working look; fix or delete it.
- Nothing overwrites the file while it's broken: `swayminimal start`, Settings and Super+M refuse to save, and
  the bar's red error pill and the General page of Settings say why. Deleting the file starts over from the defaults.
- Find the problem with `python3 -m json.tool ~/.local/share/swayminimal/settings.json`. It prints the line with the error.
- After fixing it, press **Apply again** in Settings → General (or run `swayminimal restart`).

**Settings (Super+I) doesn't open, or shows stale pages**
- Settings is a window of the resident popup program (`helpers/panels.c`, `helpers/panels/settings/`): closing it
  parks it in sway's scratchpad, so Super+I only brings it back. If it hangs, `swayminimal respawn panels`.
- After you edit the C files, run `swayminimal restart`: it rebuilds and restarts the program.
- Errors are in `panels.log`.

**No popups, control center, notifications or OSD** (a notification or the bar's red pill says the build failed)
- They are one C program, `helpers/panels.c` (with `helpers/panels/*.c`), built into `.generated/bin/panels`.
- It needs gcc, pkg-config and the gtk4, gtk4-layer-shell (1.1 or newer) and json-glib headers: `swayminimal status`
  lists what is missing, `./install.sh` installs it. Then run `swayminimal restart`.
- The compiler output is in `helpers-build.log`, the program's own messages in `panels.log`.

**Notifications go to another daemon, or appear twice**
- Another notification daemon (mako, swaync, dunst) owns `org.freedesktop.Notifications`. Check with
  `busctl --user status org.freedesktop.Notifications`, stop it, then run `swayminimal respawn panels`.

**No volume or brightness OSD**
- Run `swayminimal respawn panels` and check `panels.log`.
- Volume goes through `wpctl` (wireplumber); brightness through logind, which needs a backlight in `/sys/class/backlight`.

**The media capsule is empty or shows the wrong player**
- swayminimal follows MPRIS players on D-Bus itself (`helpers/panels/mpris.c`): the one playing, else the one
  used last. List them with `busctl --user list | grep MediaPlayer2`. A player that doesn't show there doesn't
  offer MPRIS (browsers do; some need an extension).

**Plain background without the logo**
- The popup program isn't running: `pgrep -f .generated/bin/panels || swayminimal restart`.

**The lock screen is stuck or won't accept your password**
- Make sure Caps Lock is off and the keyboard layout is the one your password uses.
- Check that `/etc/pam.d/swayminimal-lock` exists (`./install.sh` writes it).
- If the lock program keeps failing, sway keeps the screen locked (that is the point of a session lock). From a
  TTY (**Ctrl+Alt+F2**, log in) start a new one on the session: `swaymsg -s /run/user/$(id -u)/sway-ipc.*.sock exec
  ~/.local/share/swayminimal/.generated/bin/lock`, or end the session with `loginctl terminate-user $USER`
  (unsaved work is lost).

**A keybind edit broke a shortcut**
- The editor already undoes changes that sway rejects. If a change was valid but did the wrong thing, restore the previous file:
  ```bash
  ls -t ~/.config/sway/.pre-swayminimal-backup/                     # newest first
  cp ~/.config/sway/.pre-swayminimal-backup/keybinds.STAMP ~/.config/sway/keybinds
  swaymsg reload
  ```

**sway shows a config error**
- `sway -C` prints it (it checks the config without starting). Fix the line it names, or restore `keybinds`
  from `~/.config/sway/.pre-swayminimal-backup/`.

**Logging in on tty1 doesn't start sway**
- With the login screen: `sudo systemctl status greetd` and `journalctl -b -u greetd`.
- With `--tty-login`: `~/.bash_profile` needs the `# swayminimal autostart` block (`./install.sh` adds it). It
  only runs on tty1, in a login shell. If a display manager still holds tty1, turn it off
  (`sudo systemctl disable gdm`, sddm, ...), then reboot.

**A component won't start and its log is empty**
- Start it in the foreground to see the error, for example:
  `waybar -c ~/.local/share/swayminimal/.generated/waybar.json -s ~/.local/share/swayminimal/.generated/waybar.css`

### Things sway does differently from other tiling desktops
- Dragging a floating window to a screen edge doesn't snap it.
- X11 apps on a scaled monitor are drawn at the monitor's scale by sway (they can look soft); native Wayland apps are sharp.
- A click outside a popup closes it but isn't passed on (see [Clicking outside](#clicking-outside)).

---

## 6. Reset, undo, uninstall

### Reset settings to the defaults
```bash
cd ~/.local/share/swayminimal
mv settings.json settings.json.old      # keep it, just in case
rm -rf .generated
swayminimal restart                        # everything is rebuilt from the defaults
```

### Reset the sway config
`./install.sh --reset-sway` puts swayminimal's `config` and `keybinds` back in `~/.config/sway` (your edited
copy is saved next to it first).

### Uninstall swayminimal completely
```bash
cd ~/.local/share/swayminimal
./uninstall.sh            # lists what goes, asks once, then removes it
sudo reboot
```
It undoes everything `install.sh` did: the login screen (back to the plain TTY login on tty1), the
tty1 autostart in `~/.bash_profile`, `~/.config/sway` (your earlier config is put back; without one, sway uses
its default `/etc/sway/config`), `kitty.conf` and the helix links (earlier ones put back), the fonts, GTK, Qt
and Firefox tweaks, the lock screen's PAM file, the hotspot helper and its polkit rule,
`~/.local/share/swayminimal`, the `~/.local/bin/swayminimal*` links, caches, state, `.generated/` and
`settings.json`. Run `./install.sh` again to reinstall from scratch.

| Option | What it adds |
|---|---|
| `--packages` | Also removes the packages `install.sh` installed (it keeps a list; nothing that was installed before is touched). Your package tool lists them and asks. |
| `--purge` | Also deletes the repo folder. |
| `-y` | Doesn't ask. |

It never touches a `~/.config/sway` that lacks the `.swayminimal` marker (a config you kept at install time).
Enabled services (NetworkManager, bluetooth, power-profiles-daemon) stay enabled.
