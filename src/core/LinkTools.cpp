#include "core/LinkTools.h"

#include "core/MarkdownDocument.h"
#include "core/MarkdownOutline.h"
#include "core/Strings.h"

#include <algorithm>
#include <cctype>
#include <cmark-gfm.h>
#include <map>
#include <set>
#include <utility>

namespace nmf {
namespace {

// Length of a leading "scheme" (without the colon), 0 when there is none. One
// letter is a drive, not a scheme.
size_t SchemeLength(const std::string& target) {
    size_t length = 0;
    while (length < target.size() && (std::isalnum(static_cast<unsigned char>(target[length])) != 0 || target[length] == '+' || target[length] == '-' || target[length] == '.')) {
        ++length;
    }
    const bool scheme = length >= 2 && length < target.size() && target[length] == ':' && std::isalpha(static_cast<unsigned char>(target[0])) != 0;
    return scheme ? length : 0;
}

std::string ToLowerAscii(std::string value) {
    for (auto& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

// Parses one inline link/image starting at line[open] == '['. Returns the
// populated link (without kind classification) or nullopt.
std::optional<MarkdownLink> ParseBracketLink(const std::string& line, size_t open, bool isImage, size_t anchorStart) {
    int depth = 1;
    size_t close = open + 1;
    while (close < line.size() && depth > 0) {
        if (line[close] == '\\') {
            close += 2;
            continue;
        }
        if (line[close] == '[') {
            ++depth;
        } else if (line[close] == ']') {
            --depth;
            if (depth == 0) {
                break;
            }
        }
        ++close;
    }
    if (close >= line.size() || depth != 0) {
        return std::nullopt;
    }
    MarkdownLink link;
    link.isImage = isImage;
    link.text = line.substr(open + 1, close - open - 1);
    link.start = anchorStart;

    if (close + 1 < line.size() && line[close + 1] == '(') {
        // Inline destination, balanced parentheses, optional "title".
        int parens = 1;
        size_t endParen = close + 2;
        while (endParen < line.size() && parens > 0) {
            if (line[endParen] == '\\') {
                endParen += 2;
                continue;
            }
            if (line[endParen] == '(') {
                ++parens;
            } else if (line[endParen] == ')') {
                --parens;
                if (parens == 0) {
                    break;
                }
            }
            ++endParen;
        }
        if (endParen >= line.size() || parens != 0) {
            return std::nullopt;
        }
        std::string destination = line.substr(close + 2, endParen - close - 2);
        // Strip optional title: URL ends at first whitespace unless <wrapped>.
        if (!destination.empty() && destination.front() == '<') {
            const auto closing = destination.find('>');
            if (closing != std::string::npos) {
                destination = destination.substr(1, closing - 1);
            }
        } else {
            const auto space = destination.find_first_of(" \t");
            if (space != std::string::npos) {
                destination = destination.substr(0, space);
            }
        }
        link.target = destination;
        link.end = endParen + 1;
        return link;
    }
    if (close + 1 < line.size() && line[close + 1] == '[') {
        const auto refClose = line.find(']', close + 2);
        if (refClose == std::string::npos) {
            return std::nullopt;
        }
        link.reference = line.substr(close + 2, refClose - close - 2);
        if (link.reference.empty()) {
            link.reference = link.text;  // collapsed [id][]
        }
        link.end = refClose + 1;
        return link;
    }
    return std::nullopt;
}

}  // namespace

std::vector<MarkdownLink> LinksOnLine(const std::string& line) {
    std::vector<MarkdownLink> links;
    size_t index = 0;
    while (index < line.size()) {
        const char ch = line[index];
        if (ch == '\\') {
            index += 2;
            continue;
        }
        if (ch == '!' && index + 1 < line.size() && line[index + 1] == '[') {
            if (auto link = ParseBracketLink(line, index + 1, true, index)) {
                index = link->end;
                links.push_back(std::move(*link));
                continue;
            }
        }
        if (ch == '[') {
            if (auto link = ParseBracketLink(line, index, false, index)) {
                index = link->end;
                links.push_back(std::move(*link));
                continue;
            }
        }
        if (ch == '<') {
            const auto close = line.find('>', index + 1);
            if (close != std::string::npos) {
                const auto inner = line.substr(index + 1, close - index - 1);
                if (SchemeLength(inner) > 0 && inner.find(' ') == std::string::npos) {
                    MarkdownLink link;
                    link.target = inner;
                    link.start = index;
                    link.end = close + 1;
                    links.push_back(std::move(link));
                    index = close + 1;
                    continue;
                }
            }
        }
        if (line.compare(index, 7, "http://") == 0 || line.compare(index, 8, "https://") == 0) {
            size_t end = index;
            while (end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != '<' && line[end] != '>' && line[end] != ']') {
                ++end;
            }
            // A closing parenthesis belongs to the URL only if it was opened there.
            const auto unopened = [&] {
                const auto first = line.begin() + static_cast<ptrdiff_t>(index);
                const auto last = line.begin() + static_cast<ptrdiff_t>(end);
                return line[end - 1] == ')' && std::count(first, last, ')') > std::count(first, last, '(');
            };
            while (end > index && (std::string(".,;:!?*_~'\"").find(line[end - 1]) != std::string::npos || unopened())) {
                --end;
            }
            MarkdownLink link;
            link.target = line.substr(index, end - index);
            link.start = index;
            link.end = end;
            links.push_back(std::move(link));
            index = end;
            continue;
        }
        ++index;
    }
    return links;
}

std::optional<MarkdownLink> LinkAtPosition(const std::string& line, size_t byteColumn) {
    for (const auto& link : LinksOnLine(line)) {
        if (byteColumn >= link.start && byteColumn <= link.end) {
            return link;
        }
    }
    return std::nullopt;
}

namespace {

// "[id]: url" on one line; the id is returned in lower case.
std::optional<std::pair<std::string, std::string>> ParseReferenceDefinition(const std::string& line) {
    const auto open = line.find_first_not_of(" \t");
    if (open == std::string::npos || line[open] != '[') {
        return std::nullopt;
    }
    const auto close = line.find("]:", open + 1);
    const auto start = close == std::string::npos ? close : line.find_first_not_of(" \t", close + 2);
    if (start == std::string::npos) {
        return std::nullopt;
    }
    auto url = line.substr(start, std::min(line.find_first_of(" \t", start), line.size()) - start);
    if (url.size() >= 2 && url.front() == '<' && url.back() == '>') {
        url = url.substr(1, url.size() - 2);
    }
    return std::make_pair(ToLowerAscii(line.substr(open + 1, close - open - 1)), url);
}

}  // namespace

std::optional<std::string> ResolveReference(const std::vector<std::string>& lines, const std::string& id) {
    const auto wanted = ToLowerAscii(id);
    for (const auto& line : lines) {
        if (const auto definition = ParseReferenceDefinition(line); definition && definition->first == wanted) {
            return definition->second;
        }
    }
    return std::nullopt;
}

LinkKind ClassifyLinkTarget(const std::string& target) {
    if (!target.empty() && target[0] == '#') {
        return LinkKind::Anchor;
    }
    if (target.rfind("//", 0) == 0) {
        return LinkKind::Web;  // same scheme as the page it is on
    }
    const auto scheme = ToLowerAscii(target.substr(0, SchemeLength(target)));
    if (scheme == "http" || scheme == "https" || scheme == "mailto") {
        return LinkKind::Web;
    }
    return scheme.empty() || scheme == "file" ? LinkKind::LocalFile : LinkKind::OtherScheme;
}

std::string PercentDecode(const std::string& value) {
    const auto hex = [](char ch) { return std::isxdigit(static_cast<unsigned char>(ch)) != 0; };
    std::string decoded;
    decoded.reserve(value.size());
    for (size_t index = 0; index < value.size(); ++index) {
        if (value[index] == '%' && index + 2 < value.size() && hex(value[index + 1]) && hex(value[index + 2])) {
            decoded.push_back(static_cast<char>(std::stoi(value.substr(index + 1, 2), nullptr, 16)));
            index += 2;
        } else {
            decoded.push_back(value[index]);
        }
    }
    return decoded;
}

LocalTarget SplitLocalTarget(const std::string& target) {
    LocalTarget result;
    auto path = target;
    if (const auto hash = path.find('#'); hash != std::string::npos) {
        result.fragment = path.substr(hash + 1);
        path.resize(hash);
    }
    if (const auto query = path.find('?'); query != std::string::npos) {
        path.resize(query);
    }
    if (ToLowerAscii(path.substr(0, 5)) == "file:") {
        path.erase(0, 5);
        // file:///C:/x is a drive path, file://server/share/x a network path.
        if (path.rfind("///", 0) == 0) {
            path.erase(0, 3);
        }
    }
    result.path = PercentDecode(path);
    return result;
}

std::filesystem::path ResolveLocalPath(const std::wstring& documentPath, const std::string& decodedPath) {
    const std::filesystem::path target(Utf8ToWideLossy(decodedPath));
    if (target.is_absolute()) {
        return target.lexically_normal();
    }
    const auto folder = std::filesystem::path(documentPath).parent_path();
    if (!target.has_root_directory()) {
        return (folder / target).lexically_normal();
    }
    std::error_code ec;
    for (auto root = folder; !root.empty(); root = root.parent_path()) {
        if (std::filesystem::exists(root / L".git", ec)) {
            return (root / target.relative_path()).lexically_normal();
        }
        if (root == root.parent_path()) {
            break;
        }
    }
    return (folder / target).lexically_normal();
}

bool IsOnForeignServer(const std::filesystem::path& path, const std::wstring& documentPath) {
    const auto server = path.root_name().wstring();
    const bool network = server.size() > 2 && (server[0] == L'\\' || server[0] == L'/') && server[0] == server[1];
    return network && ToLower(server) != ToLower(std::filesystem::path(documentPath).root_name().wstring());
}

bool IsViewableDocument(const std::filesystem::path& path) {
    static const std::vector<std::wstring> extensions{
        L".png", L".jpg", L".jpeg", L".gif", L".webp", L".avif", L".bmp", L".ico", L".tif", L".tiff",
        L".pdf", L".docx", L".xlsx", L".pptx", L".odt", L".ods", L".odp", L".epub",
        L".mp3", L".wav", L".ogg", L".flac", L".m4a", L".mp4", L".webm", L".mov", L".mkv", L".avi",
    };
    // A colon would name a hidden stream of the file, which can be a program.
    return path.filename().wstring().find(L':') == std::wstring::npos
        && std::find(extensions.begin(), extensions.end(), ToLower(path.extension().wstring())) != extensions.end();
}

namespace {

// Blanks out `code spans` so their content is not mistaken for links.
std::string WithoutCodeSpans(std::string line) {
    for (size_t index = 0; index < line.size();) {
        if (line[index] != '`') {
            ++index;
            continue;
        }
        const auto open = index;
        const auto content = std::min(line.find_first_not_of('`', open), line.size());
        const std::string fence = line.substr(open, content - open);
        auto close = line.find(fence, content);
        while (close != std::string::npos && close + fence.size() < line.size() && line[close + fence.size()] == '`') {
            close = line.find(fence, line.find_first_not_of('`', close));
        }
        index = content;
        if (close != std::string::npos) {
            index = close + fence.size();
            std::fill(line.begin() + static_cast<ptrdiff_t>(open), line.begin() + static_cast<ptrdiff_t>(index), ' ');
        }
    }
    return line;
}

// Values of id="..." and name="..." in a piece of raw HTML.
std::vector<std::string> HtmlAnchors(const std::string& html) {
    std::vector<std::string> anchors;
    for (const std::string attribute : {"id", "name"}) {
        for (auto position = html.find(attribute); position != std::string::npos; position = html.find(attribute, position + 1)) {
            if (position == 0 || std::isspace(static_cast<unsigned char>(html[position - 1])) == 0) {
                continue;
            }
            auto value = html.find_first_not_of(" \t", position + attribute.size());
            if (value == std::string::npos || html[value] != '=') {
                continue;
            }
            value = html.find_first_not_of(" \t", value + 1);
            if (value == std::string::npos) {
                continue;
            }
            const bool quoted = html[value] == '"' || html[value] == '\'';
            const auto end = quoted ? html.find(html[value], value + 1) : html.find_first_of(" \t\r\n>", value);
            const auto start = quoted ? value + 1 : value;
            if (end != std::string::npos && end > start) {
                anchors.push_back(html.substr(start, end - start));
            }
        }
    }
    return anchors;
}

}  // namespace

AnchorIndex::AnchorIndex(const MarkdownDocument& document) {
    const MarkdownOutline outline(document);
    for (const auto& heading : outline.Headings()) {
        anchors_.emplace_back(ToLowerAscii(heading.anchorId), heading.line);
    }
    cmark_iter* iter = cmark_iter_new(document.Root());
    cmark_event_type event;
    int blockLine = 0;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iter);
        if (event != CMARK_EVENT_ENTER) {
            continue;
        }
        blockLine = std::max(cmark_node_get_start_line(node) - 1, blockLine);
        const auto type = cmark_node_get_type(node);
        const char* literal = type == CMARK_NODE_HTML_BLOCK || type == CMARK_NODE_HTML_INLINE ? cmark_node_get_literal(node) : nullptr;
        if (literal != nullptr) {
            for (const auto& anchor : HtmlAnchors(literal)) {
                anchors_.emplace_back(ToLowerAscii(anchor), blockLine);
            }
        }
    }
    cmark_iter_free(iter);
    std::stable_sort(anchors_.begin(), anchors_.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
}

int AnchorIndex::Find(const std::string& fragment) const {
    const auto wanted = ToLowerAscii(PercentDecode(fragment));
    if (wanted.empty() || wanted == "top") {
        return 0;  // browsers scroll to the top for both
    }
    const auto it = std::lower_bound(anchors_.begin(), anchors_.end(), wanted, [](const auto& entry, const std::string& name) { return entry.first < name; });
    return it != anchors_.end() && it->first == wanted ? it->second : -1;
}

LinkReport CheckDocumentLinks(const MarkdownDocument& document, const std::wstring& documentPath) {
    LinkReport report;
    const AnchorIndex anchors(document);
    std::map<std::string, bool> files;  // many links usually share few files

    const auto readable = [](const std::string& target) { return WideToUtf8(Utf8ToWideLossy(PercentDecode(target))); };
    const auto check = [&](int line, const std::string& target) {
        ++report.links;
        if (target.empty()) {
            report.issues.push_back({line, "(empty)", "empty link destination"});
            return;
        }
        switch (ClassifyLinkTarget(target)) {
            case LinkKind::Web:
            case LinkKind::OtherScheme:
                ++report.unchecked;
                break;
            case LinkKind::Anchor:
                if (anchors.Find(target.substr(1)) < 0) {
                    report.issues.push_back({line, readable(target), "no matching heading"});
                }
                break;
            case LinkKind::LocalFile: {
                const auto local = SplitLocalTarget(target);
                const auto path = ResolveLocalPath(documentPath, local.path);
                if (IsOnForeignServer(path, documentPath)) {
                    ++report.unchecked;
                    break;
                }
                const auto known = files.find(local.path);
                bool exists = local.path.empty();
                if (known != files.end()) {
                    exists = known->second;
                } else if (!exists) {
                    std::error_code ec;
                    exists = std::filesystem::exists(path, ec);
                    files[local.path] = exists;
                }
                if (!exists) {
                    report.issues.push_back({line, readable(target), "file not found"});
                }
                break;
            }
        }
    };

    int blockLine = 0;
    cmark_iter* iter = cmark_iter_new(document.Root());
    cmark_event_type event;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iter);
        if (event != CMARK_EVENT_ENTER) {
            continue;
        }
        const int line = cmark_node_get_start_line(node) - 1;
        if (line >= 0) {
            blockLine = line;
        }
        const auto type = cmark_node_get_type(node);
        if (type == CMARK_NODE_LINK || type == CMARK_NODE_IMAGE) {
            const char* url = cmark_node_get_url(node);
            check(blockLine, url != nullptr ? url : "");
        }
    }
    cmark_iter_free(iter);

    // The parser drops references without a definition, so look for those in
    // the source text.
    const BlockMap blocks(document);
    const auto& lines = document.Lines();
    std::set<std::string> definitions;
    for (const auto& line : lines) {
        if (const auto definition = ParseReferenceDefinition(line)) {
            definitions.insert(definition->first);
        }
    }
    for (int index = 0; index < static_cast<int>(lines.size()); ++index) {
        if (blocks.IsVerbatim(index)) {
            continue;
        }
        for (const auto& link : LinksOnLine(WithoutCodeSpans(lines[static_cast<size_t>(index)]))) {
            if (link.reference.empty() || link.reference[0] == '^') {
                continue;
            }
            if (definitions.count(ToLowerAscii(link.reference)) == 0) {
                report.issues.push_back({index, "[" + link.reference + "]", "unresolved reference"});
            }
        }
    }
    std::stable_sort(report.issues.begin(), report.issues.end(), [](const auto& a, const auto& b) { return a.line < b.line; });
    return report;
}

}  // namespace nmf
