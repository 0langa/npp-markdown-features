#pragma once

#include <string>
#include <unordered_map>

namespace nmf {

// GitHub's anchor for a heading: lower case, letters, digits, marks, "_" and
// "-" kept, spaces turned into "-", everything else dropped.
std::string GithubSlug(const std::string& headingTextUtf8);

// Hands out one unique anchor per heading, numbering repeats like GitHub does
// ("setup", "setup-1", "setup-2").
class SlugCounter {
public:
    std::string Next(const std::string& headingTextUtf8);

private:
    std::unordered_map<std::string, int> seen_;
};

}  // namespace nmf
