// Desktop binary entry point. Android/iOS instead call `arkdown_lib::run()`
// through the `#[tauri::mobile_entry_point]` attribute in lib.rs — the
// generated mobile project templates invoke that directly, this main.rs
// is never built into the mobile .so/.a.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

fn main() {
    arkdown_lib::run();
}
