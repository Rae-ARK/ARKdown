# Build notes & learnings

How ARKdown's scaffold actually got built, what was verified for real
versus written-but-unverified, and what that implies for the next
project shaped like this one.

## What was actually verified, in this sandbox

The sandbox that produced this repo has `g++`/`gcc` and `cmake`
(installed via `apt`), but no `rustup`, no pre-installed Rust toolchain,
and no network access to `rustup.rs`/`static.rust-lang.org` (the
container's egress allowlist covers `crates.io`, `pypi.org`,
`registry.npmjs.org`, and a handful of others — not Rust's own
distribution infrastructure). `apt install rustc cargo` was the only
path to *any* Rust toolchain, and Ubuntu 24.04's packaged version is
**1.75.0**.

That mattered more than it looks: Tauri v2's dependency tree (via
`cargo-platform` and others) requires Cargo's `edition2024` feature,
which needs a cargo newer than 1.75 ships. `cargo check` on the real
`src-tauri/` crate fails immediately with exactly that error — not a
missing-system-library problem, a toolchain-age problem. There was no
way to get a newer Rust in this environment without an allowlisted
path to fetch one.

Given that constraint, here's the actual verification trail:

1. **`core/` (the C++ layer) — fully built and tested for real.**
   `cmake --build` + `ctest` both ran in this sandbox; all 18 unit test
   assertions in `core/tests/render_tests.cpp` pass, with
   `-Wall -Wextra -Wpedantic` clean.
2. **The FFI boundary itself — verified twice, independently of
   Tauri.** First, a plain `.c` file was compiled and linked against
   `core.h` directly (proving the C ABI really is callable from C, not
   just from the C++ that defines it). Second, a scratch Rust crate
   (outside this repo, `edition = "2021"`, no Tauri dependency) used the
   `cc` crate to compile `core.cpp`/`markdown_render.cpp` and called
   `ark_render_markdown` through hand-written `extern "C"` bindings with
   `#[repr(C)]` structs — and it printed correctly rendered HTML. The
   struct layouts and `build.rs` approach in `src-tauri/` are copied
   from that verified scratch crate, not newly guessed.
3. **`src-tauri/` (the actual Tauri crate) — written, not compiled.**
   Every file is real, intentional Rust, not a stub — but `cargo check`
   on it has not run successfully anywhere, because this sandbox cannot
   supply a new enough toolchain. **Treat `tauri.conf.json`,
   `lib.rs`, `commands.rs`, and the plugin/dependency versions in
   `Cargo.toml` as needing a first real build on a machine with a
   current Rust toolchain before trusting them further** — most likely
   failure points are plugin API surface drift (this was written
   against the documented Tauri v2 plugin APIs from training knowledge,
   not against a successful local build) and exact permission-string
   spelling in `capabilities/default.json`.
4. **CI workflows — written against documented, real GitHub Actions
   patterns** (official `tauri-apps/tauri-action`, `android-actions/setup-android`,
   the same secret-presence-check pattern already proven out in
   ARKster's own `release.yml`) **but never executed.** GitHub's
   runners have a full, unrestricted toolchain and network, so the
   constraint that blocked local verification doesn't apply there —
   but "should work on paper" and "has run green once" are different
   claims, and only the first is true right now.

## Why Tauri v2 over a from-scratch native app

The original plan this session started from was a straight Kotlin/Compose
Android app reusing ARKster's SAF code line-for-line. That got replaced
mid-session after checking Tauri v2's actual mobile story (not assuming
it from a stale "Tauri is desktop-only" prior): Tauri v2 genuinely ships
Android/iOS scaffolding generation and a documented `fileAssociations`
→ intent-filter pipeline. The honest tradeoff that came with switching:
"reuse ARKster's code" became "reuse ARKster's *pattern*" (persisted
`content://` grants, not copying files) rather than literal shared
Kotlin — see `docs/arkdown/foundational/architecture.md`'s section on
that mapping. That's a real cost of the switch, not a free win.

## Why C++ behind a C ABI, specifically, for the logic layer

Putting the actual Markdown-to-HTML logic in C++ rather than Rust was a
direct ask, for a direct reason: a `extern "C"` boundary is the most
framework-agnostic one available. It's the same boundary JNI expects,
the same boundary Swift/ObjC's C interop expects, the same boundary a
WASM build's exported functions can match. If Tauri gets dropped later
for a fully-native-per-platform app, the entire `core/` directory — not
just "the algorithm," the actual compiled artifact — carries over
unchanged. Only the thin glue above it gets rewritten per platform.

## Transferable lessons for the next project like this

- **Check the sandbox's actual toolchain age before architecting around
  a specific framework version.** An `apt`-installed Rust/Node/whatever
  can be a full major version (or more) behind what a framework's
  current release expects, and that gap surfaces as a cryptic
  dependency-resolution error, not an obvious "wrong version" message.
  Finding that out *before* writing 1,500 lines against an assumed-working
  toolchain would have saved a detour.
- **Verify the narrowest possible slice for real before writing the
  broader thing against it.** The three-step verification trail above
  (core alone → FFI from plain C → FFI from a scratch Rust crate) caught
  a genuine bug (a declared-but-undefined constructor) before it was
  copied into the real crate, specifically because each step was small
  enough to actually run.
- **A scaffold that's honest about its unverified edges is more useful
  than one that implies more confidence than it's earned.** Every claim
  in this document is either "ran in this sandbox, here's the output"
  or "written against documented APIs, not yet run" — deliberately, so
  the first thing to check on a real machine is obvious rather than
  buried.

## Update: real CI has since run

Point 4 above ("written against documented patterns but never
executed") no longer fully holds — `ci.yml`'s fmt/clippy/check have
since run green on GitHub's real runners (current stable Rust, not this
sandbox's apt-pinned 1.75), and `build.yml` has produced a real debug
Android APK. That APK installed and crashed on launch, with the app
label also showing wrong — both still open, tracked in
[`../proposal/README.md`](../proposal/README.md#open-questions) rather
than here, since "what's still unverified" belongs in this file but
"what's actively broken and being chased" belongs in the proposal
lifecycle stage instead.
