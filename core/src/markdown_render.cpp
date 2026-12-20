#include "markdown_render.h"

#include <sstream>
#include <vector>
#include <cctype>

namespace arkdown {

namespace {

std::string_view trim(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) start++;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) end--;
    return s.substr(start, end - start);
}

size_t leading_spaces(std::string_view s) {
    size_t n = 0;
    while (n < s.size() && s[n] == ' ') n++;
    return n;
}

std::vector<std::string_view> split_lines(std::string_view text) {
    std::vector<std::string_view> lines;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string_view::npos) {
            lines.push_back(text.substr(pos));
            break;
        }
        std::string_view line = text.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        lines.push_back(line);
        pos = nl + 1;
    }
    return lines;
}

} // namespace

MarkdownRenderer::MarkdownRenderer(RenderOptions options) : options_(options) {}

std::string MarkdownRenderer::escape_html(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

bool MarkdownRenderer::is_blank(std::string_view line) {
    return trim(line).empty();
}

int MarkdownRenderer::heading_level(std::string_view line, std::string_view* out_text) {
    size_t i = 0;
    while (i < line.size() && i < 6 && line[i] == '#') i++;
    if (i == 0 || i >= line.size() || line[i] != ' ') return 0;
    if (out_text) *out_text = trim(line.substr(i + 1));
    return static_cast<int>(i);
}

bool MarkdownRenderer::is_thematic_break(std::string_view line) {
    std::string_view t = trim(line);
    if (t.size() < 3) return false;
    char c = t[0];
    if (c != '-' && c != '*' && c != '_') return false;
    for (char ch : t) {
        if (ch != c && ch != ' ') return false;
    }
    return true;
}

bool MarkdownRenderer::is_fence(std::string_view line, std::string* out_lang) {
    std::string_view t = trim(line);
    if (t.size() < 3) return false;
    if (t.substr(0, 3) != "```" && t.substr(0, 3) != "~~~") return false;
    if (out_lang) *out_lang = std::string(trim(t.substr(3)));
    return true;
}

bool MarkdownRenderer::is_blockquote(std::string_view line, std::string_view* out_rest) {
    std::string_view t = line;
    size_t sp = leading_spaces(t);
    if (sp >= t.size() || t[sp] != '>') return false;
    size_t rest_start = sp + 1;
    if (rest_start < t.size() && t[rest_start] == ' ') rest_start++;
    if (out_rest) *out_rest = t.substr(rest_start);
    return true;
}

bool MarkdownRenderer::is_unordered_item(std::string_view line, std::string_view* out_rest) {
    size_t sp = leading_spaces(line);
    if (sp > 3 || sp >= line.size()) return false;
    char c = line[sp];
    if ((c != '-' && c != '*' && c != '+')) return false;
    if (sp + 1 >= line.size() || line[sp + 1] != ' ') return false;
    if (out_rest) *out_rest = line.substr(sp + 2);
    return true;
}

bool MarkdownRenderer::is_ordered_item(std::string_view line, std::string_view* out_rest, std::string* out_marker) {
    size_t sp = leading_spaces(line);
    size_t i = sp;
    size_t digits_start = i;
    while (i < line.size() && std::isdigit(static_cast<unsigned char>(line[i]))) i++;
    if (i == digits_start || i >= line.size()) return false;
    if (line[i] != '.' && line[i] != ')') return false;
    i++;
    if (i >= line.size() || line[i] != ' ') return false;
    if (out_marker) *out_marker = std::string(line.substr(digits_start, i - digits_start));
    if (out_rest) *out_rest = line.substr(i + 1);
    return true;
}

bool MarkdownRenderer::is_table_row(std::string_view line) {
    std::string_view t = trim(line);
    return t.find('|') != std::string_view::npos;
}

bool MarkdownRenderer::is_table_delimiter_row(std::string_view line) {
    std::string_view t = trim(line);
    if (t.empty()) return false;
    bool saw_dash = false;
    for (char c : t) {
        if (c == '-') { saw_dash = true; continue; }
        if (c == '|' || c == ':' || c == ' ') continue;
        return false;
    }
    return saw_dash;
}

std::string MarkdownRenderer::render_inline(std::string_view text) const {
    std::string out;
    out.reserve(text.size() + 16);
    size_t i = 0;
    const size_t n = text.size();

    auto flush_escaped = [&](size_t from, size_t to) {
        out += escape_html(text.substr(from, to - from));
    };

    size_t run_start = 0;
    while (i < n) {
        // Hard line break: two trailing spaces before end-of-line already
        // split by the caller, so here we only handle explicit "  \n"
        // inside a single logical line — not applicable post-split, kept
        // as a no-op marker for clarity.

        // Inline code span: `code`
        if (text[i] == '`') {
            size_t j = i + 1;
            while (j < n && text[j] != '`') j++;
            if (j < n) {
                flush_escaped(run_start, i);
                out += "<code>";
                out += escape_html(text.substr(i + 1, j - i - 1));
                out += "</code>";
                i = j + 1;
                run_start = i;
                continue;
            }
        }

        // Strong emphasis: **text** or __text__
        if (i + 1 < n && (text[i] == '*' || text[i] == '_') && text[i] == text[i + 1]) {
            char marker = text[i];
            std::string close(2, marker);
            size_t j = text.find(close, i + 2);
            if (j != std::string_view::npos && j > i + 2) {
                flush_escaped(run_start, i);
                out += "<strong>";
                out += render_inline(text.substr(i + 2, j - i - 2));
                out += "</strong>";
                i = j + 2;
                run_start = i;
                continue;
            }
        }

        // Emphasis: *text* or _text_
        if ((text[i] == '*' || text[i] == '_')) {
            char marker = text[i];
            size_t j = text.find(marker, i + 1);
            if (j != std::string_view::npos && j > i + 1) {
                flush_escaped(run_start, i);
                out += "<em>";
                out += render_inline(text.substr(i + 1, j - i - 1));
                out += "</em>";
                i = j + 1;
                run_start = i;
                continue;
            }
        }

        // Link: [text](url)
        if (text[i] == '[') {
            size_t close_bracket = text.find(']', i + 1);
            if (close_bracket != std::string_view::npos &&
                close_bracket + 1 < n && text[close_bracket + 1] == '(') {
                size_t close_paren = text.find(')', close_bracket + 2);
                if (close_paren != std::string_view::npos) {
                    flush_escaped(run_start, i);
                    std::string_view label = text.substr(i + 1, close_bracket - i - 1);
                    std::string_view url = text.substr(close_bracket + 2, close_paren - close_bracket - 2);
                    out += "<a href=\"";
                    out += escape_html(url);
                    out += "\" rel=\"noopener noreferrer\">";
                    out += render_inline(label);
                    out += "</a>";
                    i = close_paren + 1;
                    run_start = i;
                    continue;
                }
            }
        }

        i++;
    }
    flush_escaped(run_start, n);
    return out;
}

std::string MarkdownRenderer::render(std::string_view markdown) const {
    std::vector<std::string_view> lines = split_lines(markdown);
    std::ostringstream html;

    enum class ListType { None, Unordered, Ordered };
    ListType list_type = ListType::None;
    bool in_blockquote = false;
    bool in_fence = false;
    std::string fence_lang;

    auto close_list = [&]() {
        if (list_type == ListType::Unordered) html << "</ul>\n";
        if (list_type == ListType::Ordered) html << "</ol>\n";
        list_type = ListType::None;
    };
    auto close_blockquote = [&]() {
        if (in_blockquote) { html << "</blockquote>\n"; in_blockquote = false; }
    };

    size_t idx = 0;
    std::vector<std::string> paragraph_buf;

    auto flush_paragraph = [&]() {
        if (paragraph_buf.empty()) return;
        close_list();
        close_blockquote();
        std::string joined;
        for (size_t k = 0; k < paragraph_buf.size(); ++k) {
            if (k) joined += '\n';
            joined += paragraph_buf[k];
        }
        html << "<p>" << render_inline(joined) << "</p>\n";
        paragraph_buf.clear();
    };

    while (idx < lines.size()) {
        std::string_view line = lines[idx];

        // Fenced code blocks take priority and consume raw lines verbatim.
        std::string fence_lang_candidate;
        if (options_.enable_fenced_code && is_fence(line, &fence_lang_candidate)) {
            flush_paragraph();
            close_list();
            close_blockquote();
            if (!in_fence) {
                in_fence = true;
                fence_lang = fence_lang_candidate;
                html << "<pre><code";
                if (!fence_lang.empty()) {
                    html << " class=\"language-" << escape_html(fence_lang) << "\"";
                }
                html << ">";
            } else {
                in_fence = false;
                html << "</code></pre>\n";
            }
            idx++;
            continue;
        }
        if (in_fence) {
            html << escape_html(line) << "\n";
            idx++;
            continue;
        }

        if (is_blank(line)) {
            flush_paragraph();
            close_list();
            close_blockquote();
            idx++;
            continue;
        }

        std::string_view heading_text;
        int level = heading_level(line, &heading_text);
        if (level > 0) {
            flush_paragraph();
            close_list();
            close_blockquote();
            html << "<h" << level << ">" << render_inline(heading_text) << "</h" << level << ">\n";
            idx++;
            continue;
        }

        if (is_thematic_break(line)) {
            flush_paragraph();
            close_list();
            close_blockquote();
            html << "<hr/>\n";
            idx++;
            continue;
        }

        if (options_.enable_tables && is_table_row(line) && idx + 1 < lines.size() &&
            is_table_delimiter_row(lines[idx + 1])) {
            flush_paragraph();
            close_list();
            close_blockquote();
            html << "<table>\n<thead>\n<tr>\n";
            // naive split on unescaped '|'
            std::string_view header = trim(line);
            if (!header.empty() && header.front() == '|') header.remove_prefix(1);
            if (!header.empty() && header.back() == '|') header.remove_suffix(1);
            size_t p = 0;
            while (p <= header.size()) {
                size_t bar = header.find('|', p);
                std::string_view cell = (bar == std::string_view::npos) ? header.substr(p) : header.substr(p, bar - p);
                html << "<th>" << render_inline(trim(cell)) << "</th>\n";
                if (bar == std::string_view::npos) break;
                p = bar + 1;
            }
            html << "</tr>\n</thead>\n<tbody>\n";
            idx += 2; // header + delimiter
            while (idx < lines.size() && is_table_row(lines[idx]) && !is_blank(lines[idx])) {
                std::string_view row = trim(lines[idx]);
                if (!row.empty() && row.front() == '|') row.remove_prefix(1);
                if (!row.empty() && row.back() == '|') row.remove_suffix(1);
                html << "<tr>\n";
                size_t rp = 0;
                while (rp <= row.size()) {
                    size_t bar = row.find('|', rp);
                    std::string_view cell = (bar == std::string_view::npos) ? row.substr(rp) : row.substr(rp, bar - rp);
                    html << "<td>" << render_inline(trim(cell)) << "</td>\n";
                    if (bar == std::string_view::npos) break;
                    rp = bar + 1;
                }
                html << "</tr>\n";
                idx++;
            }
            html << "</tbody>\n</table>\n";
            continue;
        }

        std::string_view bq_rest;
        if (is_blockquote(line, &bq_rest)) {
            flush_paragraph();
            close_list();
            if (!in_blockquote) { html << "<blockquote>\n"; in_blockquote = true; }
            html << "<p>" << render_inline(bq_rest) << "</p>\n";
            idx++;
            continue;
        }

        std::string_view item_rest;
        if (is_unordered_item(line, &item_rest)) {
            flush_paragraph();
            close_blockquote();
            if (list_type != ListType::Unordered) { close_list(); html << "<ul>\n"; list_type = ListType::Unordered; }
            if (options_.enable_task_lists &&
                item_rest.size() >= 3 && item_rest[0] == '[' && item_rest[2] == ']' &&
                (item_rest[1] == ' ' || item_rest[1] == 'x' || item_rest[1] == 'X')) {
                bool checked = (item_rest[1] == 'x' || item_rest[1] == 'X');
                std::string_view label = trim(item_rest.substr(3));
                html << "<li><label><input type=\"checkbox\" disabled"
                     << (checked ? " checked" : "") << "/> "
                     << render_inline(label) << "</label></li>\n";
            } else {
                html << "<li>" << render_inline(item_rest) << "</li>\n";
            }
            idx++;
            continue;
        }

        std::string marker;
        if (is_ordered_item(line, &item_rest, &marker)) {
            flush_paragraph();
            close_blockquote();
            if (list_type != ListType::Ordered) { close_list(); html << "<ol>\n"; list_type = ListType::Ordered; }
            html << "<li>" << render_inline(item_rest) << "</li>\n";
            idx++;
            continue;
        }

        // Plain paragraph text — accumulate contiguous lines.
        close_list();
        close_blockquote();
        paragraph_buf.push_back(std::string(line));
        idx++;
    }

    flush_paragraph();
    close_list();
    close_blockquote();
    if (in_fence) html << "</code></pre>\n"; // unterminated fence: close gracefully

    return html.str();
}

} // namespace arkdown
