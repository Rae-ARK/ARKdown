#ifndef ARKDOWN_CORE_H
#define ARKDOWN_CORE_H

/*
 * ARKdown core — stable C ABI.
 *
 * This header is the ENTIRE contract between the business logic (C++,
 * compiled once per target triple) and every shell that drives it:
 * the Rust/Tauri glue today, and a hand-rolled JNI or Swift/ObjC bridge
 * later if Tauri is ever dropped. Nothing upstream of this header should
 * need to know the renderer is written in C++ at all.
 *
 * ABI rules enforced here on purpose:
 *   - Only C linkage, only flat data (pointers + size_t + plain structs
 *     of primitives). No C++ exceptions, no STL types, no RTTI cross
 *     the boundary.
 *   - Every non-null pointer this library hands back is owned by the
 *     caller until passed to the matching ark_*_free function. The core
 *     never frees memory it did not allocate, and the shell never frees
 *     memory with its own allocator that core.cpp allocated with new[].
 *   - All functions are pure with respect to global state: no shared
 *     mutable singletons, so calls from multiple native-UI threads (e.g.
 *     Tauri's async command executor) do not need external locking.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Schema/ABI version. Bump on any breaking change to this header so a
 * mismatched glue layer fails loudly at startup instead of corrupting
 * memory silently. */
#define ARKDOWN_CORE_ABI_VERSION 1

typedef enum ArkTheme {
    ARK_THEME_LIGHT = 0,
    ARK_THEME_DARK = 1,
} ArkTheme;

typedef struct ArkRenderOptions {
    /* Reserved for future knobs (GFM tables, task lists, footnotes,
     * math, line-number gutters, etc.) without breaking the ABI —
     * add fields at the end and bump ARKDOWN_CORE_ABI_VERSION only
     * when removing or reordering one. */
    int enable_tables;
    int enable_task_lists;
    int enable_fenced_code;
    ArkTheme theme_hint; /* lets core pick syntax-highlight classes */
} ArkRenderOptions;

typedef struct ArkRenderResult {
    /* UTF-8, NUL-terminated HTML fragment (no <html>/<body> wrapper —
     * the shell owns the document shell and injects this into a
     * container element). Null on failure. */
    char* html;
    /* Null on success; UTF-8, NUL-terminated human-readable message
     * on failure. html and error are mutually exclusive. */
    char* error;
    /* Milliseconds spent in core parsing/rendering, measured with a
     * monotonic clock. For the perf HUD / regression tracking, not
     * for correctness. */
    double elapsed_ms;
}  ArkRenderResult;

/* Returns ARKDOWN_CORE_ABI_VERSION. Call once at startup; abort the
 * glue layer's init if this does not match the version it was built
 * against. */
int ark_abi_version(void);

/* Renders a UTF-8 Markdown document to an HTML fragment.
 *
 * `input` must be a valid UTF-8, NUL-terminated string; `input_len` is
 * its length in bytes excluding the NUL (pass strlen(input) or the
 * known byte length — callers crossing an FFI boundary from a
 * length-prefixed string, e.g. a Rust &str, should prefer passing the
 * length directly rather than relying on a NUL that may not exist).
 *
 * Returns an ArkRenderResult by value (flat struct, no caller-visible
 * heap allocation for the struct itself). The caller MUST pass the
 * result to ark_render_result_free exactly once.
 */
ArkRenderResult ark_render_markdown(const char* input,
                                    size_t input_len,
                                    const ArkRenderOptions* options);

/* Frees the heap memory owned by an ArkRenderResult's fields. Safe to
 * call on a zeroed/already-freed result (idempotent, sets fields to
 * NULL after freeing). Does NOT free the ArkRenderResult struct itself
 * since it is returned/stored by value. */
void ark_render_result_free(ArkRenderResult* result);

/* Convenience accessor so glue languages that cannot easily read
 * struct-of-pointers-by-value (some JNI/WASM bridges) can fetch a
 * single owned copy of just the HTML, or NULL. Caller frees with
 * ark_string_free. */
char* ark_render_markdown_to_string(const char* input,
                                    size_t input_len,
                                    const ArkRenderOptions* options);

/* Frees a string returned by any ark_*_to_string function. */
void ark_string_free(char* s);

#ifdef __cplusplus
}
#endif

#endif /* ARKDOWN_CORE_H */
