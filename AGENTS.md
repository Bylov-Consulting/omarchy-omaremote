# AGENTS.md

A briefing for AI coding agents asked to evaluate, install, use or change
OmaRemote. People should start with [README.md](README.md).

## What this is

A Qt 6 / C++17 / QML desktop app for Omarchy (Arch Linux + Hyprland) that
manages Remote Desktop (RDP) server entries and launches `sdl-freerdp3`
(FreeRDP 3) sessions. Passwords live in the Secret Service keyring through
`secret-tool`. It's a session manager: FreeRDP does all protocol work.

## Commands

| Task | Command | Success looks like |
| --- | --- | --- |
| Build | `bin/build` | `Built .../build/omaremote` |
| Test | `bin/test` | `Totals: N passed, 0 failed` |
| Install | `bin/install` (needs sudo for pacman) | `pacman -Q omaremote` prints the version |
| Run against a scratch config | `XDG_CONFIG_HOME=$(mktemp -d) build/omaremote` | The window opens with "No servers yet" |

There's no command-line interface for managing servers: the GUI is the
interface. To set servers up for a user without the GUI, see *Provisioning*
below.

## Where to look

- Sessions and the server list: `src/backend.cpp`
- FreeRDP arguments, exit codes, log reading: `src/rdp.cpp`
- Keyring: `src/keyring.cpp`
- Window and shortcuts: `src/Main.qml`
- Design and data formats: [docs/architecture.md](docs/architecture.md)

## Rules that must hold

These are security properties. Tests cover them, and a change that breaks
one is a bug even if the app still works:

1. Never pass a password on a command line, or write it to `servers.json`, a
   log, or a status message. FreeRDP gets its arguments on stdin
   (`/args-from:stdin`).
2. Build FreeRDP arguments only with `Rdp::arguments`, which rejects fields
   containing control characters. Each field is one line behind a fixed
   prefix.
3. Never add `/cert:ignore`, `/cert:tofu` or `/sec:rdp`. Keep `/sec:rdp:off`.
4. Keyring entries carry `application=omaremote`, `server=<id>` and
   `host=<lowercased host>`. Look passwords up by both id and host.
5. Resolve helper programs with `findTool` (system directories only), never
   through `PATH`.
6. Show text with `PlainLabel`, never as rich text.
7. Don't remove `prctl(PR_SET_DUMPABLE, 0)` from `main.cpp`.

## Provisioning servers for a user

Close OmaRemote first: it rewrites the file on save and doesn't watch it.

1. Add entries to `~/.config/omaremote/servers.json` (format in
   [docs/architecture.md](docs/architecture.md#data-formats)). Give each a
   new UUID `id`. Keep the file at mode `0600`.
2. Optionally store a password, passing it on stdin, never as an argument:

   ```sh
   secret-tool store --label="OmaRemote: <name>" \
     application omaremote server <id> host <lowercased host>
   ```

   Without a password, OmaRemote asks the first time the user connects.

Never put a user's password in a file, a shell history or a commit.

## Verifying a change

1. `bin/test` passes.
2. For changes to the window: run against a scratch config and check the
   result in a light theme and with `omarchy language da`. When driving the
   QML offscreen (`QT_QPA_PLATFORM=offscreen`), set
   `QT_FORCE_STDERR_LOGGING=1`, or QML warnings go to the journal.
3. For changes to session handling: FreeRDP's sample server gives a real
   session without Windows:
   `winpr-makecert3 -rdp -path /tmp/rdp -n server` then
   `sfreerdp-server3 --cert=/tmp/rdp/server.crt --key=/tmp/rdp/server.key --port=33899`.
   It listens on all interfaces, so stop it when done.
4. Keep the Danish catalog complete: every `qsTr`/`tr` string in `src/`
   needs an entry in `src/i18n/da.json`.
