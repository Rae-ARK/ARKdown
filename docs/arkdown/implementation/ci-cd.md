# CI/CD

Three workflows, in `.github/workflows/`:

- **`ci.yml`** — every push/PR. C++ core unit tests, then Rust
  `fmt`/`clippy -D warnings`/`check`, against the committed
  `src-tauri/Cargo.lock`. `--locked` is load-bearing here: it's what
  catches a lockfile that's missing or out of sync with `Cargo.toml`
  before it reaches the heavier jobs below, rather than failing deep
  inside a debug or release build instead.
- **`build.yml`** — push to `main`/`develop`. Debug desktop installers
  per OS (AppImage/deb, msi/nsis, dmg) and a debug Android APK, each
  bundle format uploaded as its own named artifact rather than one
  zipped directory. Android is signed with the committed
  `.github/keystores/debug.keystore` specifically so two different CI
  runs — or a CI build and your own local one — produce APKs that can
  install over each other instead of hitting
  `INSTALL_FAILED_UPDATE_INCOMPATIBLE`. Job logs are fetched via the
  Actions API and attached as a plain-text artifact only `if: failure()`
  — a green run doesn't need its log kept alongside the real output.
- **`release.yml`** — manual (`workflow_dispatch`), tag-driven. Same
  split as above but release-signed (desktop: `TAURI_SIGNING_PRIVATE_KEY`
  secret if set; Android: `ARKDOWN_KEYSTORE_BASE64`/password/alias
  secrets if set, unsigned APK otherwise), published as individual files
  on a draft GitHub Release. Same failure-only job-log pattern as
  `build.yml`.

## The job-log fetch's retry

Both workflows' "Fetch job log" steps query
`GET /repos/{repo}/actions/runs/{run_id}/jobs` to find this job's own
`id`, then pull its log via `gh run view --job`. That endpoint lists
jobs for the *whole run*, including this one, while it's still
in-progress — there's no strict guarantee the list reflects this job's
just-now-finished state the instant the step starts, so a single query
can occasionally come back empty and misreport "could not resolve job
id" even though the job plainly exists. Both steps retry the query (up
to 5 times, 3s apart) before giving up, instead of trusting the first
read.

## Known rough edge

`android-debug`/`android-release` both run `cargo tauri android init`
fresh every time, since `src-tauri/gen/android/` is gitignored
(generated output, not source). That's deliberate — see
`architecture.md` — but it does mean anything that reads Android's
generated `strings.xml`/`AndroidManifest.xml` display name is only as
reliable as that init step mapping `tauri.conf.json`'s `productName`
into it correctly each time. If the installed app's label is ever wrong
(shows a package/project name instead of "ARKdown"), start by diffing a
fresh `cargo tauri android init` output's `app/src/main/res/values/strings.xml`
against what's expected, before assuming it's a CI-only problem.
