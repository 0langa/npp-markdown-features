#pragma once

#include <optional>
#include <string>
#include <vector>

namespace nmf {

class MarkdownDocument;

struct MarkdownHeading {
    int line{0};
    int level{1};
    std::string text;
    std::string anchorId;  // GitHub-style, unique within the document
};

class MarkdownOutline {
public:
    MarkdownOutline() = default;
    explicit MarkdownOutline(const MarkdownDocument& document);
    static MarkdownOutline Parse(const std::string& markdownUtf8);

    const std::vector<MarkdownHeading>& Headings() const;
    std::optional<MarkdownHeading> HeadingByAnchor(const std::string& anchorId) const;

private:
    std::vector<MarkdownHeading> headings_;
};

}  // namespace nmf
