# OmaRemote

![OmaRemote listing three Remote Desktop servers, one connected](docs/screenshot.png)

OmaRemote keeps your Remote Desktop (RDP) servers in one keyboard-driven list
and opens them with FreeRDP. It follows your Omarchy theme, font, window
rounding and language live, and keeps passwords in the desktop keyring, never
on disk.

The session itself runs in FreeRDP's own borderless window (`sdl-freerdp3`),
which resizes the remote desktop as Hyprland tiles it. OmaRemote watches the
session and explains in plain words why it ended, such as a wrong password
(which brings the sign-in prompt back), an unreachable server, or a locked
account.

## Install

```sh
bin/install
```

That builds the app and installs it as an Arch package, so it shows up in
the Omarchy launcher (`Super + Space`, then type "remote"). It needs `freerdp`
and `libsecret`, which the package pulls in.

## Shortcuts

| Key | Action |
| --- | --- |
| `Enter` / `Space` | Connect, or bring an open session to the front |
| `↑` `↓` / `k` `j` | Move between servers |
| `n` | New server |
| `e` | Edit server |
| `d` / `Delete` | Delete server (and its saved password) |
| `x` | Disconnect the selected session |
| `Esc` | Dismiss a message |
| `?` | Show all shortcuts |
| `q` | Quit (asks first when sessions are open) |

## Where things live

- Servers: `~/.config/omaremote/servers.json`
- Passwords: the keyring, under `application=omaremote server=<id>`
  (`secret-tool search application omaremote` lists them)
- Session windows have the class `omaremote-session`, so Hyprland window rules
  can target them, for example to send sessions to their own workspace.

## Security

- Passwords live only in the keyring, filed under the server and its host.
  A saved password is only sent to the host it was saved for: changing a
  server's host clears it.
- Passwords reach FreeRDP over a pipe (`/args-from:stdin`), never on the
  command line, so other users can't see them in the process list.
- Legacy RDP security is turned off (`/sec:rdp:off`): sessions use TLS or
  NLA, and FreeRDP checks the server's certificate, asking you about one it
  hasn't seen and warning when one changes.
- Every field is checked for line breaks and control characters before it
  becomes a FreeRDP argument, including fields edited by hand in
  `servers.json`, so no field can smuggle in extra options.
- Helper programs (`sdl-freerdp3`, `secret-tool`, `hyprctl`) are only run
  from the system directories, never from user-writable places on `PATH`.
- `servers.json` and its folder are readable by you alone.
- OmaRemote can't be dumped or attached to: no core dumps of its memory, and
  other programs running as you can't read it.
- Text is always shown as plain text, never as rich text.

What OmaRemote can't protect against: anything already running as you can
ask the keyring for the passwords (that's how the desktop keyring works), and
a server you connect to sees your clipboard when "Share clipboard" is on.

## Develop

```sh
bin/build    # build/omaremote
bin/test     # Qt Test, offscreen
```

C++ (`src/backend.cpp`, `src/rdp.cpp`) owns the server list, the keyring and
the FreeRDP process; QML (`src/Main.qml` and friends) owns layout and keys.
Translations are in `src/i18n/`.
