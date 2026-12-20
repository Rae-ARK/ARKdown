mod commands;
mod ffi;

#[cfg(any(target_os = "macos", target_os = "ios", target_os = "android", windows))]
use tauri::{Emitter, Manager};

#[cfg(any(target_os = "macos", target_os = "ios", target_os = "android"))]
use tauri::RunEvent;

/// The three extensions `bundle.fileAssociations` registers in
/// `tauri.conf.json` — kept in one place so the Windows argv sniff
/// below can't drift from what's actually associated.
#[cfg(windows)]
const MARKDOWN_EXTENSIONS: [&str; 3] = ["md", "markdown", "mkd"];

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    // Fail fast if core.cpp and this glue layer ever drift apart — see
    // ffi.rs's doc comment on why this panics instead of degrading.
    ffi::assert_abi_compatible();

    let mut builder = tauri::Builder::default()
        .plugin(tauri_plugin_os::init())
        .plugin(tauri_plugin_fs::init())
        .plugin(tauri_plugin_dialog::init());

    #[cfg(target_os = "android")]
    {
        builder = builder.plugin(tauri_plugin_android_fs::init());
    }

    builder = builder.invoke_handler(tauri::generate_handler![
        commands::render_markdown,
        commands::get_platform_info,
        commands::read_opened_document,
    ]);

    // Windows never delivers a file-association launch through
    // RunEvent::Opened — that variant only exists for macOS/iOS/Android
    // (https://github.com/tauri-apps/tauri/pull/14486 added Android;
    // Windows was never in scope for it). The registry association
    // Tauri's bundler generates from `bundle.fileAssociations` just
    // starts a fresh process with the file path as a plain argv entry,
    // same as any other command-line argument, so pick it up here and
    // mirror the same `arkdown://opened` event the other platforms emit
    // below, so the frontend's handling is identical on every OS. This
    // only covers cold start (a double-click while ARKdown is already
    // running launches a second process on Windows, since there's no
    // single-instance plugin wired up to forward argv to the first one).
    #[cfg(windows)]
    {
        builder = builder.setup(|app| {
            if let Some(path) = std::env::args().nth(1) {
                let is_markdown = std::path::Path::new(&path)
                    .extension()
                    .and_then(|ext| ext.to_str())
                    .is_some_and(|ext| MARKDOWN_EXTENSIONS.contains(&ext));
                if is_markdown {
                    if let Some(window) = app.get_webview_window("main") {
                        let _ = window.emit("arkdown://opened", path);
                    }
                }
            }
            Ok(())
        });
    }

    let app = builder
        .build(tauri::generate_context!())
        .expect("error while building ARKdown");

    app.run(|app_handle, event| {
        // `app_handle`/`event` are only consumed in the macOS/iOS/Android
        // branch below; on other targets that branch compiles out
        // entirely, which would otherwise make both parameters unused
        // (and CI's `cargo clippy -D warnings` treats that as an error).
        let _ = &app_handle;
        let _ = &event;

        // Fired both on cold start (the file that launched the app) and
        // while already running (the user opened another .md file with
        // ARKdown set as the default handler). Declared via
        // bundle.fileAssociations in tauri.conf.json, which is what
        // generates the Android intent-filter / macOS UTI / Windows
        // registry entries — see
        // docs/arkdown/foundational/architecture.md#file-associations.
        #[cfg(any(target_os = "macos", target_os = "ios", target_os = "android"))]
        if let RunEvent::Opened { urls } = event {
            if let Some(url) = urls.into_iter().next() {
                if let Some(window) = app_handle.get_webview_window("main") {
                    // macOS/iOS hand us a `file://` URL; commands.rs's
                    // desktop arm of read_opened_document is a plain
                    // std::fs::read_to_string, which can't open a path
                    // still carrying that scheme, so strip it down to a
                    // real filesystem path. Android's `content://` grant
                    // is passed through unchanged — its arm reads
                    // through tauri-plugin-android-fs's URI-based API,
                    // not the filesystem, so to_file_path() correctly
                    // fails for it and we fall back to the raw string.
                    let payload = url
                        .to_file_path()
                        .map(|p| p.to_string_lossy().into_owned())
                        .unwrap_or_else(|_| url.to_string());
                    let _ = window.emit("arkdown://opened", payload);
                }
            }
        }
    });
}
