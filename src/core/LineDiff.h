#pragma once

#include <string>
#include <vector>

namespace nmf {

// One step from a document to its edited version. Lines count in the original.
struct LineEdit {
    enum class Kind {
        Change,  // `line` gets a new text
        Insert,  // a new line before `line`
        Remove,
    };
    Kind kind{Kind::Change};
    int line{0};
    std::string text;
};

// The edits from `current` to `updated`, top to bottom. Applied one by one from
// the bottom up, they leave bookmarks, folds and the caret where they belong.
std::vector<LineEdit> DiffLines(const std::vector<std::string>& current, const std::vector<std::string>& updated);

}  // namespace nmf
