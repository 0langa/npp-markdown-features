#include "core/Slug.h"

#include "core/Strings.h"
#include "core/WordCharacters.h"

#include <algorithm>
#include <iterator>
#include <windows.h>

namespace nmf {
namespace {

std::wstring Lowercase(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int length = static_cast<int>(value.size());
    std::wstring lowered(value.size(), L'\0');
    if (::LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, value.c_str(), length, lowered.data(), length, nullptr, nullptr, 0) != length) {
        return value;
    }
    // Windows leaves two capitals alone that Unicode does map.
    std::wstring result;
    for (const wchar_t ch : lowered) {
        if (ch == 0x130) {
            result += L"i\u0307";  // Turkish dotted I
        } else {
            result += ch == 0x1E9E ? L'\u00DF' : ch;  // German sharp S
        }
    }
    return result;
}

bool IsWordCharacter(char32_t code) {
    const auto* bound = std::upper_bound(std::begin(kWordCharacterBounds), std::end(kWordCharacterBounds), code);
    return (bound - std::begin(kWordCharacterBounds)) % 2 != 0;
}

}  // namespace

std::string GithubSlug(const std::string& headingTextUtf8) {
    const auto text = Lowercase(Utf8ToWideLossy(headingTextUtf8));
    std::wstring slug;
    for (size_t index = 0; index < text.size(); ++index) {
        const bool pair = IS_HIGH_SURROGATE(text[index]) && index + 1 < text.size() && IS_LOW_SURROGATE(text[index + 1]);
        const char32_t code = pair ? 0x10000 + ((static_cast<char32_t>(text[index]) - 0xD800) << 10) + (static_cast<char32_t>(text[index + 1]) - 0xDC00) : text[index];
        if (code == U' ') {
            slug += L'-';
        } else if (code == U'-' || IsWordCharacter(code)) {
            slug.append(text, index, pair ? 2 : 1);
        }
        index += pair ? 1 : 0;
    }
    return WideToUtf8(slug);
}

std::string SlugCounter::Next(const std::string& headingTextUtf8) {
    auto base = GithubSlug(headingTextUtf8);
    if (base.empty()) {
        base = "section";  // a heading made of symbols still needs a target
    }
    auto slug = base;
    while (seen_.count(slug) != 0) {
        slug = base + "-" + std::to_string(++seen_[base]);
    }
    seen_[slug] = 0;
    return slug;
}

}  // namespace nmf
