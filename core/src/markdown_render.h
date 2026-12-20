#ifndef ARKDOWN_MARKDOWN_RENDER_H
#define ARKDOWN_MARKDOWN_RENDER_H

#include <string>
#include <string_view>

namespace arkdown {

struct RenderOptions {
    bool enable_tables = true;
    bool enable_task_lists = true;
    bool enable_fenced_code = true;
    bool dark_theme_hint = false;
};

// A small, dependency-free block+inline Markdown renderer.
//
// This is intentionally NOT a CommonMark-conformant parser. It covers the
// subset that ARKdown's reading surface needs (headings, paragraphs,
// emphasis, inline code, fenced code blocks, links, lists, blockquotes,
// thematic breaks, hard line breaks, GFM tables and task-list checkboxes)
// with straightforward, auditable control flow instead of a parser
// generator or a vendored third-party dependency.
//
// Swap-out point: if full CommonMark/GFM compliance becomes a real
// requirement, replace this class's internals with a wrapper around
// md4c or cmark-gfm — the public render() signature and the FFI surface
// in core.h do not need to change either way. That boundary is the
// whole point of keeping this behind the C ABI in core.h rather than
// letting Rust or JS call string-munging functions directly.
class MarkdownRenderer {
public:
    explicit MarkdownRenderer(RenderOptions options);

    // Renders a UTF-8 Markdown document to an HTML fragment (no
    // <html>/<body> wrapper). Never throws: internal failures degrade to
    // rendering the offending line as an escaped, pre-formatted fragment
    // rather than propagating a C++ exception toward the FFI boundary.
    std::string render(std::string_view markdown) const;

private:
    RenderOptions options_;

    // --- Inline pass: emphasis, code spans, links, raw-HTML escaping ---
    std::string render_inline(std::string_view text) const;

    // --- Block pass helpers ---
    static bool is_blank(std::string_view line);
    static int heading_level(std::string_view line, std::string_view* out_text);
    static bool is_thematic_break(std::string_view line);
    static bool is_fence(std::string_view line, std::string* out_lang);
    static bool is_blockquote(std::string_view line, std::string_view* out_rest);
    static bool is_unordered_item(std::string_view line, std::string_view* out_rest);
    static bool is_ordered_item(std::string_view line, std::string_view* out_rest, std::string* out_marker);
    static bool is_table_row(std::string_view line);
    static bool is_table_delimiter_row(std::string_view line);

    static std::string escape_html(std::string_view s);
};

} // namespace arkdown

#endif // ARKDOWN_MARKDOWN_RENDER_H
