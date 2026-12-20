#include "arkdown/core.h"
#include "markdown_render.h"

#include <chrono>
#include <cstring>
#include <new>

namespace {

char* dup_cstr(const std::string& s) {
    char* out = new (std::nothrow) char[s.size() + 1];
    if (!out) return nullptr;
    std::memcpy(out, s.data(), s.size());
    out[s.size()] = '\0';
    return out;
}

} // namespace

extern "C" {

int ark_abi_version(void) {
    return ARKDOWN_CORE_ABI_VERSION;
}

ArkRenderResult ark_render_markdown(const char* input,
                                    size_t input_len,
                                    const ArkRenderOptions* options) {
    ArkRenderResult result{};
    result.html = nullptr;
    result.error = nullptr;
    result.elapsed_ms = 0.0;

    if (!input) {
        result.error = dup_cstr("ark_render_markdown: input is null");
        return result;
    }

    arkdown::RenderOptions opts;
    if (options) {
        opts.enable_tables = options->enable_tables != 0;
        opts.enable_task_lists = options->enable_task_lists != 0;
        opts.enable_fenced_code = options->enable_fenced_code != 0;
        opts.dark_theme_hint = options->theme_hint == ARK_THEME_DARK;
    }

    // The C ABI promises callers that no C++ exception ever crosses this
    // boundary (undefined behavior in most host languages, and outright
    // unwinds-into-Rust UB specifically). Anything the renderer throws is
    // caught here and reported through the normal error channel instead.
    try {
        auto start = std::chrono::steady_clock::now();
        arkdown::MarkdownRenderer renderer(opts);
        std::string html = renderer.render(std::string_view(input, input_len));
        auto end = std::chrono::steady_clock::now();

        result.html = dup_cstr(html);
        result.elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
        if (!result.html) {
            result.error = dup_cstr("ark_render_markdown: allocation failed");
        }
    } catch (const std::exception& e) {
        result.error = dup_cstr(std::string("ark_render_markdown: ") + e.what());
    } catch (...) {
        result.error = dup_cstr("ark_render_markdown: unknown internal error");
    }

    return result;
}

void ark_render_result_free(ArkRenderResult* result) {
    if (!result) return;
    delete[] result->html;
    delete[] result->error;
    result->html = nullptr;
    result->error = nullptr;
}

char* ark_render_markdown_to_string(const char* input,
                                    size_t input_len,
                                    const ArkRenderOptions* options) {
    ArkRenderResult r = ark_render_markdown(input, input_len, options);
    char* out = r.html; // transfer ownership to caller (or nullptr on error)
    r.html = nullptr;   // prevent double-free in result_free
    ark_render_result_free(&r);
    return out;
}

void ark_string_free(char* s) {
    delete[] s;
}

} // extern "C"
