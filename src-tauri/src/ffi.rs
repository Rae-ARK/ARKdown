//! Raw bindings to `core/include/arkdown/core.h`, plus a single safe,
//! idiomatic wrapper function. This is the ONLY file in the crate that
//! should contain `unsafe`. Every other module calls [`render_markdown`]
//! and never touches a raw pointer.
//!
//! The struct layouts here are hand-written to mirror the C header
//! exactly (verified by the FFI smoke test run against this exact
//! shape before this crate was written — see docs/arkdown/EXPERIENCE.md).
//! If core.h ever changes shape, bump `ARKDOWN_CORE_ABI_VERSION` there
//! and update these structs in lockstep; [`abi_version`] guards against
//! a silent mismatch at startup.

use std::ffi::{c_char, c_double, c_int, CStr};

const EXPECTED_ABI_VERSION: i32 = 1;

#[repr(C)]
struct ArkRenderOptionsFfi {
    enable_tables: c_int,
    enable_task_lists: c_int,
    enable_fenced_code: c_int,
    theme_hint: c_int, // 0 = light, 1 = dark — mirrors ArkTheme in core.h
}

#[repr(C)]
struct ArkRenderResultFfi {
    html: *mut c_char,
    error: *mut c_char,
    elapsed_ms: c_double,
}

extern "C" {
    fn ark_abi_version() -> c_int;
    fn ark_render_markdown(
        input: *const c_char,
        input_len: usize,
        options: *const ArkRenderOptionsFfi,
    ) -> ArkRenderResultFfi;
    fn ark_render_result_free(result: *mut ArkRenderResultFfi);
}

/// Options for a single render call. Mirrors `ArkRenderOptions` in core.h.
#[derive(Debug, Clone, Copy, serde::Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct RenderOptions {
    pub enable_tables: bool,
    pub enable_task_lists: bool,
    pub enable_fenced_code: bool,
    pub dark_theme: bool,
}

impl Default for RenderOptions {
    fn default() -> Self {
        Self {
            enable_tables: true,
            enable_task_lists: true,
            enable_fenced_code: true,
            dark_theme: false,
        }
    }
}

/// Verifies the linked core.cpp build matches the ABI version this file
/// was written against. Call once at app startup (see `lib.rs`); panics
/// deliberately — a mismatch here means the build pipeline linked the
/// wrong core.a, and continuing would silently misinterpret struct
/// layouts rather than fail loudly.
pub fn assert_abi_compatible() {
    let found = unsafe { ark_abi_version() };
    assert_eq!(
        found, EXPECTED_ABI_VERSION,
        "arkdown_core ABI mismatch: glue built against version {EXPECTED_ABI_VERSION}, \
         linked core.cpp reports version {found}. Rebuild core/ and src-tauri together."
    );
}

/// Renders Markdown to an HTML fragment via the C++ core. This is the
/// one place in the crate that touches raw pointers; every caller above
/// this function sees only owned `String`s and a `Result`.
pub fn render_markdown(markdown: &str, options: RenderOptions) -> Result<(String, f64), String> {
    let ffi_opts = ArkRenderOptionsFfi {
        enable_tables: options.enable_tables as c_int,
        enable_task_lists: options.enable_task_lists as c_int,
        enable_fenced_code: options.enable_fenced_code as c_int,
        theme_hint: options.dark_theme as c_int,
    };

    // SAFETY:
    // - `markdown.as_ptr()` is valid for `markdown.len()` bytes for the
    //   duration of this call (we don't move or drop `markdown` until
    //   after `ark_render_markdown` returns).
    // - We pass the exact byte length rather than relying on a NUL
    //   terminator, matching core.h's documented contract for non-NUL-
    //   terminated callers.
    // - `result` is only ever read before being passed, by unique
    //   mutable reference, to `ark_render_result_free` exactly once.
    unsafe {
        let mut result = ark_render_markdown(
            markdown.as_ptr() as *const c_char,
            markdown.len(),
            &ffi_opts,
        );

        let outcome = if !result.error.is_null() {
            let msg = CStr::from_ptr(result.error).to_string_lossy().into_owned();
            Err(msg)
        } else if !result.html.is_null() {
            let html = CStr::from_ptr(result.html).to_string_lossy().into_owned();
            Ok((html, result.elapsed_ms))
        } else {
            Err("arkdown_core returned neither html nor error".to_string())
        };

        ark_render_result_free(&mut result);
        outcome
    }
}
