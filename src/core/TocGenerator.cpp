#include "core/TocGenerator.h"

#include "core/MarkdownDocument.h"
#include "core/MarkdownOutline.h"
#include "core/TableEditing.h"

#include <algorithm>
#include <cctype>
#include <cmark-gfm.h>

namespace nmf {
namespace {

std::string TrimAscii(const std::string& value) {
    size_t begin = 0;
    size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }
    return value.substr(begin, end - begin);
}

std::string ToLowerAscii(std::string value) {
    for (auto& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

bool IsBlank(const std::string& line) {
    return TrimAscii(line).empty();
}

struct MarkerRange {
    int start{-1};  // line of <!-- toc -->
    int end{-1};    // line of <!-- /toc -->
    bool Found() const {
        return start >= 0 && end > start;
    }
};

MarkerRange FindTocMarkers(const std::vector<std::string>& lines, const BlockMap& blocks) {
    MarkerRange range;
    for (int index = 0; index < static_cast<int>(lines.size()); ++index) {
        if (blocks.IsCode(index)) {
            continue;  // an example of the markers, not the markers
        }
        const auto trimmed = ToLowerAscii(TrimAscii(lines[static_cast<size_t>(index)]));
        if (range.start < 0 && trimmed == kTocStartMarker) {
            range.start = index;
        } else if (range.start >= 0 && trimmed == kTocEndMarker) {
            range.end = index;
            break;
        }
    }
    return range;
}

bool IsWordCharacter(char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || static_cast<unsigned char>(ch) >= 0x80;
}

// Heading text is plain text; escape whatever Markdown would interpret again
// inside the link, and leave harmless characters such as snake_case readable.
std::string EscapeLinkText(const std::string& text) {
    int depth = 0;
    bool balanced = true;
    for (const char ch : text) {
        depth += ch == '[' ? 1 : ch == ']' ? -1 : 0;
        balanced = balanced && depth >= 0;
    }
    balanced = balanced && depth == 0;

    std::string escaped;
    for (size_t index = 0; index < text.size(); ++index) {
        const char ch = text[index];
        const char previous = index > 0 ? text[index - 1] : ' ';
        const char next = index + 1 < text.size() ? text[index + 1] : ' ';
        bool escape = false;
        switch (ch) {
            case '\\':
            case '`':
            case '*':
                escape = true;
                break;
            case '_':
                escape = !(IsWordCharacter(previous) && IsWordCharacter(next));
                break;
            case '~':
                escape = previous == '~' || next == '~';
                break;
            case '[':
            case ']':
                escape = !balanced;
                break;
            case '<':
                escape = IsWordCharacter(next) || next == '/' || next == '!' || next == '?';
                break;
            case '&':
                escape = IsWordCharacter(next) || next == '#';
                break;
            default:
                break;
        }
        if (escape) {
            escaped.push_back('\\');
        }
        escaped.push_back(ch);
    }
    return escaped;
}

struct BulletMarker {
    int line{0};
    size_t column{0};
    char marker{'-'};
};

// The marker every bullet should have. Neighbouring lists are told apart only
// by their markers, so a list right after another one gets "*" instead.
std::vector<BulletMarker> NormalizedBullets(const MarkdownDocument& document) {
    std::vector<BulletMarker> bullets;
    cmark_iter* iter = cmark_iter_new(document.Root());
    cmark_event_type event;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iter);
        if (event != CMARK_EVENT_ENTER || cmark_node_get_type(node) != CMARK_NODE_LIST || cmark_node_get_list_type(node) != CMARK_BULLET_LIST) {
            continue;
        }
        int preceding = 0;
        for (cmark_node* sibling = cmark_node_previous(node); sibling != nullptr && cmark_node_get_type(sibling) == CMARK_NODE_LIST && cmark_node_get_list_type(sibling) == CMARK_BULLET_LIST; sibling = cmark_node_previous(sibling)) {
            ++preceding;
        }
        for (cmark_node* item = cmark_node_first_child(node); item != nullptr; item = cmark_node_next(item)) {
            const int line = cmark_node_get_start_line(item) - 1;
            const int column = cmark_node_get_start_column(item) - 1;
            if (line >= 0 && column >= 0) {
                bullets.push_back({line, static_cast<size_t>(column), preceding % 2 == 0 ? '-' : '*'});
            }
        }
    }
    cmark_iter_free(iter);
    return bullets;
}

}  // namespace

std::vector<std::string> BuildTocLines(const std::vector<std::string>& documentLines) {
    const MarkdownDocument document(documentLines);
    const auto markers = FindTocMarkers(documentLines, BlockMap(document));
    const MarkdownOutline outline(document);

    const auto h1Count = std::count_if(outline.Headings().begin(), outline.Headings().end(), [](const auto& heading) { return heading.level == 1; });
    bool skippedTitle = false;
    std::vector<MarkdownHeading> headings;
    for (const auto& heading : outline.Headings()) {
        if (markers.Found() && heading.line >= markers.start && heading.line <= markers.end) {
            continue;
        }
        if (!skippedTitle && heading.level == 1 && h1Count == 1 && headings.empty()) {
            skippedTitle = true;  // single H1 = document title
            continue;
        }
        headings.push_back(heading);
    }
    if (headings.empty()) {
        return {};
    }

    const int minLevel = std::min_element(headings.begin(), headings.end(), [](const auto& a, const auto& b) { return a.level < b.level; })->level;
    std::vector<std::string> toc;
    toc.reserve(headings.size());
    for (const auto& heading : headings) {
        std::string line(static_cast<size_t>(heading.level - minLevel) * 2, ' ');
        line += "- [" + EscapeLinkText(heading.text) + "](#" + heading.anchorId + ")";
        toc.push_back(std::move(line));
    }
    return toc;
}

