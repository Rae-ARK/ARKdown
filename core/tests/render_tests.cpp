// Dependency-free test runner: deliberately not linked against gtest/Catch2
// so `ci.yml` can run the whole core test suite with nothing installed
// beyond a C++17 compiler. If the suite grows past "a few dozen cases",
// migrate to Catch2 (single header) rather than hand-rolling further.

#include "../src/markdown_render.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

int g_failures = 0;
int g_checks = 0;

void expect_contains(const std::string& haystack, const std::string& needle, const char* label) {
    g_checks++;
    if (haystack.find(needle) == std::string::npos) {
        g_failures++;
        std::fprintf(stderr, "FAIL [%s]: expected to find:\n  %s\nin:\n  %s\n",
                     label, needle.c_str(), haystack.c_str());
    }
}

void expect_eq(const std::string& actual, const std::string& expected, const char* label) {
    g_checks++;
    if (actual != expected) {
        g_failures++;
        std::fprintf(stderr, "FAIL [%s]:\n  expected: %s\n  actual:   %s\n",
                     label, expected.c_str(), actual.c_str());
    }
}

std::string render(const std::string& md, arkdown::RenderOptions opts = {}) {
    arkdown::MarkdownRenderer r(opts);
    return r.render(md);
}

} // namespace

int main() {
    expect_contains(render("# Hello"), "<h1>Hello</h1>", "heading h1");
    expect_contains(render("### Three"), "<h3>Three</h3>", "heading h3");
    expect_contains(render("plain paragraph"), "<p>plain paragraph</p>", "paragraph");
    expect_contains(render("**bold**"), "<strong>bold</strong>", "strong");
    expect_contains(render("*em*"), "<em>em</em>", "emphasis");
    expect_contains(render("`code`"), "<code>code</code>", "inline code");
    expect_contains(render("[link](https://example.com)"),
                     "<a href=\"https://example.com\"", "link href");
    expect_contains(render("- one\n- two"), "<ul>", "unordered list open");
    expect_contains(render("- one\n- two"), "<li>one</li>", "unordered list item");
    expect_contains(render("1. one\n2. two"), "<ol>", "ordered list open");
    expect_contains(render("> quoted"), "<blockquote>", "blockquote");
    expect_contains(render("---"), "<hr/>", "thematic break");
    expect_contains(render("```cpp\nint x;\n```"), "language-cpp", "fenced code lang class");
    expect_contains(render("```cpp\nint x;\n```"), "int x;", "fenced code content");
    expect_contains(render("- [x] done\n- [ ] todo"), "checked", "task list checked");
    expect_contains(render("<script>alert(1)</script>"), "&lt;script&gt;",
                     "HTML in source is escaped, not executed");
    expect_contains(render("| a | b |\n|---|---|\n| 1 | 2 |"), "<table>", "table");
    expect_contains(render("| a | b |\n|---|---|\n| 1 | 2 |"), "<td>1</td>", "table cell");

    std::fprintf(stdout, "%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
