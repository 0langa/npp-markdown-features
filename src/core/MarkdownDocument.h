#pragma once

#include <string>
#include <vector>

struct cmark_node;
struct cmark_parser;

namespace nmf {

// Splits UTF-8 text into lines (handles \r\n, \n, \r). Text ending in a line
// break yields a final empty line, matching Scintilla's line count.
std::vector<std::string> SplitLines(const std::string& text);

struct FrontmatterInfo {
    bool present{false};
    int endLine{-1};  // 0-based line of the closing --- / ...
};

// YAML front matter: "---" on the first line, "key:" entries (or nothing), and
// a closing "---" or "...". Without a key the dashes are ordinary Markdown.
FrontmatterInfo DetectFrontmatter(const std::vector<std::string>& lines);

// A parsed document. Preview, outline, links and editing commands all read
// this one syntax tree, so they agree on what is a heading, a table or code.
class MarkdownDocument {
public:
    explicit MarkdownDocument(const std::string& textUtf8);
    explicit MarkdownDocument(std::vector<std::string> lines);
    ~MarkdownDocument();

    MarkdownDocument(const MarkdownDocument&) = delete;
    MarkdownDocument& operator=(const MarkdownDocument&) = delete;

    const std::vector<std::string>& Lines() const;
    const FrontmatterInfo& Frontmatter() const;
    cmark_node* Root() const;

    // Body HTML with data-sourcepos attributes; front matter is left out.
    std::string RenderHtml() const;

private:
    std::vector<std::string> lines_;
    FrontmatterInfo frontmatter_;
    cmark_parser* parser_{};
    cmark_node* root_{};
};

// Inclusive range of 0-based lines.
struct LineRange {
    int first{0};
    int last{0};
};

// What each line of a document belongs to.
class BlockMap {
public:
    explicit BlockMap(const MarkdownDocument& document);

    // Fenced or indented code, including the fences.
    bool IsCode(int line) const;
    // Code, raw HTML or front matter: text whose exact layout matters.
    bool IsVerbatim(int line) const;
    // A paragraph line that another line of the same paragraph follows, so two
    // trailing spaces are a hard break.
    bool ContinuesParagraph(int line) const;
    // Inside an inline code span or HTML tag that spans several lines.
    bool IsInsideInline(int line) const;

    // Tables, from the header row to the last body row.
    bool IsTable(int line) const;
    // Only the tables that do not share a line with a quote or list marker,
    // whose rows can therefore be rewritten on their own.
    const std::vector<LineRange>& Tables() const;
    // "#" headings and fenced code that are not nested in a list or quote.
    const std::vector<int>& TopLevelHeadings() const;
    const std::vector<LineRange>& TopLevelFences() const;

private:
    enum Flag : unsigned char {
        kCode = 1,
        kVerbatim = 2,
        kContinuesParagraph = 4,
        kInsideInline = 8,
        kTable = 16,
    };
    void Mark(int first, int last, unsigned char flags);
    bool Has(int line, Flag flag) const;

    std::vector<unsigned char> flags_;
    std::vector<LineRange> tables_;
    std::vector<int> topLevelHeadings_;
    std::vector<LineRange> topLevelFences_;
};

}  // namespace nmf
