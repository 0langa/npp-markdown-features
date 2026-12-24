#include "core/DocumentStats.h"

#include <algorithm>
#include <cctype>

namespace nmf {
namespace {

bool IsWordByte(unsigned char ch) {
    return std::isalnum(ch) != 0 || ch >= 0x80;
}

}  // namespace

DocumentStatistics ComputeStats(const MarkdownDocument& document) {
    DocumentStatistics stats;
    const BlockMap blocks(document);
    const auto& lines = document.Lines();
    for (int index = document.Frontmatter().endLine + 1; index < static_cast<int>(lines.size()); ++index) {
        if (blocks.IsCode(index)) {
            continue;
        }
        bool inWord = false;
        for (const char raw : lines[static_cast<size_t>(index)]) {
            const auto ch = static_cast<unsigned char>(raw);
            // Codepoint counting: skip UTF-8 continuation bytes.
            if ((ch & 0xC0) != 0x80) {
                ++stats.characters;
            }
            if (IsWordByte(ch)) {
                if (!inWord) {
                    ++stats.words;
                    inWord = true;
                }
            } else {
                inWord = false;
            }
        }
    }
    if (stats.words > 0) {
        stats.readingMinutes = std::max(1, (stats.words + 199) / 200);
    }
    return stats;
}

std::vector<std::string> BreadcrumbChain(const std::vector<MarkdownHeading>& headings, int caretLine) {
    std::vector<MarkdownHeading> stack;
    for (const auto& heading : headings) {
        if (heading.line > caretLine) {
            break;
        }
        while (!stack.empty() && stack.back().level >= heading.level) {
            stack.pop_back();
        }
        stack.push_back(heading);
    }
    std::vector<std::string> chain;
    chain.reserve(stack.size());
    for (const auto& heading : stack) {
        chain.push_back(heading.text);
    }
    return chain;
}

}  // namespace nmf
