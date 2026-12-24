#include "core/SettingsStore.h"

#include "core/Strings.h"

#include <fstream>
#include <nlohmann/json.hpp>

namespace nmf {
namespace {

std::string Narrow(const std::wstring& value) {
    return WideToUtf8(value);
}

std::wstring Widen(const std::string& value) {
    return Utf8ToWide(value);
}

nlohmann::json ToJson(const AppSettings& settings) {
    nlohmann::json extensions = nlohmann::json::array();
    for (const auto& extension : settings.markdownView.extensions) {
        extensions.push_back(Narrow(extension));
    }

    return nlohmann::json{
        {"schemaVersion", settings.schemaVersion},
        {"markdownView", {
            {"defaultMode", Narrow(ToString(settings.markdownView.startupMode))},
            {"lastMode", Narrow(ToString(settings.markdownView.lastMode))},
            {"toggleScope", Narrow(settings.markdownView.toggleScope)},
            {"refreshMode", Narrow(settings.markdownView.refreshMode)},
            {"extensions", extensions},
            {"theme", Narrow(settings.markdownView.theme)},
            {"customCss", Narrow(settings.markdownView.customCssPath)},
            {"zoom", settings.markdownView.zoom},
        }},
        {"outline", {
            {"visible", settings.outline.visible},
        }},
        {"listEditing", {
            {"smartEnter", settings.listEditing.smartEnter},
        }},
        {"tableEditing", {
            {"smartTab", settings.tableEditing.smartTab},
        }},
        {"linkTools", {
            {"pasteUrlAsLink", settings.linkTools.pasteUrlAsLink},
        }},
        {"statusBar", {
            {"stats", settings.statusBar.stats},
        }},
    };
}

AppSettings FromJson(const nlohmann::json& json) {
    AppSettings settings;
    settings.schemaVersion = json.value("schemaVersion", 1);

    const auto markdown = json.value("markdownView", nlohmann::json::object());
    const auto defaultMode = Widen(markdown.value("defaultMode", "last"));
    if (markdown.contains("lastMode")) {
        settings.markdownView.startupMode = StartupModeFromString(defaultMode);
        settings.markdownView.lastMode = DisplayModeFromString(Widen(markdown.value("lastMode", "raw")));
    } else {
        // Up to 1.0.2 "defaultMode" was overwritten by every toggle, so it
        // holds the last used mode.
        settings.markdownView.lastMode = DisplayModeFromString(defaultMode);
    }
    settings.markdownView.toggleScope = Widen(markdown.value("toggleScope", "global"));
    settings.markdownView.refreshMode = Widen(markdown.value("refreshMode", "onSave"));

    settings.markdownView.extensions.clear();
    if (markdown.contains("extensions") && markdown["extensions"].is_array()) {
        for (const auto& item : markdown["extensions"]) {
            if (item.is_string()) {
                auto ext = Trim(Widen(item.get<std::string>()));
                if (!ext.empty()) {
                    if (ext.front() != L'.') {
                        ext.insert(ext.begin(), L'.');
                    }
                    settings.markdownView.extensions.push_back(ToLower(ext));
                }
            }
        }
    }
    if (settings.markdownView.extensions.empty()) {
        settings.markdownView.extensions = {L".md", L".markdown"};
    }
    settings.markdownView.theme = Widen(markdown.value("theme", "auto"));
    if (settings.markdownView.theme != L"light" && settings.markdownView.theme != L"dark") {
        settings.markdownView.theme = L"auto";
    }
    settings.markdownView.customCssPath = Widen(markdown.value("customCss", ""));
    settings.markdownView.zoom = markdown.value("zoom", 1.0);
    if (settings.markdownView.zoom < 0.25 || settings.markdownView.zoom > 5.0) {
        settings.markdownView.zoom = 1.0;
    }

    const auto outline = json.value("outline", nlohmann::json::object());
    settings.outline.visible = outline.value("visible", false);

    const auto listEditing = json.value("listEditing", nlohmann::json::object());
    settings.listEditing.smartEnter = listEditing.value("smartEnter", true);

    const auto tableEditing = json.value("tableEditing", nlohmann::json::object());
    settings.tableEditing.smartTab = tableEditing.value("smartTab", true);

    const auto linkTools = json.value("linkTools", nlohmann::json::object());
    settings.linkTools.pasteUrlAsLink = linkTools.value("pasteUrlAsLink", true);

    const auto statusBar = json.value("statusBar", nlohmann::json::object());
    settings.statusBar.stats = statusBar.value("stats", true);
    return settings;
}

}  // namespace

SettingsStore::SettingsStore(std::filesystem::path settingsPath) : settingsPath_(std::move(settingsPath)) {}

const std::filesystem::path& SettingsStore::Path() const {
    return settingsPath_;
}

AppSettings SettingsStore::Load() const {
    std::ifstream input(settingsPath_, std::ios::binary);
    if (!input) {
        return {};
    }

    try {
        nlohmann::json json;
        input >> json;
        return FromJson(json);
    } catch (...) {
        return {};
    }
}

void SettingsStore::Save(const AppSettings& settings) const {
    std::error_code ec;
    std::filesystem::create_directories(settingsPath_.parent_path(), ec);
    std::ofstream output(settingsPath_, std::ios::binary | std::ios::trunc);
    output << ToJson(settings).dump(2);
    output << '\n';
}

}  // namespace nmf
