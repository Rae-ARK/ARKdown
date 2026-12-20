<h1 align="center"><b>ARKdown</b></h1>

<h4 align="center">A native Markdown reader with a C++ rendering core — one codebase, Android and desktop alike.</h4>

<p align="center">
  <img alt="Platforms" src="https://img.shields.io/badge/platforms-Android%20%7C%20Linux%20%7C%20macOS%20%7C%20Windows-4b6bfb?style=flat">
  <img alt="Core" src="https://img.shields.io/badge/core-C%2B%2B17-00599C?style=flat">
  <img alt="Shell" src="https://img.shields.io/badge/shell-Tauri%20v2%20%2F%20Rust-ffc131?style=flat">
  <img alt="License" src="https://img.shields.io/badge/license-GPLv3-blue?style=flat">
  <a href="https://github.com/Rae-ARK/arkdown/releases/latest">
    <img alt="GitHub release" src="https://img.shields.io/github/v/release/Rae-ARK/arkdown?include_prereleases">
  </a>
</p>

<p align="center">
  <a href="https://apps.obtainium.imranr.dev/redirect?r=obtainium://add/https://github.com/Rae-ARK/arkdown">
    <img alt="Get it on Obtainium" src="https://raw.githubusercontent.com/ImranR98/Obtainium/main/assets/graphics/badge_obtainium.png" height="46">
  </a>
  <a href="https://github.com/Rae-ARK/arkdown/releases/latest">
    <img alt="Get the Android APK from GitHub Releases" src="https://img.shields.io/badge/Android-Get%20the%20APK-3DDC84?logo=android&logoColor=white&style=for-the-badge" height="46">
  </a>
</p>

<h4 align="center">
  <a href="docs/arkdown/foundational/what-is-arkdown.md">What is ARKdown?</a> |
  <a href="docs/arkdown/foundational/architecture.md">Architecture</a> |
  <a href="docs/arkdown/foundational/ui-design.md">UI design</a> |
  <a href="docs/EXPERIENCE.md">Build notes &amp; learnings</a>
</h4>

---

Open any `.md` file and read it rendered, not raw — as the system default
viewer for Markdown, or picked manually. No parsing in JS, no parsing in
Rust: every Markdown document passes through one C++ rendering core,
reached through a small, stable C ABI, with Rust and JS on either side
doing nothing but gluing that core to the OS.

```
core/        C++17 — Markdown → HTML, zero platform or UI dependencies
src-tauri/   Rust — Tauri v2 shell: FFI binding, commands, plugins
src/         HTML/CSS/JS — Material Design 2 (mobile) or ten-foot (desktop)
```

Full rationale for that split, and exactly what would (and wouldn't)
need to change for a fully native port later, is in
[`docs/arkdown/foundational/architecture.md`](docs/arkdown/foundational/architecture.md).

## Key points

- **One rendering core, every platform.** `core/` has no idea Tauri
  exists. It is a plain C++17 static library behind a 6-function C ABI
  (`core/include/arkdown/core.h`), unit-tested on its own with zero
  dependencies beyond a compiler (`core/tests/render_tests.cpp`).
- **Set as your default `.md` viewer.** File-association metadata is
  declared once (`src-tauri/tauri.conf.json`'s `fileAssociations`) and
  Tauri's bundler generates the platform-native registration from it —
  the Android intent-filter, the macOS document type, the Windows
  registry entry.
- **SAF-equivalent file access on Android**, reusing the *pattern*
  [ARKster](https://github.com/Rae-ARK/ARKster) proved out (persisted
  `content://` grants, not copying user files into app storage) —
  reached through `tauri-plugin-android-fs` rather than hand-written
  Kotlin, since the shell here is Rust, not Kotlin. See the
  architecture doc's "File-association open flow" section for the
  exact mapping.
- **Platform-appropriate UI, not one UI stretched two ways.** Material
  Design 2 on mobile; a "ten-foot," sofa-distance layout on desktop —
  two stylesheets over one shared token layer, swapped at runtime.

## Building

### Desktop

```sh
npm install
npm run dev     # live-reload dev build
npm run build   # release bundle for this OS (AppImage/deb, msi, or dmg)
```

### Android

```sh
npm install
npm run android:init   # one-time: generates src-tauri/gen/android/
npm run android:dev    # deploy to a connected device/emulator
npm run android:build  # release APK/AAB
```

Requires the Android SDK, an NDK (see `.github/workflows/build.yml` for
the exact version pinned in CI), and Rust's Android targets:

```sh
rustup target add aarch64-linux-android armv7-linux-androideabi i686-linux-android x86_64-linux-android
```

To install a debug build over a previous one instead of uninstalling
first, use the same debug signing key CI uses, by copying
[`.github/keystores/debug.keystore`](.github/keystores/debug.keystore)
over Gradle's default one before your first `android:dev`/`android:build`:

```sh
mkdir -p ~/.android
cp .github/keystores/debug.keystore ~/.android/debug.keystore
```

### C++ core, standalone

```sh
cmake -S core -B core/build && cmake --build core/build
ctest --test-dir core/build --output-on-failure
```

## CI/CD

| Workflow | Trigger | What it does |
|---|---|---|
| [`ci.yml`](.github/workflows/ci.yml) | every push/PR | C++ core unit tests + Rust fmt/clippy/check |
| [`build.yml`](.github/workflows/build.yml) | push to `main`/`develop` | Debug desktop installers (AppImage/deb, msi/nsis, dmg — one artifact per file, not a zipped bundle) + debug Android APK, all signed with the same committed [`debug.keystore`](.github/keystores/debug.keystore) so builds install over each other; job logs are only kept as artifacts when a job fails |
| [`release.yml`](.github/workflows/release.yml) | manual (`workflow_dispatch`) | Release desktop installers (signed if `TAURI_SIGNING_PRIVATE_KEY` is set) + release Android APK (signed if `ARKDOWN_KEYSTORE_BASE64` is set), published as raw files on a draft GitHub Release; job logs attached only on failure |

## The ARK ecosystem

| App | Platform | Role | License |
|---|---|---|---|
| [ARKster](https://github.com/Rae-ARK/ARKster) | Android | Local, offline novel library/reader | GPLv3 |
| **ARKdown** (this repo) | Android, Linux, macOS, Windows | Native Markdown reader | GPLv3 |

## Status

Early scaffold — see [`docs/EXPERIENCE.md`](docs/EXPERIENCE.md) for
exactly what has and hasn't been verified to build yet, and
[`docs/arkdown/proposal/README.md`](docs/arkdown/proposal/README.md)
for open questions.
