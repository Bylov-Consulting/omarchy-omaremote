# OmaRemote

**A keyboard-driven Remote Desktop (RDP) client for [Omarchy](https://omarchy.org), built on FreeRDP.**

![OmaRemote listing three Remote Desktop servers, one of them connected](docs/images/servers.png)

OmaRemote keeps your Windows and other RDP servers in one list that looks and
feels like the rest of Omarchy. Pick a server, press Enter, and the remote
desktop opens in a borderless FreeRDP window that Hyprland tiles like any
other. Passwords stay in your desktop keyring, never on disk.

It's a small, native Qt Quick app, built the way Omarchy's own apps (Omacut,
Hype, Monologue) are: one window, one job, keyboard first, following the
desktop theme live.

## Why

Remmina and other general-purpose clients work, but they're GTK apps with
their own look, many tabs of settings and their own password storage.
OmaRemote does less, on purpose:

- **Looks native.** It follows your Omarchy theme's palette, light or dark
  mode, the system monospace font, Hyprland's window rounding, and Omarchy's
  language setting, and updates live when you change them.
- **Keyboard first.** `n` adds a server, `Enter` connects, `?` shows every
  shortcut.
- **Secure by default.** Passwords live in the keyring and are tied to their
  host, never appear on a command line, legacy RDP security is refused, and
  certificates are checked. See [SECURITY.md](SECURITY.md).
- **Explains failures.** A wrong password brings the sign-in prompt back;
  an unreachable server, a locked account or an expired password each get a
  plain sentence instead of an exit code.

## Screenshots

| Adding a server | Signing in |
| --- | --- |
| ![The new server dialog with host, name, username, domain, password and three switches](docs/images/new-server.png) | ![The sign-in prompt with username, password and a remember checkbox](docs/images/sign-in.png) |

## Requirements

- **Omarchy** (Arch Linux with Hyprland). It runs on other Wayland desktops
  too, with a neutral dark theme, as long as a Secret Service keyring
  (GNOME Keyring or KWallet) is running.
- **FreeRDP 3** (`sdl-freerdp3`) and **libsecret** (`secret-tool`). The
  package pulls both in.
- Qt 6 (base, declarative, wayland), which Omarchy already has.

Tested on Omarchy on Apple Silicon (aarch64) with FreeRDP 3.32 and Qt 6.12.
The PKGBUILD lists x86_64 too, but it hasn't been tested there yet.

## Install

```sh
git clone https://github.com/Bylov-Consulting/omarchy-omaremote.git
cd omarchy-omaremote
bin/install
```

`bin/install` builds the app and installs it as an Arch package (`makepkg -si`),
which installs any missing dependencies. OmaRemote then appears in the app
launcher: press `Super + Space` and type "remote".

To remove it: `sudo pacman -R omaremote`. Your server list stays in
`~/.config/omaremote/`, and saved passwords stay in the keyring until you clear
them with `secret-tool clear application omaremote`.

## Use

1. Press `n`, enter the server's host (add `:port` if it isn't 3389), and
   optionally a name, username, domain and password. Save with `Enter`.
2. Press `Enter` to connect. Without a saved password, OmaRemote asks for
   one, and can remember it in the keyring.
3. The first time you connect, FreeRDP asks you to accept the server's
   certificate. It remembers your answer and warns you if it ever changes.
4. Close the session window (`Super + W`) or press `x` in OmaRemote to
   disconnect.

| Key | Action |
| --- | --- |
| `Enter` / `Space` | Connect, or bring an open session to the front |
| `↑` `↓` / `k` `j` | Move between servers |
| `n` | New server |
| `e` | Edit server |
| `d` / `Delete` | Delete server and its saved password |
| `x` | Disconnect the selected session |
| `Esc` | Dismiss a message |
| `?` | Show all shortcuts |
| `q` | Quit (asks first when sessions are open) |

The [user guide](docs/user-guide.md) covers server options, every error
message, Hyprland window rules for sessions, and troubleshooting.

## How it works

OmaRemote is a session manager, not an RDP implementation. It keeps the
server list, fetches the password from the keyring, and starts `sdl-freerdp3`
with the server's settings, handing it the arguments over a pipe. It then
watches the process and explains how the session ended. All the protocol
work (graphics, input, clipboard, drive sharing, certificates) is FreeRDP's.

See [docs/architecture.md](docs/architecture.md) for the details.

## Status and limitations

Version 0.1: it does its one job well against Windows servers, but it's
young. Not supported yet:

- Remote Desktop Gateway, `.rdp` file import, and SSH tunnels
- Choosing monitors or spanning several of them
- Per-server resolution, audio or printer settings (FreeRDP's defaults apply)

Sessions are child processes of OmaRemote, so quitting it (`q`) disconnects
them (it asks first). Closing its window (`Super + W`) while sessions are open
only hides it: the sessions keep running, launching OmaRemote again brings the
window back, and it quits by itself after the last session ends. FreeRDP's certificate prompt is FreeRDP's own window, so it
isn't themed.

## Documentation

- [User guide](docs/user-guide.md): options, errors, window rules, troubleshooting
- [Security](SECURITY.md): what's protected, how, and the limits
- [Architecture](docs/architecture.md): how the pieces fit together
- [Development](docs/development.md): building, testing, translating, releasing
- [AGENTS.md](AGENTS.md): a briefing for AI coding agents
- [Changelog](CHANGELOG.md)

## License

MIT. See [LICENSE](LICENSE). The theme-following, translation and app
structure follow Omacut and Monologue by David Heinemeier Hansson, also MIT.
