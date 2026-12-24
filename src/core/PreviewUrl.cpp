#include "core/PreviewUrl.h"

#include "core/LinkTools.h"
#include "core/Strings.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cwctype>
#include <filesystem>
#include <utility>

namespace nmf {

std::string PreviewUrl(unsigned generation, const std::wstring& filePath) {
    static const char kHex[] = "0123456789ABCDEF";
    auto generic = filePath;
    std::replace(generic.begin(), generic.end(), L'\\', L'/');

    std::string url = WideToUtf8(kPreviewOrigin) + std::to_string(generation) + "/";
    for (const char ch : WideToUtf8(generic)) {
        const auto byte = static_cast<unsigned char>(ch);
        if (byte < 0x80 && (std::isalnum(byte) != 0 || std::string_view("/:-._~").find(ch) != std::string_view::npos)) {
            url.push_back(ch);
        } else {
            url.push_back('%');
            url.push_back(kHex[byte >> 4]);
            url.push_back(kHex[byte & 15]);
        }
    }
    return url;
}

std::optional<PreviewAddress> ParsePreviewUrl(const std::wstring& url) {
    const std::wstring origin(kPreviewOrigin);
    if (url.rfind(origin, 0) != 0) {
        return std::nullopt;
    }
    size_t position = origin.size();
    PreviewAddress address;
    const size_t digits = position;
    while (position < url.size() && std::iswdigit(url[position]) != 0 && position - digits < 9) {
        address.generation = address.generation * 10 + static_cast<unsigned>(url[position] - L'0');
        ++position;
    }
    if (position == digits || position >= url.size() || url[position] != L'/') {
        return std::nullopt;
    }
    const auto local = SplitLocalTarget(WideToUtf8(url.substr(position + 1)));
    address.filePath = Utf8ToWideLossy(local.path);
    std::replace(address.filePath.begin(), address.filePath.end(), L'/', L'\\');
    address.fragment = local.fragment;
    return address;
}

const wchar_t* EmbeddableContentType(const std::wstring& filePath) {
    static const std::array<std::pair<const wchar_t*, const wchar_t*>, 28> types{{
        {L".png", L"image/png"}, {L".apng", L"image/apng"}, {L".jpg", L"image/jpeg"}, {L".jpeg", L"image/jpeg"}, {L".jfif", L"image/jpeg"},
        {L".gif", L"image/gif"}, {L".webp", L"image/webp"}, {L".avif", L"image/avif"}, {L".svg", L"image/svg+xml"}, {L".bmp", L"image/bmp"},
        {L".ico", L"image/x-icon"}, {L".mp4", L"video/mp4"}, {L".m4v", L"video/mp4"}, {L".webm", L"video/webm"}, {L".mov", L"video/quicktime"},
        {L".ogv", L"video/ogg"}, {L".mp3", L"audio/mpeg"}, {L".wav", L"audio/wav"}, {L".ogg", L"audio/ogg"}, {L".oga", L"audio/ogg"},
        {L".m4a", L"audio/mp4"}, {L".flac", L"audio/flac"}, {L".vtt", L"text/vtt"}, {L".css", L"text/css"}, {L".woff", L"font/woff"},
        {L".woff2", L"font/woff2"}, {L".ttf", L"font/ttf"}, {L".otf", L"font/otf"},
    }};
    const auto extension = ToLower(std::filesystem::path(filePath).extension().wstring());
    const auto it = std::find_if(types.begin(), types.end(), [&](const auto& type) { return extension == type.first; });
    return it != types.end() ? it->second : nullptr;
}

}  // namespace nmf
