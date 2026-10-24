# Security

OmaRemote handles credentials for remote machines, so it's built to keep
them where they belong. This page lists what it protects, how, and what it
can't do.

## Reporting a problem

Please report vulnerabilities privately to the maintainers, through GitHub's
**Security > Report a vulnerability** on this repository, not in a public
issue.

## What OmaRemote protects

| Risk | Protection |
| --- | --- |
| Passwords stored on disk | Passwords only go in the desktop keyring (Secret Service, through `secret-tool`). `servers.json` never holds one. |
| Passwords seen in the process list | FreeRDP gets its arguments, including the password, over a pipe (`/args-from:stdin`). Its command line is just `/args-from:stdin`. `secret-tool` also gets the password on stdin. |
| A saved password sent to the wrong machine | Keyring entries are filed under the server's id **and its host**. A lookup needs both, so a password is only ever sent to the host it was saved for. Changing a server's host clears its password, and a lookup that races with an edit is dropped. |
| Downgrade to weak encryption by a man in the middle | Legacy "RDP security", which can't authenticate the server, is turned off (`/sec:rdp:off`). Sessions use TLS or NLA (CredSSP). |
| Connecting to an impostor server | Certificate checking is left on, using FreeRDP's default: unknown certificates are shown for approval, and changed ones are flagged. OmaRemote never passes `/cert:ignore` or `/cert:tofu`. |
| Extra FreeRDP options smuggled in through a field | Each field becomes exactly one argument line, behind a fixed prefix (`/v:`, `/u:` ...). Fields with line breaks, NUL or other control characters are refused when saved, and checked again at connect time, so a hand-edited `servers.json` can't inject options either. |
| A fake `sdl-freerdp3` or `secret-tool` earlier on `PATH` | Helper programs are only run from `/usr/bin`, `/bin` or `/usr/local/bin`, never from user-writable directories on `PATH`. |
| Other local users reading your server list | `~/.config/omaremote` is set to `0700` and `servers.json` to `0600`, including lists left readable by older versions. |
| Passwords in crash dumps, or read from memory | The process marks itself non-dumpable (`PR_SET_DUMPABLE`): no core dump is written, and other processes running as you can't attach to it or read `/proc/<pid>/mem` and `environ`. |
| Rich text in server names or messages | All text is shown as plain text, so markup can't restyle the window or load anything. |
| Typed passwords lingering | Password fields are cleared when their dialog closes, can't be copied, and are marked sensitive so input methods (like fcitx5) don't learn or suggest them. |

## What OmaRemote can't protect against

- **Other programs running as you.** Any process in your session can ask the
  Secret Service for OmaRemote's passwords. That's how the desktop keyring
  works. Lock the keyring, or don't save a password, if that matters.
- **The server you connect to.** With *Share clipboard* on (the default), the
  server can read what you copy while connected. With *Share home folder* on,
  it can read and change your files. Turn these off for servers you don't
  trust.
- **Accepting a bad certificate.** If you accept a certificate you didn't
  expect, FreeRDP trusts it from then on.
- **Memory hygiene.** Passwords pass through ordinary Qt strings on their way
  to FreeRDP, and can't be reliably wiped afterwards. Process hardening keeps
  other programs from reading that memory.
- **FreeRDP itself.** The RDP protocol, TLS and CredSSP are FreeRDP's. Keep it
  up to date (`omarchy update`).

## For contributors

These rules keep the protections above in place. Tests in
`tests/omaremote_tests.cpp` cover each of them.

1. Never put a password on a command line, in `servers.json`, in a log or in
   a status message.
2. Every FreeRDP argument comes from `Rdp::arguments`, which refuses unsafe
   fields. Don't build arguments anywhere else.
3. Never add `/cert:ignore`, `/cert:tofu` or `/sec:rdp` to the arguments.
4. Run helpers through `findTool`, never through `PATH`.
5. Show text with `PlainLabel` (or `textFormat: Text.PlainText`).
