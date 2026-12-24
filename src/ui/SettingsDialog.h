#pragma once

#include "core/Settings.h"

#include <filesystem>
#include <windows.h>

namespace nmf {

// Edits `settings` in a modal dialog. Returns false, leaving them unchanged,
// when the user cancels.
bool ShowSettingsDialog(HWND npp, AppSettings& settings, const std::filesystem::path& settingsPath);

}  // namespace nmf
