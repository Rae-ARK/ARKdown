# Architecture

## Layering

```
core/        C++17, zero platform/UI dependencies, stable C ABI (core.h)
  |
src-tauri/   Rust — Tauri v2 shell: FFI binding (ffi.rs), commands, plugins
  |
src/         HTML/CSS/JS — the only layer that differs by "what does it look like"
```

**Why C++ for the logic, not Rust:** the business logic — Markdown parsing
and HTML generation — is the one piece of this app that must survive a
framework change intact. A plain `extern "C"` header (`core/include/arkdown/core.h`)
is the most portable boundary available: it binds from Rust today, and
from JNI, Swift/ObjC, or a WASM build later, with zero rewrite. If this
project ever drops Tauri for a fully native shell per platform, `core/`
does not change at all — only the glue above it does.

**Why Rust is "glue, not logic":** `src-tauri/src/ffi.rs` contains the
only `unsafe` in the whole Rust crate — a single function that converts
between C structs and owned Rust `String`s. `commands.rs` contains no
parsing, no business rules, just `#[tauri::command]` wrappers that
marshal strings across the JS↔Rust boundary. If you find yourself adding
an `if` statement about Markdown *content* (not about which OS you're
on) anywhere in `src-tauri/`, that logic belongs in `core/` instead.

**Why JS/HTML/CSS for the UI, not Tauri's Rust-side windowing alone:** Tauri
renders through the OS's system WebView on every platform, so the UI
layer is the one place a desktop/mobile split is *expected* and *cheap*
— two stylesheets (`material.css`, `tenfoot.css`), not two codebases.
See [`ui-design.md`](ui-design.md).

## FFI boundary contract (core/include/arkdown/core.h)

- Flat C structs only: no STL types, no exceptions, no RTTI across the
  boundary. `core.cpp` catches every exception internally and reports
  failure through `ArkRenderResult.error` instead.
- Every pointer the core returns is owned by the caller until passed to
  the matching `ark_*_free` function. Verified in this repo by a plain-C
  smoke test (`core` builds and links from a `.c` file, not just C++),
  and by `src-tauri/src/ffi.rs`'s Rust wrapper, which frees exactly once
  per call on every return path.
- `ARKDOWN_CORE_ABI_VERSION` is checked at Rust app startup
  (`ffi::assert_abi_compatible()` in `lib.rs`) and panics loudly on a
  mismatch rather than risk silently misinterpreting struct layout.

## File-association open flow

Declared once, in `src-tauri/tauri.conf.json`'s `bundle.fileAssociations`.
Tauri's bundler generates the platform-native registration from that one
block: an Android `<intent-filter>` in the generated manifest, a macOS
`CFBundleDocumentTypes` entry, a Windows registry association — so this
repo does not hand-write any of those three independently.

At runtime, on macOS/iOS/Android, an open (cold-start or while already
running) arrives as `RunEvent::Opened { urls }` in `lib.rs`, which
re-emits it to the frontend as an `arkdown://opened` event carrying the
URL (converted to a plain filesystem path for `file://` URLs, since
that's what the desktop arm of `read_opened_document` reads — the
`content://` URIs Android hands us are left as-is instead). Windows
never fires `RunEvent::Opened` at all; its registry association just
launches a fresh process with the file path as a plain argv entry, so
`lib.rs` picks that up in a `Builder::setup` hook, gated to extensions
matching `bundle.fileAssociations`, and emits the same
`arkdown://opened` event — cold start only, since no single-instance
plugin is wired up to forward argv into an already-running instance.

**Mapping from ARKster's SAF implementation, conceptually, not
literally:** ARKster's Kotlin code (`DocumentFile`, `ContentResolver`,
`takePersistableUriPermission`) solved "read a user-granted `content://`
URI without copying the file" for a native Android app with direct
platform API access. ARKdown's Rust/Tauri shell doesn't have that API
surface directly — Android file access on Android goes through
`tauri-plugin-android-fs` (a community plugin, not Tauri core) instead.
`commands.rs::read_opened_document` is the one command that is
genuinely `#[cfg]`-gated per platform: the Android arm reads through
that plugin's persisted-URI API (the `content://` equivalent of
ARKster's flow), the non-Android arm is a plain `std::fs::read_to_string`.
Everything above that one function — rendering, display, the open
event — is identical on every platform.

## What would change for a fully native port later

Only `src-tauri/` and `src/` are Tauri-shaped. A from-scratch native
port (say, Jetpack Compose + JNI on Android, SwiftUI on iOS, GTK/Qt on
desktop) would:

1. Keep `core/` entirely as-is — compile the same `.cpp` files, link
   against the same `core.h`.
2. Write a new, thin glue layer per platform (JNI bindings instead of
   `ffi.rs`, for instance) that calls the exact same four functions
   (`ark_abi_version`, `ark_render_markdown`, `ark_render_result_free`,
   `ark_render_markdown_to_string`).
3. Rebuild the UI natively per platform instead of reusing `src/`.

That is the entire cost of dropping Tauri: steps 2 and 3. Step 1 never
happens.
