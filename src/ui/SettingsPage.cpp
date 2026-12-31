#include "ui/SettingsPage.h"

#include "PluginVersion.h"
#include "core/Strings.h"

#include <cmath>
#include <utility>

namespace nmf {
namespace {

constexpr float kPadding = 24.0f;

// The steps a browser offers.
const std::vector<int> kZoomSteps{25, 33, 50, 67, 75, 80, 90, 100, 110, 125, 150, 175, 200, 250, 300, 400, 500};

// "Copy as path" in the Explorer puts quotation marks around a path.
std::wstring CleanPath(const std::wstring& typed) {
    auto path = Trim(typed);
    if (path.size() >= 2 && path.front() == L'"' && path.back() == L'"') {
        path = Trim(path.substr(1, path.size() - 2));
    }
    return path;
}

}  // namespace

bool SettingsPage::Draw(kit::Ui& ui, kit::Size size, AppSettings& settings) {
    auto& view = settings.markdownView;
    bool changed = false;
    ui.canvas().fill({0, 0, size.w, size.h}, ui.colors().background);
    ui.beginScroll({0, 0, size.w, size.h - kFooterHeight}, kPadding);

    ui.section(L"Files");
    int startup = static_cast<int>(view.startupMode);  // the choices match the order of StartupMode
    if (ui.choiceRow("startup", L"Open Markdown files as", L"The view Notepad++ starts with", {L"Last used view", L"Source", L"Preview"}, startup)) {
        view.startupMode = static_cast<StartupMode>(startup);
        changed = true;
    }
    auto extensions = JoinExtensions(view.extensions);
    if (ui.textRow("extensions", L"Markdown extensions", L"The files this plugin works in, separated by commas", 260, extensions)) {
        view.extensions = SplitExtensions(extensions);
        changed = true;
    }

    ui.section(L"Preview");
    int theme = view.theme == L"light" ? 1 : view.theme == L"dark" ? 2 : 0;
    if (ui.choiceRow("theme", L"Theme", L"For the preview and exported HTML", {L"Follow Windows", L"Light", L"Dark"}, theme)) {
        view.theme = theme == 1 ? L"light" : theme == 2 ? L"dark" : L"auto";
        changed = true;
    }
    int zoom = static_cast<int>(std::lround(view.zoom * 100));
    if (ui.sliderRow("zoom", L"Zoom", L"Ctrl and the mouse wheel over the preview do the same", kZoomSteps, 100, L"%", zoom)) {
        view.zoom = zoom / 100.0;
        changed = true;
    }
    changed |= DrawCssRow(ui, view.customCssPath);

    ui.section(L"Typing in Markdown files");
    changed |= ui.toggleRow("smartEnter", L"Continue lists", L"Enter starts the next bullet, number, task or quote, and ends the list on an empty one", settings.listEditing.smartEnter);
    changed |= ui.toggleRow("smartTab", L"Tab through tables", L"Tab and Shift+Tab go from cell to cell and line up the columns", settings.tableEditing.smartTab);
    changed |= ui.toggleRow("pasteUrl", L"Paste web addresses as links", L"Pasting an address over selected text makes the text a link", settings.linkTools.pasteUrlAsLink);

    ui.section(L"Notepad++ window");
    changed |= ui.toggleRow("outline", L"Document outline", L"A panel with the headings of the file. Click one to go there", settings.outline.visible);
    changed |= ui.toggleRow("stats", L"Status bar details", L"Word count, reading time and the headings above the caret", settings.statusBar.stats);
    ui.endScroll();

    DrawFooter(ui, {0, size.h - kFooterHeight, size.w, kFooterHeight});
    return changed;
}

bool SettingsPage::DrawCssRow(kit::Ui& ui, std::wstring& path) {
    constexpr float fieldWidth = 240;
    constexpr float clearWidth = 28;
    if (path != checkedCss_) {
        checkedCss_ = path;
        CheckFiles();
    }
    const auto* hint = cssMissing_ ? L"This file does not exist" : L"Your own styles on top of the theme";
    const float browseWidth = ui.buttonWidth(L"Browse\u2026");
    const auto control = ui.row("css", L"Custom CSS file", hint, fieldWidth + 8 + browseWidth, cssMissing_);
    const auto field = control.leftPart(fieldWidth);

    auto typed = path;
    bool changed = ui.textField("css", field, L"Custom CSS file", hint, L"None", path.empty() ? 0 : clearWidth, typed);
    if (!path.empty() && ui.iconButton("css.clear", field.rightPart(clearWidth).inset(4), kit::symbol::cancel, L"Remove the custom CSS file")) {
        ui.passFocus("css.clear", "css");  // the button disappears
        typed.clear();
        changed = true;
    }
    if (ui.button("css.browse", control.rightPart(browseWidth), L"Browse\u2026")) {
        request_ = Request::BrowseForCss;
    }
    typed = CleanPath(typed);
    if (!changed || typed == path) {
        return false;
    }
    path = typed;
    return true;
}

void SettingsPage::DrawFooter(kit::Ui& ui, const kit::Rect& area) {
    auto& canvas = ui.canvas();
    canvas.fill({area.x, canvas.snap(area.y), area.w, 1}, ui.colors().border);
    const float fileWidth = ui.buttonWidth(L"Settings file", kit::symbol::folder);
    const float siteWidth = ui.buttonWidth(L"GitHub", kit::symbol::link);
    const auto inside = area.inset(kPadding, 0);
    const auto buttons = inside.rightPart(fileWidth + siteWidth + 8);
    ui.caption(inside.leftPart(inside.w - buttons.w - 16), L"Markdown Features " + Utf8ToWide(NMF_VERSION_TEXT), settingsPath_.wstring());
    if (ui.button("file", buttons.leftPart(fileWidth).centered(fileWidth, 32), L"Settings file", kit::symbol::folder)) {
        request_ = Request::ShowSettingsFile;
    }
    if (ui.button("website", buttons.rightPart(siteWidth).centered(siteWidth, 32), L"GitHub", kit::symbol::link)) {
        request_ = Request::OpenWebsite;
    }
}

SettingsPage::Request SettingsPage::TakeRequest() {
    return std::exchange(request_, Request::None);
}

void SettingsPage::CheckFiles() {
    std::error_code ec;
    cssMissing_ = !checkedCss_.empty() && !std::filesystem::is_regular_file(checkedCss_, ec);
}

}  // namespace nmf
