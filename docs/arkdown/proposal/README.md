# Proposals & known gaps

<!-- Skeleton — open questions, not-yet-decided ideas, bugs. -->

## Open questions

- Confirmed on-device: a real APK installed and crashed on launch, and
  the app label showed something other than "ARKdown". The capability
  gap below was found by code review, not by reproducing the crash
  (logcat wasn't available) — it's a real bug either way, but it isn't
  confirmed yet to be *the* crash cause. Needs `adb logcat` from an
  actual crash to close out.
- The app-name issue is still unlocated: could be `cargo tauri android
  init`'s `productName` → `strings.xml` mapping, a stale `gen/android/`
  left over from a previous init locally (it's gitignored, so nothing
  forces a clean regen), or something else. See
  `implementation/ci-cd.md`'s "Known rough edge" note.

## Known gaps

- ~~`capabilities/default.json` granted no permission at all for
  `tauri-plugin-android-fs`, despite `lib.rs` registering the plugin
  and `commands.rs` calling `app.android_fs()` on Android. Any such
  call would have been denied at Tauri's permission layer on just that
  platform.~~ Fixed: added `capabilities/mobile.json`, scoped to
  `"platforms": ["android", "iOS"]`, granting `android-fs:default`.
- `src-tauri/gen/android/` is never committed, so nothing in this repo
  currently pins the exact generated Gradle project beyond what
  `cargo tauri android init` produces from `tauri.conf.json` on a given
  Tauri CLI version — a Tauri upgrade could silently change that
  generated output's shape.
