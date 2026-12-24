#include "core/Settings.h"

#include "core/Strings.h"

namespace nmf {

std::wstring ToString(DisplayMode mode) {
    return mode == DisplayMode::Rendered ? L"rendered" : L"raw";
}

DisplayMode DisplayModeFromString(const std::wstring& value) {
    return ToLower(value) == L"rendered" ? DisplayMode::Rendered : DisplayMode::Raw;
}

std::wstring ToString(StartupMode mode) {
    switch (mode) {
        case StartupMode::Raw:
            return L"raw";
        case StartupMode::Rendered:
            return L"rendered";
        case StartupMode::LastUsed:
        default:
            return L"last";
    }
}

StartupMode StartupModeFromString(const std::wstring& value) {
    const auto lower = ToLower(value);
    return lower == L"raw" ? StartupMode::Raw : lower == L"rendered" ? StartupMode::Rendered : StartupMode::LastUsed;
}

}  // namespace nmf
