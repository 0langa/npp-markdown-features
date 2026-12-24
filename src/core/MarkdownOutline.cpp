#include "core/MarkdownOutline.h"

#include "core/MarkdownDocument.h"
#include "core/Slug.h"

#include <algorithm>
#include <cctype>
#include <cmark-gfm.h>

namespace nmf {
namespace {

std::string TrimAscii(std::string value) {
    const auto begin = std::find_if_not(value.begin(), value.end(), [](unsigned char ch) { return std::isspace(ch) != 0; });
    const auto end = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
    if (begin >= end) {
        return {};
    }
    return std::string(begin, end);
}

struct HeadingText {
    std::string display;  // what the reader sees, image descriptions included
    std::string anchor;   // GitHub leaves image descriptions out of anchors
};

HeadingText PlainText(cmark_node* heading) {
    HeadingText text;
    int imageDepth = 0;
    cmark_iter* iter = cmark_iter_new(heading);
    cmark_event_type event;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iter);
        const auto type = cmark_node_get_type(node);
        if (type == CMARK_NODE_IMAGE) {
            imageDepth += event == CMARK_EVENT_ENTER ? 1 : -1;
            continue;
        }
        if (event != CMARK_EVENT_ENTER) {
            continue;
        }
        if (type == CMARK_NODE_TEXT || type == CMARK_NODE_CODE) {
            const char* literal = cmark_node_get_literal(node);
            text.display += literal != nullptr ? literal : "";
            if (imageDepth == 0) {
                text.anchor += literal != nullptr ? literal : "";
            }
        } else if (type == CMARK_NODE_SOFTBREAK || type == CMARK_NODE_LINEBREAK) {
            text.display += ' ';
        }
    }
    cmark_iter_free(iter);
    text.display = TrimAscii(text.display);
    text.anchor = TrimAscii(text.anchor);
    return text;
}

}  // namespace

MarkdownOutline::MarkdownOutline(const MarkdownDocument& document) {
    SlugCounter anchors;
    cmark_iter* iter = cmark_iter_new(document.Root());
    cmark_event_type event;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iter);
        if (event != CMARK_EVENT_ENTER || cmark_node_get_type(node) != CMARK_NODE_HEADING) {
            continue;
        }
        const auto text = PlainText(node);
        if (text.display.empty()) {
            continue;
        }
        headings_.push_back({cmark_node_get_start_line(node) - 1, cmark_node_get_heading_level(node), text.display, anchors.Next(text.anchor)});
    }
    cmark_iter_free(iter);
}

MarkdownOutline MarkdownOutline::Parse(const std::string& markdownUtf8) {
    return MarkdownOutline(MarkdownDocument(markdownUtf8));
}

const std::vector<MarkdownHeading>& MarkdownOutline::Headings() const {
    return headings_;
}

std::optional<MarkdownHeading> MarkdownOutline::HeadingByAnchor(const std::string& anchorId) const {
    const auto it = std::find_if(headings_.begin(), headings_.end(), [&](const MarkdownHeading& heading) { return heading.anchorId == anchorId; });
    if (it == headings_.end()) {
        return std::nullopt;
    }
    return *it;
}

}  // namespace nmf
