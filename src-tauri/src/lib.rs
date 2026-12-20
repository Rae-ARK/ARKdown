mod commands;
mod ffi;

#[cfg(any(target_os = "macos", target_os = "ios", target_os = "android"))]
use tauri::{Emitter, Manager, RunEvent};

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
                    // The frontend listens for this and calls
                    // read_opened_document + render_markdown; URL
                    // scheme (content:// vs file://) is exactly the
                    // "SAF vs plain path" split that read_opened_document
                    // branches on in commands.rs.
                    let _ = window.emit("arkdown://opened", url.to_string());
                }
            }
        }
    });
}
