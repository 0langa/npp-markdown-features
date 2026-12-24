#include "core/HtmlExport.h"

#include "core/LinkTools.h"
#include "core/Strings.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <string_view>

namespace nmf {
namespace {

bool IsNameCharacter(char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '-' || ch == ':' || ch == '_';
}

std::string LowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

std::string ReplaceAll(std::string text, std::string_view from, std::string_view to) {
    for (size_t position = 0; (position = text.find(from, position)) != std::string::npos; position += to.size()) {
        text.replace(position, from.size(), to);
    }
    return text;
}

// Only what an address in an attribute can contain.
std::string UnescapeAttribute(std::string value) {
    value = ReplaceAll(std::move(value), "&quot;", "\"");
    value = ReplaceAll(std::move(value), "&#39;", "'");
    value = ReplaceAll(std::move(value), "&#x27;", "'");
    return ReplaceAll(std::move(value), "&amp;", "&");
}

std::string EscapeAttribute(std::string value) {
    value = ReplaceAll(std::move(value), "&", "&amp;");
    return ReplaceAll(std::move(value), "\"", "&quot;");
}

std::string PercentEncodePath(const std::string& path) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string encoded;
    for (const char ch : path) {
        const auto byte = static_cast<unsigned char>(ch);
        if (byte < 0x80 && (std::isalnum(byte) != 0 || std::string_view("/:-._~!$&'()*+,;=@").find(ch) != std::string_view::npos)) {
            encoded.push_back(ch);
        } else {
            encoded.push_back('%');
            encoded.push_back(kHex[byte >> 4]);
            encoded.push_back(kHex[byte & 15]);
        }
    }
    return encoded;
}

}  // namespace

std::string RewriteUrls(const std::string& html, const UrlRewriter& rewrite) {
    std::string result;
    result.reserve(html.size());
    size_t copied = 0;
    size_t position = 0;
    while ((position = html.find('<', position)) != std::string::npos) {
        if (html.compare(position, 4, "<!--") == 0) {
            const auto end = html.find("-->", position + 4);
            position = end == std::string::npos ? html.size() : end + 3;
            continue;
        }
        size_t index = position + 1;
        if (index >= html.size() || std::isalpha(static_cast<unsigned char>(html[index])) == 0) {
            ++position;
            continue;
        }
        while (index < html.size() && IsNameCharacter(html[index])) {
            ++index;
        }
        // Attributes up to the end of the tag.
        while (index < html.size() && html[index] != '>') {
            if (!IsNameCharacter(html[index])) {
                ++index;
                continue;
            }
            const size_t nameStart = index;
            while (index < html.size() && IsNameCharacter(html[index])) {
                ++index;
            }
            const auto name = LowerAscii(html.substr(nameStart, index - nameStart));
            size_t value = std::min(html.find_first_not_of(" \t\r\n", index), html.size());
            if (value >= html.size() || html[value] != '=') {
                continue;
            }
            value = std::min(html.find_first_not_of(" \t\r\n", value + 1), html.size());
            if (value >= html.size()) {
                index = html.size();
                break;
            }
            const bool quoted = html[value] == '"' || html[value] == '\'';
            const size_t start = quoted ? value + 1 : value;
            const size_t end = std::min(quoted ? html.find(html[value], start) : html.find_first_of(" \t\r\n>", start), html.size());
            if (name == "src" || name == "href" || name == "poster") {
                if (const auto replacement = rewrite(UnescapeAttribute(html.substr(start, end - start)))) {
                    result.append(html, copied, value - copied);
                    result += "\"" + EscapeAttribute(*replacement) + "\"";
                    copied = std::min(quoted ? end + 1 : end, html.size());
                }
            }
            index = std::min(quoted ? end + 1 : end, html.size());
        }
        position = index;
    }
    result.append(html, copied, std::string::npos);
    return result;
}

std::string RebaseRelativeUrls(const std::string& html, const std::filesystem::path& sourceFolder, const std::filesystem::path& targetFolder) {
    std::error_code ec;
    if (sourceFolder.empty() || std::filesystem::equivalent(sourceFolder, targetFolder, ec)) {
        return html;
    }
    return RewriteUrls(html, [&](const std::string& url) -> std::optional<std::string> {
        if (url.empty() || url[0] == '/' || ClassifyLinkTarget(url) != LinkKind::LocalFile) {
            return std::nullopt;
        }
        const auto pathEnd = std::min(url.find_first_of("?#"), url.size());
        const std::filesystem::path path(Utf8ToWideLossy(PercentDecode(url.substr(0, pathEnd))));
        if (path.empty() || path.has_root_path() || LowerAscii(url.substr(0, 5)) == "file:") {
            return std::nullopt;
        }
        const auto file = (sourceFolder / path).lexically_normal();
        const auto relative = file.lexically_relative(targetFolder);
        // Another drive has no relative path.
        const auto address = relative.empty() ? "file:///" + PercentEncodePath(WideToUtf8(file.generic_wstring())) : PercentEncodePath(WideToUtf8(relative.generic_wstring()));
        return address + url.substr(pathEnd);
    });
}

std::string RemoveSourcepos(std::string html) {
    static const std::string kAttribute = " data-sourcepos=\"";
    size_t position = 0;
    while ((position = html.find(kAttribute, position)) != std::string::npos) {
        const auto closingQuote = html.find('"', position + kAttribute.size());
        if (closingQuote == std::string::npos) {
            break;
        }
        html.erase(position, closingQuote - position + 1);
    }
    return html;
}

std::string BuildClipboardHtml(const std::string& htmlFragment) {
    static const char kHeaderTemplate[] =
        "Version:0.9\r\n"
        "StartHTML:%010u\r\n"
        "EndHTML:%010u\r\n"
        "StartFragment:%010u\r\n"
        "EndFragment:%010u\r\n";
    static const std::string kPrefix = "<html><body>\r\n<!--StartFragment-->";
    static const std::string kSuffix = "<!--EndFragment-->\r\n</body></html>";

    // Header length is constant thanks to the fixed-width numbers.
    std::array<char, 256> probe{};
    const int headerLength = std::snprintf(probe.data(), probe.size(), kHeaderTemplate, 0u, 0u, 0u, 0u);

    const unsigned startHtml = static_cast<unsigned>(headerLength);
    const unsigned startFragment = static_cast<unsigned>(headerLength + kPrefix.size());
    const unsigned endFragment = static_cast<unsigned>(startFragment + htmlFragment.size());
    const unsigned endHtml = static_cast<unsigned>(endFragment + kSuffix.size());

    std::array<char, 256> header{};
    std::snprintf(header.data(), header.size(), kHeaderTemplate, startHtml, endHtml, startFragment, endFragment);

    std::string payload(header.data());
    payload += kPrefix;
    payload += htmlFragment;
    payload += kSuffix;
    return payload;
}

}  // namespace nmf
