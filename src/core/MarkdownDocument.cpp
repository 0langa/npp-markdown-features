#include "core/MarkdownDocument.h"

#include "core/TableEditing.h"

#include <algorithm>
#include <cctype>
#include <cmark-gfm-core-extensions.h>
#include <cmark-gfm.h>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace nmf {
namespace {

// SOURCEPOS is needed at parse time too: only then does cmark track the end
// line of inline nodes that span lines.
constexpr int kOptions = CMARK_OPT_SOURCEPOS | CMARK_OPT_UNSAFE | CMARK_OPT_FOOTNOTES | CMARK_OPT_VALIDATE_UTF8;

std::string TrimRight(const std::string& value) {
    auto end = value.size();
    while (end > 0 && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }
    return value.substr(0, end);
}

bool IsBlank(const std::string& line) {
    return std::all_of(line.begin(), line.end(), [](unsigned char ch) { return std::isspace(ch) != 0; });
}

size_t FirstNonSpace(const std::string& line) {
    return std::min(line.find_first_not_of(" \t"), line.size());
}

// "===" or "---", possibly behind quote or list markers.
bool IsUnderline(const std::string& line) {
    const auto end = line.find_last_not_of(" \t");
    if (end == std::string::npos || (line[end] != '=' && line[end] != '-')) {
        return false;
    }
    const auto marker = line.find_last_not_of(line[end], end);
    return marker == std::string::npos || line.find_first_not_of(" \t>*+-0123456789.)") > marker;
}

// "key:" or "key: value", optionally quoted. Good enough to tell YAML from prose.
bool LooksLikeYamlKey(const std::string& line) {
    const size_t start = FirstNonSpace(line);
    const auto colon = line.find(':', start);
    if (colon == std::string::npos || colon == start) {
        return false;
    }
    if (colon + 1 < line.size() && line[colon + 1] != ' ' && line[colon + 1] != '\t') {
        return false;
    }
    const char first = line[start];
    if (first == '"' || first == '\'') {
        return true;
    }
    return std::none_of(line.begin() + static_cast<ptrdiff_t>(start), line.begin() + static_cast<ptrdiff_t>(colon), [](char ch) { return ch == ' ' || ch == '\t' || ch == '#' || ch == '`'; });
}

}  // namespace

std::vector<std::string> SplitLines(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    for (size_t index = 0; index < text.size(); ++index) {
        const char ch = text[index];
        if (ch != '\r' && ch != '\n') {
            continue;
        }
        lines.push_back(text.substr(start, index - start));
        if (ch == '\r' && index + 1 < text.size() && text[index + 1] == '\n') {
            ++index;
        }
        start = index + 1;
    }
    lines.push_back(text.substr(start));
    return lines;
}

FrontmatterInfo DetectFrontmatter(const std::vector<std::string>& lines) {
    FrontmatterInfo info;
    if (lines.empty() || TrimRight(lines[0]) != "---") {
        return info;
    }
    bool hasKey = false;
    bool hasContent = false;
    for (int index = 1; index < static_cast<int>(lines.size()); ++index) {
        const auto& line = lines[static_cast<size_t>(index)];
        const auto trimmed = TrimRight(line);
        if (trimmed == "---" || trimmed == "...") {
            if (hasKey || !hasContent) {
                info.present = true;
                info.endLine = index;
            }
            return info;
        }
        const size_t start = FirstNonSpace(line);
        if (start < line.size() && line[start] != '#') {
            hasContent = true;
            hasKey = hasKey || LooksLikeYamlKey(line);
        }
    }
    return info;
}

MarkdownDocument::MarkdownDocument(const std::string& textUtf8) : MarkdownDocument(SplitLines(textUtf8)) {}

MarkdownDocument::MarkdownDocument(std::vector<std::string> lines) : lines_(std::move(lines)), frontmatter_(DetectFrontmatter(lines_)) {
    // Front matter would parse as a rule and a heading. Feeding blank lines
    // instead keeps every following line number intact.
    std::string text;
    for (size_t index = 0; index < lines_.size(); ++index) {
        if (index > 0) {
            text += '\n';
        }
        if (static_cast<int>(index) > frontmatter_.endLine) {
            text += lines_[index];
        }
    }

    cmark_gfm_core_extensions_ensure_registered();
    parser_ = cmark_parser_new(kOptions);
    if (parser_ == nullptr) {
        throw std::runtime_error("Markdown parser could not be created");
    }
    for (const char* extensionName : {"table", "strikethrough", "tasklist", "autolink"}) {
        if (cmark_syntax_extension* extension = cmark_find_syntax_extension(extensionName)) {
            cmark_parser_attach_syntax_extension(parser_, extension);
        }
    }
    cmark_parser_feed(parser_, text.data(), text.size());
    root_ = cmark_parser_finish(parser_);
    if (root_ == nullptr) {
        cmark_parser_free(parser_);
        throw std::runtime_error("Markdown parsing failed");
    }
}

MarkdownDocument::~MarkdownDocument() {
    cmark_node_free(root_);
    cmark_parser_free(parser_);
}

