# Development

## Build and run

```sh
bin/build            # qmake6 + make → build/omaremote
build/omaremote
```

You need `base-devel`, `qt6-base`, `qt6-declarative` and `qt6-wayland`, plus
`freerdp` and `libsecret` at runtime. On Omarchy:

```sh
omarchy pkg add base-devel qt6-base qt6-declarative qt6-wayland freerdp libsecret
```

To try the app without touching your real server list, point it at another
config directory:

```sh
XDG_CONFIG_HOME=/tmp/omaremote-test build/omaremote
```

## Test

```sh
bin/test
```

Qt Test, offscreen. Tests compile `src/*.cpp` directly and use temporary
directories, an in-memory fake keyring and shell-script stand-ins for FreeRDP
and `hyprctl`, so they never touch your keyring, config or display. They
cover the server store, argument building and field safety, exit codes and
FreeRDP's log, keyring host binding, file permissions, theme and translations.

For a change to the window, also look at it. Run the app against a test
config, try it in a light theme (`omarchy theme set catppuccin-latte`) and in
Danish (`omarchy language da`), and check that nothing clips.

## Install locally

```sh
bin/install          # builds and installs the Arch package with makepkg -fsi
```

Bump `pkgrel` in `pkgbuild/PKGBUILD` when reinstalling the same version, so
pacman treats it as an upgrade.

## Conventions

- C++ owns state, files and processes. QML owns layout and keys. Every key
  binding is a `Shortcut` in `Main.qml` or its dialog.
- `src/` stays flat. No CMake, and nothing generated is committed.
- Comments explain why, in full sentences. Commit messages are short and
  imperative ("Treat a closed session window as a normal disconnect").
- Keep the rules in [SECURITY.md](../SECURITY.md#for-contributors).

## Translations

Visible text is written as `qsTr("...")` in QML and `tr("...")` or
`QCoreApplication::translate(...)` in C++. Catalogs are flat JSON objects in
`src/i18n/<code>.json`, from English text to translation, using Omarchy's
language codes. Counted strings map to plural forms:

```json
{ "%n servers": { "one": "%n server", "other": "%n servere" } }
```

To add a language, add its file, list it in `src/resources.qrc`, and add
`Name[<code>]` and `Comment[<code>]` lines to `pkgbuild/omaremote.desktop`.

## Release

1. Update `CHANGELOG.md`, and the version in `pkgbuild/PKGBUILD` and
   `src/main.cpp`.
2. Tag `v<version>` and create a GitHub release.
3. For Omarchy's package repository, the PKGBUILD would build from the release
   tarball instead of the working tree.
