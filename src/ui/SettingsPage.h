#pragma once

#include "core/Settings.h"
#include "ui/kit/Ui.h"

#include <filesystem>
#include <string>

namespace nmf {

// What the settings window shows, without the window around it.
class SettingsPage {
public:
    // Something the user asked for that needs a window.
    enum class Request { None, BrowseForCss, ShowSettingsFile, OpenWebsite };

    static constexpr float kWidth = 720.0f;
    static constexpr float kFooterHeight = 60.0f;

    explicit SettingsPage(std::filesystem::path settingsPath) : settingsPath_(std::move(settingsPath)) {}

    // Returns true when the user changed `settings`.
    bool Draw(kit::Ui& ui, kit::Size size, AppSettings& settings);
    Request TakeRequest();
    // Looks again whether the CSS file exists.
    void CheckFiles();

private:
    bool DrawCssRow(kit::Ui& ui, std::wstring& path);
    void DrawFooter(kit::Ui& ui, const kit::Rect& area);

    std::filesystem::path settingsPath_;
    std::wstring checkedCss_;
    bool cssMissing_{false};
    Request request_{Request::None};
};

}  // namespace nmf
