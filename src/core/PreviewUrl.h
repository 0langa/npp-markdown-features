#pragma once

#include <optional>
#include <string>

namespace nmf {

// The preview page is served from memory under an address that mirrors the
// file's location: http://0.0.0.1/<generation>/C:/docs/readme.md. Relative
// links and images therefore resolve exactly as they would on disk, and
// "#anchors" stay within the page. The host is never contacted; a numeric
// address avoids a DNS lookup. Each rendering gets its own generation, so
// leftovers of an earlier one are easy to recognise.
inline constexpr wchar_t kPreviewOrigin[] = L"http://0.0.0.1/";

std::string PreviewUrl(unsigned generation, const std::wstring& filePath);

struct PreviewAddress {
    unsigned generation{0};
    std::wstring filePath;
    std::string fragment;
};

// The reverse of PreviewUrl; nullopt for addresses outside the preview.
std::optional<PreviewAddress> ParsePreviewUrl(const std::wstring& url);

// MIME type for files a page may embed (images, media, fonts, stylesheets),
// nullptr for everything else.
const wchar_t* EmbeddableContentType(const std::wstring& filePath);

}  // namespace nmf
