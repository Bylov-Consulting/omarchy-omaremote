# Changelog

## Unreleased

- Closing the window while sessions are open hides it instead of asking to
  disconnect them. Launching OmaRemote again shows it; it quits after the
  last session ends, or shows itself when that session ended with an error
  or needs a password. `q` still quits and disconnects (after asking).

## 0.1.0 (2026-10-24)

The first version.

- A keyboard-driven list of RDP servers that follows the Omarchy theme, font,
  window rounding and language live. English and Danish.
- Sessions open in `sdl-freerdp3` with dynamic resolution, the monitor's
  scale, optional fullscreen, clipboard and home-folder sharing, and
  automatic reconnect.
- Passwords live in the keyring, tied to their server and host. A sign-in
  prompt opens when none is saved, or when the server rejects it.
- FreeRDP's exit codes and log become plain messages. Closing a session
  window is a normal disconnect, and a dropped session says it was lost.
- Hardened: legacy RDP security is off, arguments go over stdin and are
  checked for control characters, helpers run from system directories only,
  the config is private, and the process can't be dumped or read by others.
