# User guide

## Adding and editing servers

Press `n` for a new server or `e` to edit the selected one.

| Field | Notes |
| --- | --- |
| Host | Hostname or IP address. Add `:port` when the server doesn't listen on 3389, e.g. `build-box.lan:3390`. Required. |
| Name | What the list shows. Defaults to the host. |
| Username, Domain | Domain is optional. You can also write the username as `DOMAIN\user` or `user@domain`. |
| Password | Optional. Stored in the keyring, never in the server list. When editing, leaving it empty keeps the saved password. |
| Open fullscreen | Starts the session fullscreen instead of as a tiled window. |
| Share clipboard | Copy and paste between your desktop and the server. On by default. The server can read whatever you copy while the session is open. |
| Share home folder | Shows your home folder as a drive on the server. Off by default. The server can read and change your files while the session is open. |

**Changing a server's host clears its saved password.** A password is only
ever sent to the host it was saved for, so a server pointed somewhere new
asks for its password again. Changing just the case of the host keeps it.

**Forget password** in the edit dialog removes the saved password from the
keyring. Deleting a server (`d`) removes its password too.

## Connecting

`Enter` (or `Space`, or a double-click) connects to the selected server. If
the keyring has no password for it, OmaRemote asks. Tick *Remember in the
keyring* to save it.

The session opens in its own window, titled with the server's name. It
follows the window's size, so the remote desktop resizes as Hyprland tiles
or resizes it. Windows is told to scale its desktop to match your monitor
(for example 125% on a 1.33× display).

While a session is open, its row has a green dot and says *connected*.
Pressing `Enter` on it brings the session window to the front instead of
opening a second one.

### Certificates

The first time you connect to a server, FreeRDP shows its certificate and
asks whether to trust it. It remembers your answer in
`~/.config/freerdp/server/`. If the certificate later changes, FreeRDP warns
you before connecting. That warning can mean someone is intercepting the
connection, so don't accept it unless you know the certificate was replaced
on purpose.

### Disconnecting

Close the session window (`Super + W` on Omarchy), log off inside Windows,
or select the server and press `x`. Quitting OmaRemote (`q`) closes all its
sessions, and asks first.

## When something goes wrong

OmaRemote reads FreeRDP's exit code and log and puts what happened in the
status line at the bottom. Red messages stay until you press `Esc`.

| Message | What it means |
| --- | --- |
| *The username or password was not accepted.* | Wrong credentials. The sign-in prompt opens again, so you can retype them. |
| *The server wants you to sign in again.* | The server asked for fresh credentials. The sign-in prompt opens. |
| *Could not reach the server.* | Nothing answered at that host and port: the server is off, the port is wrong, or a firewall or VPN is in the way. |
| *The connection to the server was lost.* | The session was up, then the network dropped, and FreeRDP's automatic reconnect gave up. |
| *The server's name could not be found.* | DNS couldn't resolve the host. Check the spelling, or use the IP address. |
| *Could not agree on a secure connection...* | The server only offers legacy RDP security, which OmaRemote refuses. Turn on Network Level Authentication (NLA) or TLS on the server. |
| *The secure connection to the server failed.* | The TLS handshake with the server failed. |
| *The account is locked.* / *disabled or expired.* | Ask the server's administrator. |
| *The password has expired.* | Change it on the server some other way first (for example through a web portal). |
| *This account isn't allowed to log on remotely.* | The account isn't in the server's Remote Desktop Users group. |
| *The server has no Remote Desktop licenses left.* | A licensing issue on the server's side. |
| *The session was closed for being idle.* | The server's idle timeout ended the session. |
| *Someone else connected to this session.* | Another login took over your session. |
| *FreeRDP is not installed.* | Install it with `omarchy pkg add freerdp`. |
| *The keyring could not be read.* | The Secret Service isn't running or is locked. OmaRemote asks for the password instead. |

Any other failure shows FreeRDP's own last message, or its exit code.

## Hyprland window rules

Session windows have the class `omaremote-session`, and the manager window
has the class `omaremote`. On Omarchy, add rules to
`~/.config/hypr/hyprland.lua` with the `o.window` helper. For example:

```lua
-- Always tile sessions, even when a server's screen size makes Hyprland float them.
o.window("^omaremote-session$", { tile = true })

-- Open sessions on workspace 4.
o.window("^omaremote-session$", { workspace = "4" })

-- Don't lock the screen while a fullscreen session is in front.
o.window("^omaremote-session$", { idle_inhibit = "fullscreen" })
```

Hyprland's rule syntax changes between versions. Check
`/usr/share/omarchy/default/hypr/windows.lua` and the
[Hyprland wiki](https://wiki.hypr.land/Configuring/Basics/Window-Rules/) for
the version you run.

## Theme and language

OmaRemote follows the current Omarchy theme (`omarchy theme set ...`), the
system monospace font (`omarchy font set ...`) and Hyprland's window
rounding, all live. It speaks the language chosen under Omarchy's
*Setup > Language*. English and Danish are included, and anything not
translated shows in English.

## Files

| What | Where |
| --- | --- |
| Server list | `~/.config/omaremote/servers.json` (readable by you only) |
| Passwords | Keyring, under `application=omaremote` |
| Accepted certificates | `~/.config/freerdp/server/` (FreeRDP's own) |

To list saved OmaRemote entries: `secret-tool search --all application omaremote`
(this prints the passwords too, so mind who's watching).
To remove them all: `secret-tool clear application omaremote`.

## Troubleshooting

**The session window floats instead of tiling.** Hyprland floats windows with
a fixed size. Add the `tile = true` rule above.

**The remote desktop looks blurry or too small.** OmaRemote sets Windows'
scale from your focused monitor's scale when you connect. If you moved to
another monitor, reconnect. Windows only offers steps of 25%.

**The connection stops right after the certificate prompt.** Declining the
certificate stops the connection. Connect again and accept it, if you trust
the server.

**I want to see FreeRDP's own output.** Run the same connection by hand:
`sdl-freerdp3 /v:host /u:user` prints its full log to the terminal.
