#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace nmf {

class MarkdownDocument;

enum class LinkKind {
    Web,          // http, https and mailto: for the browser or mail client
    OtherScheme,  // any other scheme, such as tel: or vscode:
    Anchor,       // #heading-slug
    LocalFile,    // relative or absolute path, or a file: URL
};

struct MarkdownLink {
    std::string text;      // link text (empty for autolinks/bare URLs)
    std::string target;    // raw destination (before %-decoding)
    std::string reference; // reference id for [text][id] style; empty otherwise
    bool isImage{false};
    size_t start{0};       // byte offsets within the line
    size_t end{0};
};

// Find the link containing byteColumn on this line: inline [t](u), image
// ![t](u), autolink <scheme:...>, reference [t][id] / [id][], or a bare
// http(s) URL. Returns the innermost/first match containing the column.
std::optional<MarkdownLink> LinkAtPosition(const std::string& line, size_t byteColumn);

// All links on a line, in order (same forms as LinkAtPosition).
std::vector<MarkdownLink> LinksOnLine(const std::string& line);

// Resolve "[id]: url" reference definitions (case-insensitive id).
std::optional<std::string> ResolveReference(const std::vector<std::string>& lines, const std::string& id);

LinkKind ClassifyLinkTarget(const std::string& target);

// Percent-decoding; malformed sequences are kept as they are.
std::string PercentDecode(const std::string& value);

// Split a link to a local file into its decoded path and "#fragment"; a
// "?query" is dropped.
struct LocalTarget {
    std::string path;
    std::string fragment;
};
LocalTarget SplitLocalTarget(const std::string& target);

// The file a local link points to. Relative paths start at the document's
// folder; "/path" starts at the enclosing Git repository, like on GitHub.
std::filesystem::path ResolveLocalPath(const std::wstring& documentPath, const std::string& decodedPath);

// A network path on a server other than the document's own. Merely looking at
// such a file signs in to that server, so it takes the user's consent.
bool IsOnForeignServer(const std::filesystem::path& path, const std::wstring& documentPath);

// Whether opening the file with its default app only displays it. Everything
// else belongs in the editor: a link must never run a program or script.
bool IsViewableDocument(const std::filesystem::path& path);

// 0-based line that "#fragment" points to: a heading, or raw HTML carrying
// that id or name. -1 when there is none.
class AnchorIndex {
public:
    explicit AnchorIndex(const MarkdownDocument& document);
    int Find(const std::string& fragment) const;

private:
    std::vector<std::pair<std::string, int>> anchors_;  // sorted by name
};

struct LinkIssue {
    int line{0};
    std::string target;
    std::string reason;
};

struct LinkReport {
    int links{0};
    int unchecked{0};  // web links, other schemes and foreign servers
    std::vector<LinkIssue> issues;
};

// Checks every link and image outside code: missing files, headings, link
// destinations and reference definitions.
LinkReport CheckDocumentLinks(const MarkdownDocument& document, const std::wstring& documentPath);

}  // namespace nmf
