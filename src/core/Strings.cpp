#include "core/Strings.h"

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <windows.h>

namespace nmf {

std::wstring ToLower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    return value;
}

bool EndsWithMarkdownExtension(const std::wstring& path, const std::vector<std::wstring>& extensions) {
    const auto lowerPath = ToLower(path);
    for (auto ext : extensions) {
        ext = ToLower(Trim(ext));
        if (ext.empty()) {
            continue;
        }
        if (ext.front() != L'.') {
            ext.insert(ext.begin(), L'.');
        }
        if (lowerPath.size() >= ext.size() && lowerPath.compare(lowerPath.size() - ext.size(), ext.size(), ext) == 0) {
            return true;
        }
    }
    return false;
}

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        throw std::runtime_error("WideCharToMultiByte(CP_UTF8) failed");
    }
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring Utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) {
        throw std::runtime_error("MultiByteToWideChar(CP_UTF8) failed");
    }
    std::wstring result(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), static_cast<int>(value.size()), result.data(), size);
    return result;
}

std::wstring Utf8ToWideLossy(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int length = static_cast<int>(value.size());
    UINT codePage = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    int size = MultiByteToWideChar(codePage, flags, value.c_str(), length, nullptr, 0);
    if (size <= 0) {
        codePage = CP_ACP;
        flags = 0;
        size = MultiByteToWideChar(codePage, flags, value.c_str(), length, nullptr, 0);
    }
    if (size <= 0) {
        return {};
    }
    std::wstring result(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(codePage, flags, value.c_str(), length, result.data(), size);
    return result;
}

std::string AnsiToUtf8(const std::string& bytes) {
    const int length = static_cast<int>(bytes.size());
    const int size = bytes.empty() ? 0 : MultiByteToWideChar(CP_ACP, 0, bytes.c_str(), length, nullptr, 0);
    if (size <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_ACP, 0, bytes.c_str(), length, wide.data(), size);
    return WideToUtf8(wide);
}

std::string Utf8ToAnsi(const std::string& value) {
    const auto wide = Utf8ToWideLossy(value);
    const int length = static_cast<int>(wide.size());
    const int size = wide.empty() ? 0 : WideCharToMultiByte(CP_ACP, 0, wide.c_str(), length, nullptr, 0, nullptr, nullptr);
    std::string bytes(static_cast<size_t>(std::max(size, 0)), '\0');
    if (size > 0) {
        WideCharToMultiByte(CP_ACP, 0, wide.c_str(), length, bytes.data(), size, nullptr, nullptr);
    }
    return bytes;
}

std::string DecodeTextFile(const std::string& bytes) {
    if (bytes.rfind("\xEF\xBB\xBF", 0) == 0) {
        return WideToUtf8(Utf8ToWideLossy(bytes.substr(3)));
    }
    const bool littleEndian = bytes.rfind("\xFF\xFE", 0) == 0;
    if (littleEndian || bytes.rfind("\xFE\xFF", 0) == 0) {
        std::wstring wide;
        for (size_t index = 2; index + 1 < bytes.size(); index += 2) {
            const auto first = static_cast<unsigned char>(bytes[index]);
            const auto second = static_cast<unsigned char>(bytes[index + 1]);
            wide.push_back(static_cast<wchar_t>(littleEndian ? first | (second << 8) : (first << 8) | second));
        }
        return WideToUtf8(wide);
    }
    return WideToUtf8(Utf8ToWideLossy(bytes));
}

std::string ReadTextFile(const std::wstring& path) {
    if (path.empty()) {
        return {};
    }
    std::ifstream input(std::filesystem::path(path), std::ios::binary);
    if (!input) {
        return {};
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return DecodeTextFile(buffer.str());
}

std::wstring Trim(const std::wstring& value) {
    const auto begin = std::find_if_not(value.begin(), value.end(), [](wchar_t ch) { return std::iswspace(ch); });
    const auto end = std::find_if_not(value.rbegin(), value.rend(), [](wchar_t ch) { return std::iswspace(ch); }).base();
    if (begin >= end) {
        return {};
    }
    return std::wstring(begin, end);
}

std::vector<std::wstring> SplitExtensions(const std::wstring& value) {
    // Commas, but "*.md; *.txt" and the like are easily typed as well.
    constexpr wchar_t separators[] = L",;* \t";
    std::vector<std::wstring> extensions;
    for (size_t start = value.find_first_not_of(separators); start != std::wstring::npos;) {
        const size_t end = value.find_first_of(separators, start);
        const auto extension = ToLower(value.substr(start, end - start));
        extensions.push_back(extension.front() == L'.' ? extension : L"." + extension);
        start = value.find_first_not_of(separators, end);
    }
    if (extensions.empty()) {
        extensions = {L".md", L".markdown"};
    }
    return extensions;
}

std::wstring JoinExtensions(const std::vector<std::wstring>& extensions) {
    std::wstring result;
    for (size_t i = 0; i < extensions.size(); ++i) {
        if (i > 0) {
            result += L", ";
        }
        result += extensions[i];
    }
    return result;
}

}  // namespace nmf