const std::vector<std::string>& MarkdownDocument::Lines() const {
    return lines_;
}

const FrontmatterInfo& MarkdownDocument::Frontmatter() const {
    return frontmatter_;
}

cmark_node* MarkdownDocument::Root() const {
    return root_;
}

std::string MarkdownDocument::RenderHtml() const {
    char* html = cmark_render_html(root_, kOptions, cmark_parser_get_syntax_extensions(parser_));
    std::string body(html != nullptr ? html : "");
    std::free(html);
    return body;
}

BlockMap::BlockMap(const MarkdownDocument& document) : flags_(document.Lines().size(), 0) {
    const auto& lines = document.Lines();
    Mark(0, document.Frontmatter().endLine, kVerbatim);

    cmark_iter* iter = cmark_iter_new(document.Root());
    cmark_event_type event;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        if (event != CMARK_EVENT_ENTER) {
            continue;
        }
        cmark_node* node = cmark_iter_get_node(iter);
        const auto type = cmark_node_get_type(node);
        const int first = cmark_node_get_start_line(node) - 1;
        int last = cmark_node_get_end_line(node) - 1;
        const bool topLevel = cmark_node_parent(node) == document.Root();

        if (type == CMARK_NODE_CODE_BLOCK) {
            int length = 0;
            int offset = 0;
            char fence = 0;
            const bool fenced = cmark_node_get_fenced(node, &length, &offset, &fence) != 0;
            // An indented block's range includes the blank lines after it.
            while (!fenced && last > first && last < static_cast<int>(lines.size()) && IsBlank(lines[static_cast<size_t>(last)])) {
                --last;
            }
            Mark(first, last, kCode | kVerbatim);
            if (fenced && topLevel) {
                topLevelFences_.push_back({first, last});
            }
        } else if (type == CMARK_NODE_HTML_BLOCK) {
            // cmark reports the end one line early for blocks closed by their
            // own end tag, so count the lines of the content instead.
            const char* literal = cmark_node_get_literal(node);
            const std::string content = literal != nullptr ? literal : "";
            Mark(first, first + static_cast<int>(std::count(content.begin(), content.end(), '\n')) - 1, kVerbatim);
        } else if (type == CMARK_NODE_PARAGRAPH) {
            Mark(first, last - 1, kContinuesParagraph);
        } else if (type == CMARK_NODE_HEADING) {
            if (first == last) {
                if (topLevel) {
                    topLevelHeadings_.push_back(first);
                }
            } else {
                // Underlined, possibly with several lines of text. cmark counts
                // one line too many when something follows the heading.
                const bool overshoots = last - 1 > first && last < static_cast<int>(lines.size()) && IsUnderline(lines[static_cast<size_t>(last) - 1]);
                Mark(first, last - (overshoots ? 3 : 2), kContinuesParagraph);
            }
        } else if (type == CMARK_NODE_CODE || type == CMARK_NODE_HTML_INLINE) {
            if (last > first && first >= 0) {
                Mark(first, last - 1, kInsideInline);
            }
        } else if (std::strcmp(cmark_node_get_type_string(node), "table") == 0) {  // an extension type
            // When text precedes the header row directly, cmark reports that
            // text's first line. The delimiter row locates the real header.
            for (int line = std::max(first, 0) + 1; line <= last && line < static_cast<int>(lines.size()); ++line) {
                if (IsTableDelimiterRow(lines[static_cast<size_t>(line)])) {
                    Mark(first, line - 3, kContinuesParagraph);
                    Mark(line - 1, last, kTable);
                    const auto& header = lines[static_cast<size_t>(line - 1)];
                    if (FirstNonSpace(header) + 1 >= static_cast<size_t>(cmark_node_get_start_column(node))) {
                        tables_.push_back({line - 1, last});
                    }
                    break;
                }
            }
        }
    }
    cmark_iter_free(iter);
}

void BlockMap::Mark(int first, int last, unsigned char flags) {
    for (int line = std::max(first, 0); line <= last && line < static_cast<int>(flags_.size()); ++line) {
        flags_[static_cast<size_t>(line)] |= flags;
    }
}

bool BlockMap::Has(int line, Flag flag) const {
    return line >= 0 && line < static_cast<int>(flags_.size()) && (flags_[static_cast<size_t>(line)] & flag) != 0;
}

bool BlockMap::IsCode(int line) const {
    return Has(line, kCode);
}

bool BlockMap::IsVerbatim(int line) const {
    return Has(line, kVerbatim);
}

bool BlockMap::ContinuesParagraph(int line) const {
    return Has(line, kContinuesParagraph);
}

bool BlockMap::IsInsideInline(int line) const {
    return Has(line, kInsideInline);
}

bool BlockMap::IsTable(int line) const {
    return Has(line, kTable);
}

const std::vector<LineRange>& BlockMap::Tables() const {
    return tables_;
}

const std::vector<int>& BlockMap::TopLevelHeadings() const {
    return topLevelHeadings_;
}

const std::vector<LineRange>& BlockMap::TopLevelFences() const {
    return topLevelFences_;
}

}  // namespace nmf
