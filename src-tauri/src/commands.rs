use crate::ffi::{self, RenderOptions};
use serde::Serialize;

#[derive(Serialize)]
pub struct RenderResponse {
    html: String,
    elapsed_ms: f64,
}

/// Renders Markdown source to HTML by calling straight into the C++
/// core. No Markdown parsing happens in Rust or JS — this command
/// exists purely to marshal strings across the JS<->Rust boundary.
#[tauri::command]
pub fn render_markdown(
    source: String,
    options: Option<RenderOptions>,
) -> Result<RenderResponse, String> {
    let opts = options.unwrap_or_default();
    ffi::render_markdown(&source, opts)
        .map(|(html, elapsed_ms)| RenderResponse { html, elapsed_ms })
}

#[derive(Serialize)]
pub struct PlatformInfo {
    /// "android" | "ios" | "windows" | "macos" | "linux"
    os: String,
    /// true on phones/tablets: the frontend uses this to pick the
    /// Material-Design-2 stylesheet instead of the ten-foot one.
    is_mobile: bool,
}

#[tauri::command]
pub fn get_platform_info() -> PlatformInfo {
    let os = tauri_plugin_os::platform().to_string();
    let is_mobile = matches!(os.as_str(), "android" | "ios");
    PlatformInfo { os, is_mobile }
}

/// Opens a document the OS handed us via a file-association launch
/// (see `lib.rs`'s `RunEvent::Opened` handler on macOS/iOS/Android, or
/// its Windows `setup` argv check — Windows never fires
/// `RunEvent::Opened`) and returns its text content. On Android this
/// reads through a persisted `content://`
/// grant via tauri-plugin-android-fs — the conceptual equivalent of
/// ARKster's `DocumentFile`/`ContentResolver` + `takePersistableUriPermission`
/// flow, just reached through Tauri's plugin layer instead of hand-written
/// Kotlin. See docs/arkdown/foundational/architecture.md.
#[cfg(target_os = "android")]
#[tauri::command]
pub async fn read_opened_document(app: tauri::AppHandle, uri: String) -> Result<String, String> {
    use tauri_plugin_android_fs::{AndroidFsExt, FileUri};
    let api = app.android_fs();
    let file_uri = FileUri::from_uri(uri);
    api.read_to_string(&file_uri).map_err(|e| e.to_string())
}

/// Desktop equivalent: a plain filesystem path, read via
/// tauri-plugin-fs's scoped access instead of SAF (desktop has no SAF
/// concept — this is the one command whose implementation genuinely
/// differs per platform, which is why it's two small `#[cfg]`-gated
/// functions rather than one function hiding a runtime branch).
#[cfg(not(target_os = "android"))]
#[tauri::command]
pub async fn read_opened_document(path: String) -> Result<String, String> {
    std::fs::read_to_string(&path).map_err(|e| e.to_string())
}
