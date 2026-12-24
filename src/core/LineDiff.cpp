#include "core/LineDiff.h"

#include <algorithm>
#include <iterator>

namespace nmf {
namespace {

using Iterator = std::vector<std::string>::const_iterator;

// How far to look for the next line both versions have in common.
constexpr ptrdiff_t kReach = 100;

struct Difference {
    ptrdiff_t removed;
    ptrdiff_t added;
};

// The lines to skip in each version to get to the nearest common line. Without
// one in reach, a single line counts as rewritten.
Difference NextDifference(Iterator from, Iterator fromEnd, Iterator to, Iterator toEnd) {
    if (from == fromEnd || to == toEnd) {
        return {fromEnd - from, toEnd - to};
    }
    for (ptrdiff_t distance = 1; distance <= kReach; ++distance) {
        for (ptrdiff_t skip = std::max<ptrdiff_t>(0, distance - (toEnd - to) + 1); skip <= distance && skip < fromEnd - from; ++skip) {
            const auto& line = from[skip];
            if (!line.empty() && line == to[distance - skip]) {
                return {skip, distance - skip};
            }
        }
    }
    return {1, 1};
}

bool IsBlank(const std::string& line) {
    return line.find_first_not_of(" \t") == std::string::npos;
}

}  // namespace

std::vector<LineEdit> DiffLines(const std::vector<std::string>& current, const std::vector<std::string>& updated) {
    auto [from, to] = std::mismatch(current.begin(), current.end(), updated.begin(), updated.end());
    const auto common = std::mismatch(current.rbegin(), std::make_reverse_iterator(from), updated.rbegin(), std::make_reverse_iterator(to));
    const auto fromEnd = common.first.base();
    const auto toEnd = common.second.base();

    std::vector<LineEdit> edits;
    while (from != fromEnd || to != toEnd) {
        if (from != fromEnd && to != toEnd && *from == *to) {
            ++from;
            ++to;
            continue;
        }
        auto [removed, added] = NextDifference(from, fromEnd, to, toEnd);
        while (removed > 0 || added > 0) {
            const int line = static_cast<int>(from - current.begin());
            // A blank line was added or removed, not turned into text.
            const bool pair = removed > 0 && added > 0 && IsBlank(*from) == IsBlank(*to);
            const bool insert = !pair && added > 0 && (removed == 0 || IsBlank(*to));
            if (insert) {
                edits.push_back({LineEdit::Kind::Insert, line, *to});
            } else if (!pair) {
                edits.push_back({LineEdit::Kind::Remove, line, {}});
            } else if (*from != *to) {
                edits.push_back({LineEdit::Kind::Change, line, *to});
            }
            if (!insert) {
                ++from;
                --removed;
            }
            if (pair || insert) {
                ++to;
                --added;
            }
        }
    }
    return edits;
}

}  // namespace nmf
