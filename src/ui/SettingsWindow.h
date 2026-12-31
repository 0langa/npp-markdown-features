#pragma once

#include "core/Settings.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <windows.h>

namespace nmf {

// The window behind "Settings...". It stays open beside the editor and keeps
// no settings of its own: it shows what `read` returns and hands every change
// to `apply` at once.
class SettingsWindow {
public:
    struct Callbacks {
        std::function<AppSettings()> read;
        std::function<void(const AppSettings& settings)> apply;
        std::function<void()> reloadCss;  // called when the user comes back, maybe from editing the file
    };

    SettingsWindow();
    ~SettingsWindow();

    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;

    void Initialize(HWND nppHandle, const std::filesystem::path& settingsPath, Callbacks callbacks);
    void Show();
    void Refresh();  // a setting changed elsewhere
    void HandleDarkModeChanged();
    // Notepad++ was shown, or hidden to leave only its icon in the notification area.
    void HandleNppVisibility(bool visible);
    // Takes over a text that is still being edited.
    void Destroy();

private:
    class Window;
    std::unique_ptr<Window> window_;
};

}  // namespace nmf
