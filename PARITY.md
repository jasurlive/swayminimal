# swayminimal parity with hyprminimal

Source: every file of `../hyprminimal` (commit `c6b36a0`). Status: **same** (the behaviour carries over 1:1),
**equiv** (different mechanism, same result for the user), **decided** (sway has no clean equivalent: resolved in
[Decisions](#decisions)). The `✓` column is ticked when the row is built and checked.

**What "checked" means so far.** The build machine runs another compositor and has no sway, so the checks are
static: every C file builds with `-Wall -Wextra` and no warnings; the keybind parser was run on `sway/keybinds`
(every row, section, description and summary below came out right, and edit / add / remove wrote valid lines);
Settings rendered every `.generated/` file in a throw-away home; the scripts pass `bash -n`; `swayminimal status`,
`distro.sh` and every Arch package name were checked on Arch. Rows marked **live** still need one look on a
running sway: they depend on sway's runtime behaviour, which can't be exercised here.

Goals on top of parity: fewer packages and fewer running processes than hyprminimal, and an install that never
upgrades the system (see §13 and [Dependencies](#dependencies-per-distro)).

Notes on the reference that affect parity:
- GUIDE.md says the calendar opens on **hover**: not wanted, everything is driven by shortcuts. The code (`zone_pressed`) only reacts to clicks, and swayminimal does the same: click toggles, right click opens the control center.
- `hypr/config/windowrules.lua` has `idle_inhibit` rules, but hyprminimal runs no idle daemon, so they never do anything. See P2.
- The hotspot helper calls `nft`, but `packages.txt` never lists `nftables`. swayminimal lists it.

---

## 1. Keybindings (from `hypr/config/keybind.lua`, `inputs.lua`)

All live in one file, `sway/keybinds` (included by `sway/config`, edited by Settings → Keybinds).
`$msg` = `swayminimal-msg`. Mod = `Mod4` (Super).

| ✓ | Key | Does | hyprminimal | swayminimal | Status |
|---|---|---|---|---|---|
| [x] | Super+Space | Terminal | `exec_cmd(kitty)` | `bindsym $mod+space exec kitty` | same |
| [x] | Super+Return | Terminal | same | `bindsym $mod+Return exec kitty` | same |
| [x] | Super+C | Code editor | `code` | `exec code` | same |
| [x] | Super+E | File manager | `thunar` | `exec thunar` | same |
| [x] | Super+B | Browser | `firefox` | `exec firefox` | same |
| [x] | Super+R | Launcher | `hyprminimal-msg launcher` | `exec $msg launcher` | same |
| [x] | Super+S | Control center | `msg control-center` | `exec $msg control-center` | same |
| [x] | Super+I | Settings toggle | `msg settings` | `exec $msg settings` | same |
| [x] | Super+H | Keybinds editor | `msg cheatsheet` | `exec $msg cheatsheet` | same |
| [x] | Super+W | Network popup | `msg panel network` | `exec $msg panel network` | same |
| [x] | Super+D | Calendar popup | `msg panel calendar` | `exec $msg panel calendar` | same |
| [x] | Super+P | Battery popup | `msg panel battery` | `exec $msg panel battery` | same |
| [x] | Super+M | Show/hide bar | `msg bar` (waybar SIGUSR1 + save) | same script | same |
| [x] | Super+Escape | Session menu | `msg session` | `exec $msg session` | same |
| [x] | Super+L | Lock | `msg lock` | `exec $msg lock` | same (lock itself: P1) |
| [x] | Super+Q | Close window | `window.close()` | `kill` | same |
| [x] | Super+V | Toggle floating | `window.float toggle` | `floating toggle` | same |
| [x] | Super+F | Toggle fullscreen | `window.fullscreen()` | `fullscreen toggle` | same |
| [x] | Super+←/→/↑/↓ | Move focus | `focus direction` | `focus left/right/up/down` | same |
| [x] | Alt+Tab | Cycle windows | `cycle_next()` | `exec $msg wm cycle`: `wm.c` walks the workspace's windows (tiled + floating) in tree order and focuses the next one. Sway's own `focus next` only cycles siblings in one container. **live** | equiv |
| [x] | Super+Shift+←/→/↑/↓ | Resize by 30 px | `resize relative ±30` | `resize shrink/grow width/height 30 px` | same |
| [x] | Super+Shift+Ctrl+←/→/↑/↓ | Tiled: swap with neighbour. Floating: nudge 30 px | `Scripts/move-or-swap.sh` (hyprctl + jq) | `move left/right/up/down 30 px`: sway moves a tiled window in the layout and a floating one by 30 px. **The script goes away** | same |
| [x] | Super+X | Resize mode | `window.resize()` | `mode "resize"` (arrows resize 30 px, Esc/Return leave). waybar `sway/mode` shows the mode | equiv |
| [x] | Super+Left drag | Move window | `mouse:272 drag` | `floating_modifier $mod normal` | same |
| [x] | Super+Right drag | Resize window | `mouse:273 resize` | same line | same |
| [x] | Super+1…9, 0 | Workspace 1–10 | loop of `focus workspace i` | 10 explicit `workspace number N` lines. No loop in sway, so all 10 become **editable** in the editor | same |
| [x] | Super+Shift+1…0 | Move window to workspace 1–10 | loop | 10 explicit `move container to workspace number N` | same |
| [x] | Super+Ctrl+→ / ← | Next / previous workspace (`r+1`/`r-1`: by number, creates empty ones) | `focus workspace r±1` | `exec $msg wm workspace:+1/-1`: `wm.c` computes current number ±1 (sway's `workspace next` would skip empty numbers). **live** | equiv |
| [x] | Super+Ctrl+↓ | First empty workspace | `focus workspace empty` | `exec $msg wm workspace:empty`: `wm.c` picks the lowest unused number. **live** | equiv |
| [x] | Super+Ctrl+Alt+→ / ← | Move window to next / previous workspace | `window.move r±1` | `exec $msg wm move:+1/-1` (`wm.c`). **live** | equiv |
| [x] | Super+Tab, Super+Ctrl+Tab | Next workspace on this monitor (occupied ones first, wraps, debounced 250 ms) | `Scripts/workspace.sh` (hyprctl + jq) | `exec $msg wm workspace:next-on-output`: same rules in `wm.c` (`get_workspaces`). The workspace-rule branch is dropped: sway has no per-monitor workspace rules unless you write `workspace N output X`; without them the next free number is opened on this monitor. **live** | equiv |
| [x] | Super+Shift+Tab | Previous workspace on this monitor | `focus workspace m-1` | `workspace prev_on_output` | same |
| [x] | Super+Scroll down / up | Next / previous existing workspace | `e+1` / `e-1` | `bindsym --whole-window $mod+button5 workspace next` / `button4 prev` | same |
| [x] | 3-finger swipe | Switch workspace | gesture `3, horizontal, workspace` | `bindgesture swipe:3:left workspace next` / `right prev` | same |
| [x] | 3-finger pinch in / out | Tile / float window | gesture `pinchin float tile` / `pinchout float float` | `bindgesture pinch:3:inward floating disable` / `outward floating enable` | same |
| [x] | Print | Screenshot region | `hyprshot -m region` | `scripts/screenshot.sh region` (P6) | equiv |
| [x] | Super+Print | Screenshot a window | `hyprshot -m window` | `screenshot.sh window`: slurp over the visible windows' rects from `panels --rects` (`wm.c`, no jq). **live** | equiv |
| [x] | Alt+Print | Screenshot a monitor (pick) | `hyprshot -m output` | `screenshot.sh output` (`slurp -o`) | equiv |
| [x] | Shift+Print | Active monitor, instantly | `hyprshot -m output -m active` | `screenshot.sh active` (`grim -o`, the focused output from `panels --output`). **live** | equiv |
| [x] | Super+A | Region, then annotate | `Scripts/satty.sh` | `screenshot.sh annotate` (P6) | equiv |
| [x] | Play / Next / Previous | Media | `locked` binds → `msg media …` | `bindsym --locked XF86Audio… exec $msg media …` | same |
| [x] | Volume ± (hold accelerates 1→2→3→5 %) | Volume with OSD | `repeating` + `Scripts/accel-step.sh` | `bindsym --locked` (sway repeats bindings on key repeat by default) + `scripts/accel-step.sh` (copied, path fixed) | same |
| [x] | Mute | Mute toggle | `msg volume mute` | same | same |
| [x] | Brightness ± (hold accelerates) | Brightness with OSD | `accel-step.sh brightness` | same | same |

## 2. Input, outputs, windows (from `inputs.lua`, `monitors.lua`, `hyprland.lua`, `theme.lua`, `windowrules.lua`, `animations.lua`)

| ✓ | Behaviour | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Keyboard `us`, numlock on, repeat 250 ms / 35 Hz | `input` block | `input type:keyboard { xkb_layout us; xkb_numlock enabled; repeat_delay 250; repeat_rate 35 }` | same |
| [x] | Touchpad: natural scroll, disable while typing, scroll ×0.5, no clickfinger | `touchpad` block | `input type:touchpad { natural_scroll enabled; dwt enabled; scroll_factor 0.5; click_method button_areas }` | same |
| [x] | Focus follows mouse | `follow_mouse = 1` | `focus_follows_mouse yes` | same |
| [x] | Every monitor preferred mode, auto position, scale 1.25 | `hl.monitor` | `output * scale 1.25` plus `include ~/.config/sway/outputs` (what nwg-displays writes for sway) | same |
| [x] | Tiling layout: dwindle (new window splits the focused one along its longer side), preserve split | `layout = dwindle` | `wm.c`: on `window` focus/new events, sets `splith`/`splitv` on the focused container from its width/height. No extra process. **live** | equiv |
| [x] | Gaps 0, border 1 px, rounding 0 | `theme.lua` | `gaps inner 0; gaps outer 0; default_border pixel 1; default_floating_border pixel 1` | same |
| [x] | Border colours follow the theme (active, inactive, group/tab, urgent) | generated `hypr-theme.lua` | generated `.generated/sway-theme`: `client.focused`, `client.focused_inactive`, `client.unfocused`, `client.urgent` (tabbed/stacked title bars = Hyprland groups), `include`d by `sway/config`, applied with `reload` | equiv |
| [x] | Desktop colour when nothing draws the background | `misc.background_color` | the desktop layer of `panels` draws the theme colour (§6.7), so sway's `output bg` (which needs swaybg) isn't used: **one package fewer**. Until panels is up at login sway shows black | equiv |
| [x] | No animations, blur, shadows, opacity | `animations.lua`, `theme.lua` | sway has none of these: nothing to configure | same |
| [x] | Resize floating windows by their border | `resize_on_border` | built into sway | same |
| [x] | Ignore apps' maximize requests (kitty tiles) | `suppress_event = maximize` | sway never maximizes tiled windows | same |
| [x] | Float rules: pavucontrol 1100×620, blueman 700×450, nwg-displays, polkit agent, "File Operation Progress" 600×50, Open/Save/All Files 900×600 centred | `window_rule` | `for_window [app_id=…] floating enable, resize set W H, move position center` (and `[title=…]`) | same |
| [x] | Picture-in-picture: float, pinned, 25 % size at 73 %/72 % | tag rule | `for_window [title="^[Pp]icture[- ]?[Ii]n[- ]?[Pp]icture"] floating enable, sticky enable, resize set 25 ppt 25 ppt, move position 73 ppt 72 ppt` (`keep_aspect_ratio` has no sway equivalent: the size is set once) | equiv |
| [x] | Floating windows snap to edges while dragged | `general.snap.enabled` | sway has no snapping and IPC has no drag events | **decided** P13 |
| [x] | XWayland apps not blurry on scaled screens | `xwayland.force_zero_scaling` | sway has no equivalent: XWayland apps are upscaled | **decided** P13 |
| [x] | Idle inhibit for fullscreen video/browsers | `idle_inhibit = fullscreen` | dead in the reference (no idle daemon) | **decided** P2 |
| [x] | Locker crash: the session stays locked and a new locker takes over | `misc.allow_session_lock_restore` | sway keeps the session locked when the locker dies and accepts a new one. `msg lock` keeps its restart loop | same |
| [x] | Hyprland logo, splash, ANR pings | `misc.*` | Hyprland-only: nothing to carry over | same |
| [x] | Bar re-stacked under fullscreen windows after it restarts | `refullscreen_after_bar` (Hyprland 0.57 quirk) | sway hides the `top` layer under fullscreen windows: **workaround dropped** | same |

## 3. Session startup and environment (`startup.lua`)

| ✓ | Behaviour | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Session env: `XDG_CURRENT_DESKTOP`, `XDG_SESSION_TYPE/DESKTOP`, Qt wayland + qt6ct, Electron ozone hint, `MOZ_ENABLE_WAYLAND`, cursor Adwaita 24, NVIDIA vars when its driver is loaded | `hl.env` | `bin/swayminimal-session`: exports them, then `exec sway` (`--unsupported-gpu` when the NVIDIA driver is loaded). Started by the greeter or the tty1 autostart. `XDG_CURRENT_DESKTOP=sway`. Cursor also set with `seat * xcursor_theme Adwaita 24` | equiv |
| [x] | `dbus-update-activation-environment --systemd --all` | exec-once | `exec` line in `sway/config` | same |
| [x] | Polkit agent | `hyprpolkitagent` | polkit-gnome agent, started by `swayminimal start` | **decided** P8 |
| [x] | Keyring | `gnome-keyring-daemon --start --components=secrets` | same `exec` | same |
| [x] | Icon theme Papirus-Dark, cursor Adwaita (gsettings) | exec-once | same `exec` lines | same |
| [x] | Clipboard survives the app closing | `wl-clip-persist --clipboard regular` | **dropped** on your request (lighter, not packaged everywhere): copied text vanishes when its app closes, as in plain sway | dropped (P9) |
| [x] | Start the shell at login | exec-once `hyprminimal start` | `exec swayminimal start` (sway `exec` runs once, not on `reload`) | same |
| [x] | Desktop portals | xdg-desktop-portal-hyprland + -gtk | xdg-desktop-portal-wlr (screen sharing) + -gtk | equiv |

## 4. The `swayminimal` command (`bin/hyprminimal`)

| ✓ | Feature | swayminimal | Status |
|---|---|---|---|
| [x] | `start` / `stop` / `restart` / `respawn waybar\|panels` / `build` / `status` / `help` | same commands, same behaviour | same |
| [x] | Builds `helpers/*.c` (with `helpers/NAME/`) when the source is newer, `// pkg-config:` first line, old binary kept on failure, `helpers-build.log` | same, with `-O2 -Wall -Wextra` | same |
| [x] | Logs `$XDG_RUNTIME_DIR/swayminimal/*.log`, previous run kept as `NAME.log.1` | same | same |
| [x] | Watchdog: event-driven (`waitpids`, pidfd), restarts a dead part, notifies with the reason or the signal from coredumpctl, gives up after 3 crashes in 60 s | same (`helpers/waitpids.c` copied as-is) | same |
| [x] | Last working config per part (`.generated/good/`), falls back to it on a crash with new settings, red error | same | same |
| [x] | Bar error pill (`custom/errors`, `scripts/errors.sh`, signal 9), click opens Settings on that part's page | same | same |
| [x] | Render on start only when `settings.json` or a repo file changed (`.applied` stamp), `*_FORCE_APPLY=1` | same, `SWAYMINIMAL_FORCE_APPLY` | same |
| [x] | Notification daemon is ours: mask swaync's user unit | same | same |
| [x] | `playerctld daemon` (one current player) | **gone**: `helpers/panels/mpris.c` follows MPRIS players on D-Bus (the most recently active is current, like playerctld), shared by panels and the bar capsule. No playerctl package, no extra process | equiv |
| [x] | Night light restored on start | `hyprsunset -t T` | **removed** on your request: no night light package or process; set one up yourself if you want it (GUIDE §2 Night light) | removed (P5) |
| [x] | Startup commands once per compositor session (survives restart, re-runs after log out / in) | marker = `HYPRLAND_INSTANCE_SIGNATURE` | marker = `$SWAYSOCK` (unique per sway instance) | equiv |
| [x] | Bluetooth off at every login | `bluetoothctl power off` in `run_startup` | `busctl` sets BlueZ `Adapter1.Powered` (systemd's tool: no bluez-utils) | equiv |
| [x] | Caffeine pid cleaned on stop | same | same | same |
| [x] | `status`: active flag, every process with PSS, the total, errors, missing packages | `pacman -T` | binaries with `command -v` (also `/usr/sbin`), libraries with `pkg-config --exists`, PAM's header, sway ≥ 1.10; then says to run `install.sh` again (installs only what is missing) | equiv |
| [x] | Kill old daemons (swaync, swayosd, swaybg) on start | upgrade path from older hyprminimal | not carried over: swayminimal never ran them | same |

## 5. `swayminimal-msg` actions (`bin/hyprminimal-msg`)

| ✓ | Action | swayminimal | Status |
|---|---|---|---|
| [x] | `launcher`, `session`, `control-center`, `panel KIND`, `panel-close`, `settings`, `settings-close`, `cheatsheet`, `errors`, `bar` | same (D-Bus `org.gtk.Actions` on `dev.swayminimal.Panels`; starts panels when not running) | same |
| [x] | `lock`: one supervisor, restarts the locker until it exits 0 (unlocked) | same loop around the locker (P1) | same |
| [x] | `media toggle\|next\|previous` | forwarded to panels (`mpris.c`): no playerctl | equiv |
| [x] | `volume ±N\|mute` (OSD; wpctl fallback), `brightness ±N` (OSD, logind) | same | same |
| [x] | `dnd on\|off\|toggle` | same | same |
| [x] | `caffeine`, `caffeine-state` (`systemd-inhibit idle:sleep:handle-lid-switch`) | same | same |
| [x] | `nightlight`, `nightlight-state` | removed with night light | removed (P5) |
| [x] | `bluetooth on\|off`, `bluetooth-state` | `busctl` on BlueZ D-Bus instead of `bluetoothctl` | equiv |
| [x] | new: `wm cycle`, `wm workspace:+1\|-1\|empty\|next-on-output`, `wm move:+1\|-1` | forwarded to panels (`wm.c`), see §1 | equiv |

## 6. Panels program (`helpers/panels.c` + `helpers/panels/`)

One resident GTK4 + gtk4-layer-shell program, software rendering, same CSS. All compositor IPC goes through **`helpers/panels/wm.c`**: sway IPC on `$SWAYSOCK` (i3-ipc header + json-glib), commands, `get_tree`/`get_workspaces`/`get_outputs`, subscription to `workspace` and `window` events, no child processes.

### 6.1 Bar popups

| ✓ | Feature | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Popups are layer surfaces (`*-panel` namespace), overlay layer, exclusive keyboard, under the bar on the right (calendar centred), Esc closes, width in em fitted to the monitor | gtk4-layer-shell | same | same |
| [x] | Free room on the monitor (minus the bar) | `hyprctl monitors` `reserved` | `wm.c`: focused workspace `rect` from `get_workspaces` (sway's usable area). **live** | equiv |
| [x] | Click outside a popup closes it; clicks on the bar don't | Hyprland Lua `non_consuming` mouse binds | P3. **live** | **decided** |
| [x] | Calendar: time with seconds ticking on the second, long date, month calendar on today | GTK | same | same |
| [x] | Battery: icon, %, state, level bar, time left / power draw / health / cycles (sysfs, UPower fallback), power modes S/B/P (power-profiles-daemon D-Bus, legacy name too), R refresh with "• • •" | GTK + D-Bus | same | same |
| [x] | Network: SSID or wired name, signal %+quality+band+security, Wi-Fi switch (W), live ↓/↑ speed tiles, password hidden/eye/copy, hotspot card (H) with device count and errors, IP + gateway, "Wi-Fi networks" (N), "Network settings…" | nmcli in worker threads | same | same |
| [x] | Wi-Fi networks list: cached list then a fresh scan, R rescan, W radio, saved/connected tags, lock icon, inline password for new secured networks (to nmcli on stdin), status line | same | same | same |
| [x] | System: host, uptime, CPU (two samples, gliding bars), hottest CPU sensor, memory, disk `/`, battery | /proc, /sys | same | same |
| [x] | Clock click strip: invisible layer over date + clock per monitor, click toggles the calendar on that monitor, right click opens the control center, size from `.generated/clock_zone.json`, none while the bar is hidden | layer surface | same | same |

### 6.2 Launcher (Super+R)

| ✓ | Feature | Status |
|---|---|---|
| [x] | Numbered A–Z app list (numbers stable), 5 most recent pinned on top with a "recent" tag, 8 rows, filler rows keep the height | same |
| [x] | Search: name prefix, word start, substring, letters in order; number = exact app; ↑↓ Tab PgUp/PgDn, wheel/touchpad scroll by rows | same |
| [x] | Enter / click launches (`gio launch`, own session, without our `GSK_RENDERER`), recent list in `$XDG_STATE_HOME/swayminimal/launcher-recent` | same |
| [x] | `rm NAME` / `rm NUMBER` + Enter: `kitty --class swayminimal-remove` runs `scripts/remove-app.sh` (floating 820×520 centred via `for_window [app_id="swayminimal-remove"]`). Bare `rm` does nothing | same |
| [x] | Cache `~/.cache/swayminimal/launcher-apps`, rebuilt in a worker thread when an applications folder changes (inotify, debounced) | same |

### 6.3 Session menu (Super+Esc)

| ✓ | Feature | Status |
|---|---|---|
| [x] | Lock · Lock & Suspend · Reboot · Shut Down; keys 1–4, arrows/Tab + Enter/Space, last row red | same |

### 6.4 Control center (Super+S, bell, media capsule)

| ✓ | Feature | Status |
|---|---|---|
| [x] | [Wi-Fi \| ›] [System] tiles with live text (SSID · signal, CPU · RAM), worker thread | same |
| [x] | Toggles Bluetooth, Caffeine, Silent (Night Light removed, P5; Silent spans the second row); keys 1–6 in reading order | equiv |
| [x] | Lock / Reboot / Shut Down pills | same |
| [x] | Player card (`mpris.c`): art (local files), title, artist, prev / play-pause (K) / next | same |
| [x] | Notifications header "N notifications" (X expands/collapses), Clear all (C), list opens collapsed, grows to the bottom of the screen then scrolls | same |
| [x] | Closes (with the Wi-Fi list opened from it) on a workspace switch, a monitor focus change or a new window. **live** | **equiv**: `wm.c` subscribes to sway `workspace` (focus, which also fires on a monitor focus change) and `window` (`new`) events instead of Hyprland's socket2 |

### 6.5 Notifications (`notify.c`)

| ✓ | Feature | Status |
|---|---|---|
| [x] | Owns `org.freedesktop.Notifications` (replace/allow-replacement); capabilities body, markup, actions, icon-static, persistence | same |
| [x] | Popups: one layer window, column of cards, position from Settings, timeout with a 3 px countdown bar, critical stays, replaces in place, newest nearest the edge, never takes the keyboard | same |
| [x] | Cards: image-data / image-path / icon name / file icon (decoded once), summary, sanitized markup body, action buttons, click = default action + dismiss | same |
| [x] | History of 50, transient = popup only, `NotificationClosed` reasons, `ActionInvoked` | same |
| [x] | Bar bell: `$XDG_RUNTIME_DIR/swayminimal/notif.json` + `SIGRTMIN+8` only when the icon changes; right click toggles DND | same |
| [x] | Do not disturb: hides popups (critical too), kept across restarts | same |

### 6.6 OSD (`osd.c`)

| ✓ | Feature | Status |
|---|---|---|
| [x] | Volume (wpctl, capped 100 %, unmute on raise) and brightness (best backlight: firmware > platform > raw, set through logind), centred under the bar, icon + bar + value, muted style, click-through, hides after 1.5 s, one worker in key order | same |

### 6.7 Desktop background

| ✓ | Feature | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Background layer per monitor: theme colour, logo (rendered PNG, `™` removed), wordmark; live on theme/name/logo change | Arch glyph from Symbols Nerd Font | same, drawing the logo glyph of the running distro (`ID` from os-release: Arch, Debian, Ubuntu, Fedora, openSUSE; Arch-style generic Linux glyph otherwise). On Arch it is identical | equiv (P10) |

### 6.8 Media capsule (`helpers/media.c`)

| ✓ | Feature | Status |
|---|---|---|
| [x] | `mpris.c` over D-Bus (no playerctld), title cut at 26, equalizer frame classes f0–f3 at 3 fps while playing, paused row, hidden when stopped; middle click play/pause, scroll next/previous, click control center | equiv |

## 7. Settings app (Super+I)

| ✓ | Feature | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Window of the resident program, floating, centred, `min(1280, 92 % of monitor) × min(860, 90 %)` | window rule with expressions | the program's app id is `dev.swayminimal.Panels` (`for_window … floating enable`); `wm.c` finds Settings by its pid and title and sends `resize set` + `move position center`, computed from the output when it maps | equiv |
| [x] | Close parks it (instant next time); Super+I shows it here or hides it if it's on the current workspace; Esc closes (dialog first, then a search with text) | `special:` workspace | sway scratchpad: `move scratchpad` / `[con_id=N] scratchpad show` (through `wm.c`). **live** | equiv |
| [x] | Click outside closes Settings (not in its own dialogs, the bar or our popups) | Lua click hook | P4: the catcher layer with holes over every visible floating window (Settings, its dialogs, file pickers; from `wm.c`), reshaped when the pointer comes back over it; off while Settings is on another workspace. That click is used up. **live** | equiv |
| [x] | Nudge the cursor so the wheel works without moving the mouse | `wake_pointer` (Hyprland quirk) | **dropped**: sway sends pointer enter to a window mapped under the cursor. **live** | same |
| [x] | Sidebar with type-to-search (words), lazily built pages, remembers the last page, toasts, in-window dialogs, "not running" banner with Start, red error banner with Retry / Apply again | GTK | same | same |
| [x] | `swayminimal-settings [--page NAME] [--apply] [--toggle-bar]` | same | same | same |
| [x] | **General**: theme (Charcoal, Hygge, Spruce, Fjord, Tokyo Night; radio + 4 swatches), desktop name (✓/Enter), logo switch, interface font (font dialog) | same | same | same |
| [x] | **Bar**: hide bar (synced with Super+M), text 11–24, icon 12–32, clock 11–32, weight 400–700, 24-hour, widgets left/centre/right (workspaces, date, clock, media, notifications, wifi, bluetooth, volume, tray with live app count, battery, network speed) | same | same (`workspaces` → `sway/workspaces`) | same |
| [x] | **Notifications**: position (6), show for 1–60 s, DND, test notification | same | same | same |
| [x] | **Startup**: add (Enter / +), pick a script (not executable → `sh`), per row: switch, editable command, ▶ run now (to `startup.log`), remove | same | same | same |
| [x] | **Network**: airplane mode; Wi-Fi switch, current network (signal, password show/copy/change, IP/gateway/DNS/MAC, auto-connect, disconnect, forget), nearby (top 5 + show all, connect, password), hidden network, saved out of range; Ethernet (every adapter, USB tethering); Hotspot (name, password + copy, band, connected devices, side-by-side via `scripts/hotspot-iface`); VPN & others (WireGuard, OpenVPN, mobile, Bluetooth tethering, PPPoE: switch, remove, import `.conf`/`.ovpn`); Advanced (name, priority, metered, IPv4/IPv6 method, addresses, gateway, DNS, auto DNS, MTU, MAC, hidden) | nmcli | same code. The OpenVPN plugin check uses the plugin's `.name` file under `/usr/lib/NetworkManager/VPN/` **or** `/usr/lib64/…` (Fedora, openSUSE) | same |
| [x] | **Night Light**: enabled, 2500–6500 K slider | hyprsunset | page **removed** on your request: no night light package or process; set one up yourself if you want it (GUIDE §2 Night light) | removed (P5) |
| [x] | **Keybinds**: see §8 | | | |
| [x] | **System**: restart/start swayminimal; open Audio (pavucontrol), Displays (nwg-displays), Bluetooth (blueman-manager), "not installed" toast | same | same; the three tools are **optional** (not installed by default): the toast names the package for this distro | equiv |
| [x] | **About**: versions; paths of `settings.json` and the keybind file | `pacman -Q hyprland waybar hyprlock` | `sway --version`, `waybar --version` (the lock screen is part of this repo). Paths: `settings.json`, `~/.config/sway/keybinds` | equiv |
| [x] | Each change: save `settings.json` (never over a broken file) → render `.generated/` → apply live, debounced 450 ms | same | same | same |
| [x] | Theme apply: bar restart, popups/Settings restyle live, kitty `SIGUSR1`, GTK/gsettings dark + font, window borders | `hyprctl reload` | `wm.c` sends `reload` (re-reads the generated `sway-theme` include) | equiv |
| [x] | Rendered files: waybar json/css (CSS battery, fixed widths, equalizer PNGs), clock zone, notify.conf, lock look (+ greeter copy), startup, theme, palette, kitty colours, compositor colours, panels.css, desktop logo + name | same (no nightlight file) | same; `hypr-theme.lua` → `sway-theme`, `hyprlock.conf` → lock look (P1) | equiv |
| [x] | Font change also re-renders the bar; GTK font for other apps | same | same | same |

## 8. Keybind editor (Settings → Keybinds, Super+H)

| ✓ | Feature | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | File | `~/.config/hypr/keybind.lua` (Lua, KEY table, loops) | `~/.config/sway/keybinds`: one `bindsym` per line (touchpad gestures stay in `sway/config`), a `# N. Section` comment starts a section, and a `# description` comment right above each line names it (sway allows no trailing comments) | equiv |
| [x] | List by section, search (name, keys, action, section), keycaps (Super, Ctrl, ←, Play, …), action summary ("Shell: launcher", "Run: …"), conflict warning icon | same | same; summary parses `exec $msg …` → "Shell: …", `exec …` → "Run: …", the rest is shown as the sway command | same |
| [x] | Edit dialog: description, keys (typed or ● record), preview keycaps, "Already used by", action; Remove | same | same (combo written as `$mod+Shift+r`, modifiers in a fixed order) | same |
| [x] | Add shortcut: keys, description, command → under a "Custom shortcuts" section | `hl.bind(..., exec_cmd)` | `bindsym <keys> exec <command>` | same |
| [x] | Remove = commented out with a marker (bring it back by uncommenting) | same | `# [removed in swayminimal settings] bindsym …` | same |
| [x] | Loop-defined binds read-only | Lua loops | **none**: sway has no loops, every line is editable | same |
| [x] | Save: backup → write → reload → roll back if the compositor reports an error; newest 10 backups kept | `hyprctl reload` + `configerrors` | backup to `~/.config/sway/.pre-swayminimal-backup/keybinds.<stamp>`, write, `sway -C -c ~/.config/sway/config` (validates the whole config with the new file); fail → restore + toast with sway's message; ok → `reload` via `wm.c`, and its reply's `success`/`error` is checked too | equiv |
| [x] | Reload from disk when the page is shown again (hand edits) | same | same | same |

## 9. Lock screen, greeter, idle, night light (removed)

| ✓ | Feature | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Lock look: theme colour, big clock `HH:MM` (bold, 120), date "Weekday, DD Month", 460×150 card with 1 px outline, "󰌾 user", 380×48 password field with dots, placeholder "Password…", fail text "$FAIL ($ATTEMPTS)" in red, Caps Lock colour, cursor hidden, empty input ignored | hyprlock + `hyprlock.conf` | `helpers/lock.c` + `helpers/lock/ui.c` + `lock.css` (P1); "Wrong password (N)"; one copy per monitor, new monitors covered while locked. **live** | equiv |
| [x] | Fingerprint unlock alongside the password | `auth { fingerprint:enabled }` | `lock.c` asks fprintd over D-Bus (GetDefaultDevice → Claim → VerifyStart): a match unlocks at any time, a miss shows "Fingerprint not recognised (N)" and scanning restarts; nothing happens without fprintd or a reader. No new package. **live** | equiv |
| [x] | Media/volume/brightness keys on the lock screen | `locked = true` | `bindsym --locked` | same |
| [x] | No idle daemon: the screen never locks, blanks or suspends by itself | none | none | **decided** P2 (your table asks for swayidle) |
| [x] | Greeter on tty1: greetd → bare sway (3-line config, replaces cage) → GTK4 program with the lock look; ↑/↓ or arrows switch users (uid 1000–59999, no nologin), last user remembered, "Logging in…", errors in the field, keyboard layout from the session's input config, `--test` preview | json-c, starts `start-hyprland` | no cage, no json-c: json-glib, starts `swayminimal-session`; layout read from `sway/config` `xkb_*` lines; same install/uninstall/status commands (`bin/swayminimal-greeter`). **live** | equiv |
| [x] | Greeter follows the theme (Settings rewrites its copy, owned by the user) | `/usr/local/share/hyprminimal-greeter/hyprlock.conf` | `/usr/local/share/swayminimal-greeter/lock.css` | equiv |
| [x] | Night light at a fixed temperature, on/off from tile, Settings and start | `hyprsunset -t T` | **removed** on your request: no night light package or process; set one up yourself if you want it (GUIDE §2 Night light) | removed (P5) |

## 10. Bar (waybar)

| ✓ | Feature | Status |
|---|---|---|
| [x] | Same layout: 45 px, margins 4, solid, radius 5, workspaces left, `DD.MM Day \|` + clock centre, media/bell/battery/speed right, error pill, optional wifi/bluetooth/volume/tray | same |
| [x] | Workspaces: outlined squares, active wider in the accent colour, urgent red; click switches | **equiv**: `sway/workspaces` (`format {name}`, `disable-scroll`). Hyprland's per-monitor `.active` is sway's `.visible` (the workspace shown on that bar's monitor), so the CSS uses `button.visible` |
| [x] | Mode indicator (resize mode) | **equiv**: `sway/mode`, always in the config, empty outside a mode. hyprminimal has none: needed because Super+X becomes a sway mode |
| [x] | No tooltips, clicks open panels; battery drawn in CSS with linen bolt; fixed-width speed and media | same |
| [x] | Super+M: SIGUSR1 + saved as `bar.hidden` (`start_hidden`) | same |

## 11. Theme, terminal, other apps

| ✓ | Feature | Status |
|---|---|---|
| [x] | 5 dark themes as colour roles; repo files written in Tokyo Night colours and recoloured role by role (`themes.c`), one palette (`colors/palette.css`) | same |
| [x] | kitty: repo `defaults.conf` + `colors.conf` included from a user stub, generated colours, live reload | same |
| [x] | Fontconfig: Noto Sans / Serif / Sans Mono for the generic families | same |
| [x] | GTK dark: gsettings `color-scheme`, `gtk-theme` (adw-gtk3-dark when installed), fonts; `settings.ini` for GTK3/4 | same |
| [x] | Qt dark via qt6ct (`darker.conf`, Papirus-Dark, Fusion) | same |
| [x] | Firefox uses the portal file picker (user.js + system policy) | same (policy path also for `firefox-esr` on Debian: `/etc/firefox-esr/policies/`) |

## 12. Network extras

| ✓ | Feature | Status |
|---|---|---|
| [x] | Hotspot next to Wi-Fi: `scripts/hotspot-iface` (ap0, hostapd, dnsmasq, nftables masquerade), root-owned copy in `/usr/local/lib/swayminimal/`, polkit rule, validated input | same; the polkit rule allows group `wheel` **or** `sudo` (Debian/Ubuntu admins are in `sudo`) |
| [x] | NetworkManager takes over from systemd-networkd/iwd/dhcpcd/netctl at install | same (only the services that exist) |
| [x] | Bluetooth adapter starts off (`AutoEnable=false`) | same |

## 13. Installer, uninstaller, app removal

| ✓ | Feature | hyprminimal | swayminimal | Status |
|---|---|---|---|---|
| [x] | Distro detection | pacman only | `ID`/`ID_LIKE` from `/etc/os-release` → `packages/{arch,debian,fedora,opensuse}.txt`, installed with `pacman -S --needed` (no `-y`) / `apt-get install --no-upgrade` / `dnf install` / `zypper install`, and only names that aren't installed yet are passed: **never upgrades the system**. Names a release doesn't have are skipped with a warning. Arch with a stale package database (mirror files gone): stops and tells you to run `sudo pacman -Syu` yourself (a bare `-Sy` risks a partial upgrade). Unknown: prints the binaries and pkg-config libraries needed, exits | equiv |
| [x] | Options `--no-autostart`, `--tty-login`, `--no-gpu`, `-y`, `--reset-kitty`, reset | `--reset-hypr` | `--reset-sway` | same |
| [x] | GPU drivers | mesa/vulkan, intel, radeon, nvidia-open-dkms + headers | lines tagged `@gpu`/`@intel`/`@amd`/`@nvidia` in each `packages/*.txt`, picked by `lspci`. Arch: same as hyprminimal. Debian/Ubuntu, Fedora, openSUSE: mesa (+ Intel media driver); NVIDIA's driver is outside their main repos, so the installer says how to get it, and `swayminimal-session` adds `--unsupported-gpu` when it is loaded | **decided** P11 |
| [x] | sudo keep-alive, steps, colours, refuses root | same | same | same |
| [x] | Links `~/.local/share/swayminimal` → repo, `~/.local/bin/swayminimal*` | same | same | same |
| [x] | Compositor config: installs to `~/.config/sway` with a `.swayminimal` marker, backs up an existing one to `~/.config/sway.pre-swayminimal-<date>`, keeps your edits on reinstall | same | same | same |
| [x] | kitty, fontconfig, GTK, Qt, Firefox, services, Bluetooth, hotspot helper, greeter or tty1 autostart, DM warning, offer to start now | same | same; "start now" when `$SWAYSOCK` is set | same |
| [x] | Uninstall: lists, asks once, undoes everything; `--packages`, `--purge`, `-y` | `--restore` opt-in | restores the previous `~/.config/sway` from its backup **by default** (as you asked); `--purge` deletes the repo; `--packages` removes exactly what `install.sh` installed (it keeps a list; nothing that was there before), with the native tool, which lists them and asks | equiv |
| [x] | Version floor: sway ≥ 1.10, gtk4-layer-shell ≥ 1.1 (session lock); checked at build and in `status` | none | same floor on every distro | equiv |
| [x] | `scripts/remove-app.sh`: owner package, confirm, remove with unneeded deps, clean cache, offer to delete leftover folders; Flatpak `--delete-data` | `pacman -Qoq`, `-Rns`, `-Sc` | owner: `pacman -Qoq` / `dpkg -S` / `rpm -qf` (Fedora, openSUSE); remove: `pacman -Rns` + `-Sc` / `apt-get purge --autoremove` + `apt-get autoclean` / `dnf remove` + `dnf clean packages` / `zypper remove --clean-deps` + `zypper clean` (one table in `scripts/distro.sh`); Flatpak unchanged | equiv |

## 14. Your shell tools and helix (from `jasurlive/linux/.bashrc`, `linux/helix/`)

Not part of hyprminimal: added on your request, installed with everything else (own block in each `packages/*.txt`).

| ✓ | Tool | Used by | Status |
|---|---|---|---|
| [x] | zoxide | `eval "$(zoxide init bash)"`, `cd` falls back to `z` | new |
| [x] | helix + your config | `hx()`. `helix/config.toml` + `helix/ignore` copied into this repo, linked to `~/.config/helix/` by the installer (existing files backed up, restored by uninstall). Clipboard keys use wl-clipboard (already in) | new |
| [x] | zip, unzip, bsdtar | `zp`, `uz` | new |
| [x] | git, github-cli, openssh | `git_branch`, `gitclone`, `gpr`, `gpull`, `gstatus`, `sshcopy` | new |
| [x] | curl, python3 | `scannetw`, `cc` | new |
| [x] | upower, procps (`watch`) | `batterylive`, `batteryrep` | new |
| [x] | dosfstools, ntfs-3g / ntfsprogs, parted | `usb format` | new |
| [x] | librsvg (`rsvg-convert`) | `icat` SVG thumbnails | new |
| [x] | aircrack-ng, wireshark-cli (`editcap`), hcxtools, hashcat | Alt+1…9 readline binds, `airon`/`airoff` | new |
| [x] | not installed | `code` (VS Code, not in every official repo), `Telegram` (same), `nwg-displays` (optional, §7) | note |

The `.bashrc` stays in `jasurlive`. Its `edithypr`, `scale1`, `scale2` aliases point at Hyprland files; on sway they would edit `~/.config/sway/config`.

---

## Decisions

You approved the recommendations and asked for three cuts.

| # | Decision |
|---|---|
| P1 | (a) own locker `helpers/lock.c` (GTK4 session lock + PAM, fingerprint through fprintd's D-Bus API) sharing `helpers/lock/ui.c` with the greeter: a small binary that runs only while locked; `msg lock` restarts it if it crashes |
| P2 | no idle daemon, `idle_inhibit` rules dropped |
| P3, P4 | catcher layer for click-outside (P4: with holes over the floating windows) |
| P5 | night light **removed** on your request (was: wlsunset at a fixed temperature). One package fewer and no Settings page, tile or `msg` actions; GUIDE shows how to run wlsunset or gammastep yourself |
| P6 | `scripts/screenshot.sh`: grim + slurp, window rects from `panels --rects` (no jq), notification via `busctl` (no libnotify), annotate with satty |
| P7 | Symbols Nerd Font file shipped in `fonts/` for every distro |
| P8 | polkit-gnome, path searched by `swayminimal start` |
| P9 | wl-clip-persist dropped |
| P10 | distro logo glyph |
| P11 | NVIDIA as proposed |
| P12 | `workspace` + `window` events only |
| P13 | snapping and XWayland zero scaling listed in GUIDE as sway differences |
| cuts | playerctl → `mpris.c`; cage → bare sway; jq → `panels --rects`; libnotify, bluez-utils → `busctl`; pavucontrol, blueman, nwg-displays optional |

The original proposals, for reference:


**P1. Lock screen.** swaylock can't draw the clock, the date, the user card or the "$FAIL ($ATTEMPTS)" text; it only offers a ring. swaylock-effects is not in the official repos. Options:
- **(a, recommended)** Own locker `helpers/lock.c`: GTK4 + gtk4-layer-shell's session-lock API (ext-session-lock-v1, which sway supports) + PAM. It reuses the greeter's UI file, so the lock look is defined **once** (`lockscreen/ui.c` + `lockscreen/lock.css`, themed by Settings) for both the lock screen and the login screen. Exact parity. Cost: `libpam` headers on every distro, and **gtk4-layer-shell ≥ 1.1** (the release that added session lock). Fingerprint: through PAM, so it works where the distro's PAM stack has `pam_fprintd`, but password and fingerprint are not tried at the same time the way hyprlock does it.
- (b) swaylock, coloured from the palette. Smaller, but the layout differs (no clock, date or card), and there's no fingerprint.

**P2. Idle.** hyprminimal has no idle daemon on purpose (GUIDE §2 Lock Screen). For parity I'd add **no swayidle** and drop the `idle_inhibit` rules, which do nothing. If you want auto-lock, that's a new feature (swayidle + `inhibit_idle fullscreen` rules + a Settings → Lock Screen timeout); say so and I'll add it as such.

**P3. Click outside a popup.** Sway can't pass a click on to a window and tell us about it at the same time. Proposal: while a popup is open, a transparent full-screen layer under it (exclusive zone 0, so the bar's area stays clickable) catches the click and closes the popup. Difference: that click is used up, so you click once more on the window.

**P4. Click outside Settings.** Same catcher, with its input region cut out over Settings and its dialogs (rects from `wm.c`), so Settings itself stays usable. Same difference as P3. The alternative, hiding Settings when it loses focus, would also hide it when the mouse merely hovers another window, because focus follows the mouse.

**P5. Night light.** wlsunset has no "fixed temperature" flag. Plan: `wlsunset -t T -T T+1 -S 00:00 -s 00:01 -d 1` keeps the night temperature all day. I'll verify it at step 4. If it doesn't hold, the fallback is `gammastep -O T`, which is in all four repos.

**P6. Screenshots.** hyprshot calls `hyprctl` and isn't packaged outside Arch. `scripts/screenshot.sh` does the same with grim + slurp + `swaymsg -t get_tree` + jq: saves to `~/Pictures/Screenshots`, copies to the clipboard (`wl-copy`) and sends a notification with the file, like hyprshot. For annotation, satty may be missing on Debian/Ubuntu (unverified). Options: satty where packaged with swappy elsewhere (two paths), or **swappy everywhere** (one path, a different editor UI). I recommend satty if all four repos have it, else swappy everywhere.

**P7. Symbols Nerd Font.** Bar, popups, greeter and the desktop logo need it. Arch (`ttf-nerd-fonts-symbols`) and openSUSE (`symbols-only-nerd-fonts`) package it. I believe Debian/Ubuntu and Fedora don't. Smallest solution with the same look everywhere: ship the single `SymbolsNerdFontMono-Regular.ttf` (MIT/OFL, about 2.4 MB) in `fonts/` and link it into `~/.local/share/fonts` on **every** distro, so there's one mechanism and the same glyph version. The alternative is the package where it exists and the vendored file elsewhere.

**P8. Polkit agent.** There's no cross-desktop agent with one name and path everywhere. polkit-gnome is packaged on all four (Debian: `policykit-1-gnome` / `polkit-gnome`?) but installs to a different path on each (`/usr/lib/polkit-gnome/`, `/usr/libexec/`, `/usr/lib/policykit-1-gnome/`). `swayminimal start` would try those paths in order. Alternative: our own agent in panels (libpolkit-agent-1, a password popup in the same look): exact look, more code.

**P9. Clipboard persistence (`wl-clip-persist`).** I believe only Arch and openSUSE package it. Options: install it where packaged, and `status` says the feature is missing elsewhere; or implement it in panels with wlr-data-control (wayland-client + protocol code: a new dependency and real code). I recommend the first.

**P10. Desktop logo.** On non-Arch systems an Arch logo would be wrong, so I'd draw the distro's own Nerd Font glyph (`ID` → glyph table in `render.c`). Arch is unchanged. Setting text: "Logo: your distribution's logo".

**P11. NVIDIA.** The proprietary driver isn't in the official Fedora/openSUSE repos (RPM Fusion / NVIDIA's own repo). The installer installs mesa, says how to get the driver there, and starts sway with `--unsupported-gpu` when the driver is loaded.

**P12. Output events.** Your table lists an `output` subscription in `wm.c`. GDK already reports monitor changes to panels (`items-changed`), so subscribing would duplicate it. I'd subscribe to `workspace` and `window` only.

**P13. Snapping and XWayland zero scaling.** Sway has neither, and IPC can't add them (no drag events, no XWayland scale knob). I see no way to keep these two except patching sway. Proposal: list them in GUIDE as the two sway differences.

---

## File tree

```
swayminimal/
├── README.md  GUIDE.md  KEYBINDINGS.md  PARITY.md
├── install.sh  uninstall.sh  .gitignore            # .generated/, settings.json
├── packages/arch.txt  debian.txt  fedora.txt  opensuse.txt
├── bin/
│   ├── swayminimal            # start|stop|restart|respawn|status|build, watchdog
│   ├── swayminimal-msg        # keybind / bar actions
│   ├── swayminimal-settings   # open Settings, --apply, --toggle-bar
│   ├── swayminimal-session    # env + exec sway (greeter / tty1)
│   └── swayminimal-greeter    # install|uninstall|status
├── sway/
│   ├── config                 # input, output, look, rules, modes, startup; includes keybinds + .generated/sway-theme
│   └── keybinds               # every bindsym (the editor's file)
├── helpers/
│   ├── panels.c               # popups, launcher, session menu, desktop, click strip, catcher, app
│   ├── panels/
│   │   ├── wm.c               # the only compositor IPC: sway socket, commands, queries, events, dwindle, cycle, workspace math
│   │   ├── control.c  notify.c  osd.c
│   │   └── settings/ app.c ui.c window.c themes.c render.c keybinds.c keybinds_page.c network_page.c nm.c
│   │   └── mpris.c            # current media player (shared with media.c)
│   ├── lock.c                 # session lock + PAM
│   ├── greeter.c              # greetd login screen (json-glib)
│   ├── lock/ui.c  lock.css    # the lock look, shared by lock.c and greeter.c
│   └── media.c  waitpids.c
├── helix/config.toml  ignore  # your helix settings
├── settings/panels.css
├── colors/palette.css
├── waybar/config.jsonc  style.css
├── kitty/kitty.conf  defaults.conf  colors.conf
├── fontconfig/50-swayminimal.conf
├── fonts/SymbolsNerdFont-Regular.ttf  LICENSE   # P7
└── scripts/accel-step.sh  screenshot.sh  errors.sh  remove-app.sh  hotspot-iface
```

Gone compared with hyprminimal: `hypr/` (Lua config, layerrules, `move-or-swap.sh`, `workspace.sh`, `satty.sh`), `hyprlock/`, `greeter/`, json-c, cage.

---

## Dependencies per distro

One list per distribution, the only place package names live: [`packages/arch.txt`](packages/arch.txt),
[`debian.txt`](packages/debian.txt), [`fedora.txt`](packages/fedora.txt), [`opensuse.txt`](packages/opensuse.txt).
Each has the same blocks in the same order: desktop, build, session plumbing, audio, network/Bluetooth/power,
screenshots, default apps, look, GPU (`@gpu`/`@intel`/`@amd`/`@nvidia`), optional tools (`@optional`), your tools (§14).
Targets: Arch, Debian 13 / Ubuntu 24.10+, Fedora 41+, openSUSE Tumbleweed. Floor: sway 1.10, gtk4-layer-shell 1.1.
Install never upgrades the system (§13).

Verified: every name in `arch.txt` exists in Arch's official repos (`pacman -Slq`), and the ones already installed
here were skipped by `not_installed`. The Debian, Fedora and openSUSE names can't be checked from this machine;
`install.sh` checks them itself before installing (`apt-cache policy` / `dnf repoquery` / `zypper info`) and skips,
with a warning, any name a release doesn't have, so one wrong name never blocks the rest. Names most likely to be
missing on some releases: `satty`, `helix`, `adw-gtk3`, `hcxtools`, `hashcat`.

Removed compared with hyprminimal: hyprland, hyprlock, hyprsunset, hyprshot, hyprpolkitagent, cage, json-c, jq,
libnotify, playerctl, bluez-utils, wl-clip-persist, hyprsunset/wlsunset (night light removed), ttf-nerd-fonts-symbols, and swaybg is never needed; by default
also pavucontrol, blueman, nwg-displays (optional: Settings → System names the package when one is missing).
Running processes: sway, waybar, panels, media, the watchdog (asleep in the kernel); the lock screen only while
locked. hyprminimal also ran hyprland's helpers, playerctld, wl-clip-persist and hyprsunset.

`status` checks programs (`NEED_BINS` in `scripts/distro.sh`: the desktop's and your tools) with `command -v`,
libraries (`gtk4 gtk4-layer-shell-0 >= 1.1 json-glib-1.0 gio-unix-2.0`) with `pkg-config --exists`, PAM's header,
and sway ≥ 1.10, never with a package manager.
