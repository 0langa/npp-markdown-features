#include "rendering/MarkdownRenderer.h"

#include "core/MarkdownDocument.h"
#include "core/MarkdownOutline.h"

namespace nmf {
namespace {

// cmark emits data-sourcepos="<startline>:<startcol>-<endline>:<endcol>" with
// 1-based lines; outline lines are 0-based, so heading.line + 1 keys the match.
std::string AddHeadingAnchors(std::string body, const MarkdownOutline& outline) {
    size_t searchFrom = 0;
    for (const auto& heading : outline.Headings()) {
        const std::string openTag = "<h" + std::to_string(heading.level);
        const std::string tag = openTag + " data-sourcepos=\"" + std::to_string(heading.line + 1) + ":";
        const auto position = body.find(tag, searchFrom);
        if (position == std::string::npos) {
            continue;
        }
        const std::string idAttribute = " id=\"" + EscapeHtmlText(heading.anchorId) + "\"";
        body.insert(position + openTag.size(), idAttribute);
        searchFrom = position + tag.size() + idAttribute.size();
    }
    return body;
}

}  // namespace

std::string EscapeHtmlText(const std::string& text) {
    std::string escaped;
    escaped.reserve(text.size());
    for (const char ch : text) {
        switch (ch) {
            case '&':
                escaped += "&amp;";
                break;
            case '<':
                escaped += "&lt;";
                break;
            case '>':
                escaped += "&gt;";
                break;
            case '"':
                escaped += "&quot;";
                break;
            case '\'':
                escaped += "&#39;";
                break;
            default:
                escaped.push_back(ch);
                break;
        }
    }
    return escaped;
}

RenderedMarkdown MarkdownRenderer::Render(const std::string& markdownUtf8) const {
    const MarkdownDocument document(markdownUtf8);
    auto body = AddHeadingAnchors(document.RenderHtml(), MarkdownOutline(document));

    // Front matter is not Markdown; show it as text in a collapsible block.
    const auto& frontmatter = document.Frontmatter();
    std::string text;
    for (int line = 1; line < frontmatter.endLine; ++line) {
        text += document.Lines()[static_cast<size_t>(line)] + '\n';
    }
    if (!text.empty()) {
        body = "<details class=\"nmf-frontmatter\" data-sourcepos=\"1:1-" + std::to_string(frontmatter.endLine + 1) + ":3\"><summary>Front matter</summary><pre>"
            + EscapeHtmlText(text) + "</pre></details>\n" + body;
    }
    return {body, BuildDocument(body)};
}

void MarkdownRenderer::SetTheme(std::string theme) {
    if (theme == "light" || theme == "dark") {
        theme_ = std::move(theme);
    } else {
        theme_ = "auto";
    }
}

void MarkdownRenderer::SetCustomCss(std::string cssUtf8) {
    customCss_ = std::move(cssUtf8);
}

const std::string& MarkdownRenderer::CustomCss() const {
    return customCss_;
}

std::string MarkdownRenderer::BuildDocument(const std::string& bodyHtml) const {
    // These styles become part of exported pages, where NOTICE.md lets everybody use them freely.
    static const char kBaseCss[] = R"(
body {
  box-sizing: border-box;
  max-width: 980px;
  margin: 0 auto;
  padding: 28px 36px 64px;
  font-family: "Segoe UI", system-ui, sans-serif;
  font-size: 15px;
  line-height: 1.55;
  color: #202124;
  background: #ffffff;
}
h1, h2, h3, h4 { line-height: 1.25; margin: 1.25em 0 .55em; }
h1 { border-bottom: 1px solid #d7dce2; padding-bottom: .25em; }
pre, code { font-family: Consolas, "Cascadia Mono", monospace; }
pre { overflow: auto; padding: 12px 14px; background: #f5f7f9; border: 1px solid #d7dce2; border-radius: 6px; }
code { background: #f5f7f9; padding: .1em .3em; border-radius: 4px; }
pre code { padding: 0; background: transparent; }
table { border-collapse: collapse; width: 100%; margin: 1em 0; }
th, td { border: 1px solid #d7dce2; padding: 6px 9px; }
blockquote { margin-left: 0; padding-left: 1em; border-left: 4px solid #c7ced8; color: #555; }
img { max-width: 100%; height: auto; }
a { color: #0b57d0; }
li.task-list-item { list-style-type: none; }
li.task-list-item input[type="checkbox"] { margin: 0 .45em .1em -1.35em; vertical-align: middle; }
section.footnotes { margin-top: 2em; padding-top: .75em; border-top: 1px solid #d7dce2; font-size: .92em; }
.nmf-mermaid { overflow-x: auto; text-align: center; margin: 1em 0; }
.nmf-mermaid svg { max-width: 100%; height: auto; }
details.nmf-frontmatter { margin: 0 0 1.25em; padding: .4em .8em; background: #f5f7f9; border: 1px solid #d7dce2; border-radius: 6px; font-size: .9em; }
details.nmf-frontmatter summary { cursor: pointer; color: #555; }
details.nmf-frontmatter pre { margin: .5em 0 .25em; border: none; background: transparent; padding: 0; }
.hljs-comment, .hljs-quote { color: #6a737d; }
.hljs-keyword, .hljs-selector-tag, .hljs-subst { color: #d73a49; }
.hljs-string, .hljs-attr, .hljs-regexp, .hljs-addition { color: #032f62; }
.hljs-number, .hljs-literal, .hljs-variable, .hljs-template-variable { color: #005cc5; }
.hljs-title, .hljs-name, .hljs-section, .hljs-selector-id { color: #6f42c1; }
.hljs-built_in, .hljs-type, .hljs-class .hljs-title { color: #e36209; }
.hljs-meta, .hljs-symbol, .hljs-bullet { color: #22863a; }
.hljs-emphasis { font-style: italic; }
.hljs-strong { font-weight: bold; }
)";
    static const char kDarkCss[] = R"(
body { color: #e6e6e6; background: #1f1f1f; }
a { color: #8ab4f8; }
pre, code { background: #2b2f36; }
th, td, h1, pre { border-color: #454b55; }
blockquote { border-left-color: #5f6670; color: #c8c8c8; }
section.footnotes { border-top-color: #454b55; }
details.nmf-frontmatter { background: #2b2f36; border-color: #454b55; }
details.nmf-frontmatter summary { color: #b8b8b8; }
.hljs-comment, .hljs-quote { color: #8b949e; }
.hljs-keyword, .hljs-selector-tag, .hljs-subst { color: #ff7b72; }
.hljs-string, .hljs-attr, .hljs-regexp, .hljs-addition { color: #a5d6ff; }
.hljs-number, .hljs-literal, .hljs-variable, .hljs-template-variable { color: #79c0ff; }
.hljs-title, .hljs-name, .hljs-section, .hljs-selector-id { color: #d2a8ff; }
.hljs-built_in, .hljs-type, .hljs-class .hljs-title { color: #ffa657; }
.hljs-meta, .hljs-symbol, .hljs-bullet { color: #7ee787; }
)";

    std::string document;
    document.reserve(bodyHtml.size() + 8192);
    document += "<!doctype html><html><head><meta charset=\"utf-8\"><style>\n";
    if (theme_ == "dark") {
        document += ":root { color-scheme: dark; }\n";
        document += kBaseCss;
        document += kDarkCss;
    } else if (theme_ == "light") {
        document += ":root { color-scheme: light; }\n";
        document += kBaseCss;
    } else {
        document += ":root { color-scheme: light dark; }\n";
        document += kBaseCss;
        document += "@media (prefers-color-scheme: dark) {\n";
        document += kDarkCss;
        document += "}\n";
    }
    if (!customCss_.empty()) {
        document += "/* user custom css */\n";
        document += customCss_;
        document += "\n";
    }
    document += "</style></head><body>";
    document += bodyHtml;
    document += "</body></html>";
    return document;
}

}  // namespace nmf