std::vector<std::string> UpdateToc(const std::vector<std::string>& documentLines, int caretLine, bool& changed) {
    const auto toc = BuildTocLines(documentLines);
    const MarkdownDocument document(documentLines);
    const auto markers = FindTocMarkers(documentLines, BlockMap(document));

    std::vector<std::string> result;
    result.reserve(documentLines.size() + toc.size() + 2);
    if (markers.Found()) {
        result.assign(documentLines.begin(), documentLines.begin() + markers.start + 1);
        result.insert(result.end(), toc.begin(), toc.end());
        result.insert(result.end(), documentLines.begin() + markers.end, documentLines.end());
    } else {
        // Never split the front matter: it only counts at the very top.
        const int insertAt = std::clamp(caretLine, document.Frontmatter().endLine + 1, static_cast<int>(documentLines.size()));
        result.assign(documentLines.begin(), documentLines.begin() + insertAt);
        result.push_back(kTocStartMarker);
        result.insert(result.end(), toc.begin(), toc.end());
        result.push_back(kTocEndMarker);
        result.insert(result.end(), documentLines.begin() + insertAt, documentLines.end());
    }
    changed = result != documentLines;
    return result;
}

std::vector<std::string> CleanupDocumentLines(std::vector<std::string> lines, const CleanupOptions& options) {
    const MarkdownDocument document(lines);
    const BlockMap blocks(document);
    const int count = static_cast<int>(lines.size());

    if (options.normalizeBulletMarkers) {
        for (const auto& bullet : NormalizedBullets(document)) {
            auto& line = lines[static_cast<size_t>(bullet.line)];
            if (bullet.column < line.size() && (line[bullet.column] == '*' || line[bullet.column] == '+' || line[bullet.column] == '-')) {
                line[bullet.column] = bullet.marker;
            }
        }
    }

    if (options.trimTrailingWhitespace) {
        for (int index = 0; index < count; ++index) {
            if (blocks.IsVerbatim(index) || blocks.IsInsideInline(index)) {
                continue;
            }
            auto& line = lines[static_cast<size_t>(index)];
            const auto contentEnd = line.find_last_not_of(" \t");
            if (contentEnd == std::string::npos) {
                line.clear();
                continue;
            }
            const bool hardBreak = blocks.ContinuesParagraph(index) && line.size() >= contentEnd + 3 && line.compare(line.size() - 2, 2, "  ") == 0;
            line.resize(contentEnd + 1);
            if (hardBreak) {
                line += "  ";
            }
        }
    }

    if (options.formatTables) {
        for (const auto& range : blocks.Tables()) {
            const std::vector<std::string> rows(lines.begin() + range.first, lines.begin() + range.last + 1);
            if (const auto table = ParseTable(rows)) {
                const auto formatted = FormatTable(*table);
                if (formatted.size() == rows.size()) {
                    std::copy(formatted.begin(), formatted.end(), lines.begin() + range.first);
                }
            }
        }
    }

    // Where a blank line belongs before or after a line. Only blocks at the top
    // level qualify: inside a list, a blank line would make the list loose.
    std::vector<bool> blankBefore(lines.size(), false);
    std::vector<bool> blankAfter(lines.size(), false);
    if (options.blankAroundHeadings) {
        for (const int line : blocks.TopLevelHeadings()) {
            blankBefore[static_cast<size_t>(line)] = true;
            blankAfter[static_cast<size_t>(line)] = true;
        }
    }
    if (options.blankAroundFences) {
        for (const auto& range : blocks.TopLevelFences()) {
            blankBefore[static_cast<size_t>(range.first)] = true;
            blankAfter[static_cast<size_t>(range.last)] = true;
        }
    }

    int end = count;
    while (options.singleFinalNewline && end > 0 && !blocks.IsVerbatim(end - 1) && IsBlank(lines[static_cast<size_t>(end) - 1])) {
        --end;
    }

    std::vector<std::string> result;
    result.reserve(lines.size());
    bool previousBlank = false;
    for (int index = 0; index < end; ++index) {
        const auto& line = lines[static_cast<size_t>(index)];
        const bool blank = !blocks.IsVerbatim(index) && IsBlank(line);
        if (blank && previousBlank && options.collapseBlankLines) {
            continue;
        }
        if (blankBefore[static_cast<size_t>(index)] && !result.empty() && !IsBlank(result.back())) {
            result.push_back("");
        }
        result.push_back(line);
        previousBlank = blank;
        if (blankAfter[static_cast<size_t>(index)] && index + 1 < end && !IsBlank(lines[static_cast<size_t>(index) + 1])) {
            result.push_back("");
            previousBlank = true;
        }
    }

    if (options.singleFinalNewline) {
        result.push_back("");
    }
    return result;
}

}  // namespace nmf
