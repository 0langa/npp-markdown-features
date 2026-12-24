#pragma once

#include "core/MarkdownDocument.h"
#include "core/MarkdownOutline.h"

#include <string>
#include <vector>

namespace nmf {

struct DocumentStatistics {
    int words{0};
    int characters{0};      // UTF-8 codepoints, EOLs excluded
    int readingMinutes{0};  // ~200 words per minute, >=1 when words > 0
};

// Counts exclude YAML front matter and code blocks.
DocumentStatistics ComputeStats(const MarkdownDocument& document);

// Heading chain containing `caretLine`, outermost first ("One › Two").
std::vector<std::string> BreadcrumbChain(const std::vector<MarkdownHeading>& headings, int caretLine);

}  // namespace nmf
