#pragma once

#include <string>
#include <vector>

namespace nmf {

// Marker lines delimiting a generated TOC block.
inline constexpr char kTocStartMarker[] = "<!-- toc -->";
inline constexpr char kTocEndMarker[] = "<!-- /toc -->";

// Build the TOC bullet lines for a document (without markers). Headings
// between existing TOC markers are excluded; a single leading H1 is treated
// as the document title and skipped. Links use GitHub's anchors.
std::vector<std::string> BuildTocLines(const std::vector<std::string>& documentLines);

// Insert (at caretLine) or update (between existing markers) the TOC block.
// Returns the new document lines; `changed` reports whether anything differs.
std::vector<std::string> UpdateToc(const std::vector<std::string>& documentLines, int caretLine, bool& changed);

// Document cleanup: conservative Markdown normalization that never changes how
// the document renders. Code, raw HTML and front matter are left alone.
struct CleanupOptions {
    bool trimTrailingWhitespace{true};   // keeps two-space hard breaks
    bool collapseBlankLines{true};       // max one consecutive blank line
    bool blankAroundHeadings{true};
    bool blankAroundFences{true};
    bool normalizeBulletMarkers{true};   // * and + become -
    bool formatTables{true};
    bool singleFinalNewline{true};       // the result ends in one empty line
};

std::vector<std::string> CleanupDocumentLines(std::vector<std::string> lines, const CleanupOptions& options);

}  // namespace nmf
