# Architecture

OmaRemote is a session manager around FreeRDP: a Qt Quick window, a small
C++ backend, and two helper programs. It doesn't implement RDP itself.

```
             ┌────────────────────── OmaRemote ───────────────────────┐
  keyboard → │ QML (Main.qml, dialogs)  ⇄  Backend (backend.cpp)      │
             │                              │        │                │
             │   Theme ← colors.toml        │        └─ ServerStore → ~/.config/omaremote/servers.json
             │   Translator ← language      │
             └──────────────────────────────┼─────────────────────────┘
                                            │
                 secret-tool (keyring) ◄────┤ password lookup / store
                                            │
                 sdl-freerdp3 ◄─────────────┘ args over stdin; exit code + log back
                      │
                      └── RDP over TLS / NLA ──► Windows server
```

## Source files

| File | Role |
| --- | --- |
| `src/main.cpp` | Sets up the process (non-dumpable), Qt, and hands `backend`, `theme` and `translator` to QML. |
| `src/backend.{h,cpp}` | The server list and the running sessions. Exposed to QML as `backend`: `servers`, `connectTo`, `saveServer`, `credentialsNeeded` ... |
| `src/server.{h,cpp}` | The `Server` record and `ServerStore`, which loads and atomically saves `servers.json` and keeps it private. |
| `src/rdp.{h,cpp}` | Everything about FreeRDP, without processes: argument building (`Rdp::arguments`), field safety, exit-code meanings, and `SessionLog`, which reads FreeRDP's output. |
| `src/keyring.{h,cpp}` | The `Keyring` interface and `SecretToolKeyring`, which runs `secret-tool` asynchronously so an unlock prompt never freezes the window. |
| `src/tools.h` | `findTool`: resolves helper programs from system directories only. |
| `src/theme.{h,cpp}` | Follows the Omarchy theme (`~/.local/state/omarchy/current/theme/colors.toml`) and Hyprland's `decoration:rounding`, live. |
| `src/translator.{h,cpp}` | Follows Omarchy's language (`~/.config/omarchy/language`), with JSON catalogs in `src/i18n/`. |
| `src/*.qml` | The window. `Main.qml` holds the list and the shortcuts. `ServerDialog`, `CredentialsDialog`, `ConfirmDialog` and `HelpOverlay` sit on `Sheet`, and all text uses `PlainLabel`. |

## Connecting, step by step

1. `connectTo(id)`: if the server already has a session, focus its window
   through `hyprctl` (Lua dispatcher first, then the classic one) and stop.
2. Look the password up in the keyring under `application=omaremote`,
   `server=<id>`, `host=<host>`. The host is captured first and checked
   again when the answer arrives.
3. No password: emit `credentialsNeeded`, and QML opens the sign-in prompt,
   which calls `connectWith(...)`.
4. `launch()`: build the arguments with `Rdp::arguments` (refused if any
   field is unsafe), start `sdl-freerdp3 /args-from:stdin` with
   `WLOG_LEVEL=INFO`, write the arguments one per line, close stdin.
5. Feed its output to a `SessionLog` while it runs. When it exits, decide the
   outcome:
   - closed by OmaRemote (`x` or quit), or the log shows a cancelled
     connection (window closed): a normal disconnect
   - credential errors (132, 134, 154, 159, 10): reopen the sign-in prompt
   - anything else: a message from the exit-code table, adjusted by the log
     (a session that had connected and dropped is "lost", not "unreachable")

## FreeRDP arguments

For a server with every option set, the lines sent to FreeRDP are:

```
/v:<host[:port]>
/u:<username>
/d:<domain>
/p:<password>
/sec:rdp:off
/t:<name>
/wm-class:omaremote-session
+dynamic-resolution
/f
/scale-desktop:<100|125|150|...>
+clipboard            (or -clipboard)
+home-drive
+auto-reconnect
```

`/scale-desktop` is the focused monitor's scale, rounded to a step Windows
accepts.

## Why FreeRDP's log is read

FreeRDP exits with 131 both when its window is closed and when a server
can't be reached. The log tells them apart: closing logs
`ERRCONNECT_CONNECT_CANCELLED` ("Connection aborted by user"), and a session
that got through logs `gdi_init_ex` when it sets up its screen. `SessionLog`
looks for those markers, and keeps the last plain (non-log) line as a
fallback message. Its tests use FreeRDP's actual output.

## Data formats

`~/.config/omaremote/servers.json`:

```json
{
  "servers": [
    {
      "id": "7f1c0a2e-...",
      "name": "Office Server",
      "host": "10.0.0.5",
      "username": "admin",
      "domain": "CORP",
      "fullscreen": false,
      "clipboard": true,
      "homeDrive": false,
      "lastConnected": "2026-10-24T19:22:38Z"
    }
  ]
}
```

Keyring entry: label `OmaRemote: <name>`, attributes
`application=omaremote`, `server=<id>`, `host=<host, lowercased>`.
