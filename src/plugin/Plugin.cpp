#include "core/DocumentStats.h"
#include "core/FeatureRegistry.h"
#include "core/MarkdownViewFeature.h"
#include "core/SettingsStore.h"
#include "core/Strings.h"
#include "core/TocGenerator.h"
#include "plugin/ExportController.h"
#include "plugin/FormattingController.h"
#include "plugin/LinkController.h"
#include "plugin/ListEditingController.h"
#include "plugin/NppApi.h"
#include "plugin/PreviewCommands.h"
#include "plugin/TableEditingController.h"
#include "rendering/WebViewHost.h"
#include "ui/OutlinePanel.h"
#include "ui/SettingsWindow.h"
#include "ui/StatusLine.h"
#include "ui/ToolbarIcon.h"

#include <algorithm>
#include <array>
#include <commctrl.h>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {

using nmf::PluginCommand;

constexpr wchar_t kPluginName[] = L"Markdown Features";
constexpr int kCommandCount = 27;
constexpr int kToggleIndex = 0;
constexpr int kOutlineIndex = 1;
constexpr int kCheckboxIndex = 2;
constexpr int kRenumberIndex = 3;
constexpr int kFormatTableIndex = 4;
constexpr int kInsertColumnIndex = 5;
constexpr int kDeleteColumnIndex = 6;
constexpr int kCycleAlignmentIndex = 7;
constexpr int kSmartTypingIndex = 8;
constexpr int kSettingsIndex = 9;
constexpr int kBoldIndex = 10;
constexpr int kItalicIndex = 11;
constexpr int kStrikethroughIndex = 12;
constexpr int kInlineCodeIndex = 13;
constexpr int kHeadingUpIndex = 14;
constexpr int kHeadingDownIndex = 15;
constexpr int kBlockquoteIndex = 16;
constexpr int kCodeFenceIndex = 17;
constexpr int kInsertLinkIndex = 18;
constexpr int kInsertImageIndex = 19;
constexpr int kFollowLinkIndex = 20;
constexpr int kCheckLinksIndex = 21;
constexpr int kExportHtmlIndex = 22;
constexpr int kCopyHtmlIndex = 23;
constexpr int kPrintIndex = 24;
constexpr int kFormatDocumentIndex = 25;
constexpr int kTocIndex = 26;

nmf::npp::NppData g_nppData{};
std::array<nmf::npp::FuncItem, kCommandCount> g_funcItems{};
std::unique_ptr<nmf::SettingsStore> g_settingsStore;
nmf::AppSettings g_settings;
nmf::FeatureRegistry g_features;
nmf::MarkdownViewFeature* g_markdownFeature = nullptr;
nmf::WebViewHost g_webView;
nmf::OutlinePanel g_outlinePanel;
nmf::SettingsWindow g_settingsWindow;
nmf::ListEditingController g_listEditing;
nmf::TableEditingController g_tableEditing;
nmf::FormattingController g_formatting;
nmf::LinkController g_links;
nmf::ExportController g_export;
nmf::StatusLine g_status;
UINT_PTR g_outlineTimer = 0;
HICON g_lightIcon = nullptr;
HICON g_darkIcon = nullptr;
HBITMAP g_toolbarBitmap = nullptr;
bool g_initialized = false;
bool g_scintillaSubclassed = false;
bool g_swallowNextTabChar = false;
constexpr UINT_PTR kScintillaSubclassId = 0x4D46;  // 'MF'

nmf::ActiveDocument ActiveDocument() {
    HWND scintilla = nmf::npp::CurrentScintilla(g_nppData);
    return {scintilla, nmf::npp::CurrentFilePath(g_nppData._nppHandle)};
}

std::string ReadDocumentText(const nmf::ActiveDocument& document) {
    return nmf::npp::ScintillaText(document.scintilla);
}

void UpdateToggleCheck() {
    if (g_markdownFeature != nullptr) {
        nmf::npp::SetMenuChecked(g_nppData._nppHandle, g_funcItems[kToggleIndex]._cmdID, g_markdownFeature->IsRenderedMode());
    }
}

std::filesystem::path SettingsPath() {
    auto configRoot = nmf::npp::PluginConfigDirectory(g_nppData._nppHandle);
    if (configRoot.empty()) {
        wchar_t temp[MAX_PATH]{};
        ::GetTempPath(MAX_PATH, temp);
        configRoot = temp;
    }
    return std::filesystem::path(configRoot) / L"NppMarkdownFeatures" / L"settings.json";
}

void SyncExportRendererSettings() {
    g_export.Renderer().SetTheme(nmf::WideToUtf8(g_settings.markdownView.theme));
    g_export.Renderer().SetCustomCss(nmf::ReadTextFile(g_settings.markdownView.customCssPath));
}

// Including what the feature and the preview know better: view and zoom.
nmf::AppSettings CurrentSettings() {
    auto settings = g_settings;
    if (g_markdownFeature != nullptr) {
        g_markdownFeature->SaveSettings(settings);
        settings.markdownView.zoom = g_webView.ZoomFactor();
    }
    return settings;
}

void SaveSettings() {
    if (g_settingsStore && g_markdownFeature) {
        g_settings = CurrentSettings();
        g_settingsStore->Save(g_settings);
        g_settingsWindow.Refresh();
    }
}

void ApplyTypingSettings() {
    g_listEditing.SetSmartEnterEnabled(g_settings.listEditing.smartEnter);
    g_tableEditing.SetSmartTabEnabled(g_settings.tableEditing.smartTab);
    g_links.SetPasteUrlEnabled(g_settings.linkTools.pasteUrlAsLink);
    nmf::npp::SetMenuChecked(g_nppData._nppHandle, g_funcItems[kSmartTypingIndex]._cmdID, g_settings.listEditing.smartEnter);
}

bool ActiveDocumentIsMarkdown(const nmf::ActiveDocument& document) {
    return g_markdownFeature != nullptr && nmf::EndsWithMarkdownExtension(document.path, g_markdownFeature->Settings().extensions);
}

std::wstring StatsText(const nmf::ActiveDocument& document, const nmf::MarkdownDocument& parsed, const nmf::MarkdownOutline& outline) {
    const auto selection = nmf::npp::ScintillaSelection(document.scintilla);
    const auto stats = selection.empty() ? nmf::ComputeStats(parsed) : nmf::ComputeStats(nmf::MarkdownDocument(selection));
    std::wstring text = selection.empty() ? L"" : L"Selection: ";
    text += std::to_wstring(stats.words) + (stats.words == 1 ? L" word · " : L" words · ") + std::to_wstring(stats.characters) + (stats.characters == 1 ? L" char" : L" chars");
    if (stats.readingMinutes > 0) {
        text += L" · ~" + std::to_wstring(stats.readingMinutes) + L" min";
    }
    const auto chain = nmf::BreadcrumbChain(outline.Headings(), nmf::npp::ScintillaCaretLine(document.scintilla));
    for (size_t index = 0; index < chain.size(); ++index) {
        text += (index == 0 ? L" · " : L" › ") + nmf::Utf8ToWideLossy(chain[index]);
    }
    return text;
}

// Refreshes the outline panel and the statistics from one parse.
void UpdateDocumentInfo() {
    const auto document = ActiveDocument();
    const bool isMarkdown = document.scintilla != nullptr && ActiveDocumentIsMarkdown(document);
    // Live statistics are not worth a noticeable pause in very large files.
    const bool wantsStats = isMarkdown && g_settings.statusBar.stats && ::SendMessage(document.scintilla, nmf::npp::SCI_GETLENGTH, 0, 0) <= 1024 * 1024;
    const bool wantsOutline = g_outlinePanel.IsCreated() && g_outlinePanel.IsVisible();
    if (!wantsStats) {
        g_status.ClearStats();
    }
    if (!wantsOutline && !wantsStats) {
        return;
    }
    const nmf::MarkdownDocument parsed(isMarkdown ? ReadDocumentText(document) : std::string{});
    const nmf::MarkdownOutline outline(parsed);
    if (wantsOutline) {
        g_outlinePanel.SetOutline(outline, std::filesystem::path(document.path).filename().wstring(), isMarkdown);
    }
    if (wantsStats) {
        g_status.ShowStats(StatsText(document, parsed, outline));
    }
}

void CALLBACK IdleTimerProc(HWND, UINT, UINT_PTR id, DWORD) {
    ::KillTimer(nullptr, id);
    if (id == g_outlineTimer) {
        g_outlineTimer = 0;
        UpdateDocumentInfo();
        if (const UINT left = g_status.MessageTimeLeft(); left > 0) {
            g_outlineTimer = ::SetTimer(nullptr, 0, left, IdleTimerProc);
        }
    }
}

void ScheduleIdleUpdate() {
    if (g_outlineTimer != 0) {
        ::KillTimer(nullptr, g_outlineTimer);
    }
    g_outlineTimer = ::SetTimer(nullptr, 0, 350, IdleTimerProc);
}

void ShowMessage(const std::wstring& text) {
    g_status.ShowMessage(text);
    ScheduleIdleUpdate();
}

// Keys and commands that would reach the source while the preview hides it.
bool IsCoveredEditorInput(UINT message, WPARAM wParam) {
    switch (message) {
        case WM_KEYDOWN:
        case WM_CHAR:
        case WM_UNICHAR:
        case WM_IME_STARTCOMPOSITION:
        case WM_IME_COMPOSITION:
        case WM_IME_CHAR:
        case WM_PASTE:
        case WM_CUT:
        case WM_CLEAR:
        case WM_UNDO:
            return true;
        case WM_SYSKEYDOWN:
            return wParam == VK_BACK;  // Alt+Backspace is undo
        default:
            return false;
    }
}

// Runs ahead of Scintilla. Under the preview it keeps input away from the
// source; otherwise it handles Tab in tables, which Scintilla processes as a
// command without a notification.
LRESULT CALLBACK ScintillaSubclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (g_webView.IsVisibleFor(hwnd)) {
        if (message == WM_SETFOCUS) {
            // Notepad++ focuses the editor when switching tabs or windows.
            g_webView.TakeFocus();
        } else if (IsCoveredEditorInput(message, wParam)) {
            return 0;
        }
        const auto result = ::DefSubclassProc(hwnd, message, wParam, lParam);
        if (message == WM_SIZE) {
            g_webView.Resize();
        }
        return result;
    }
    if (message == WM_KEYDOWN) {
        if (wParam == VK_TAB && g_initialized && g_tableEditing.SmartTabEnabled()) {
            const bool ctrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
            const bool alt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
            if (!ctrl && !alt) {
                const auto document = ActiveDocument();
                if (document.scintilla == hwnd && ActiveDocumentIsMarkdown(document)) {
                    const bool backward = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    if (g_tableEditing.NavigateCell(hwnd, !backward)) {
                        // The already-translated WM_CHAR '\t' still arrives; drop it.
                        g_swallowNextTabChar = true;
                        return 0;
                    }
                }
            }
        }
        // Up to Notepad++ 8.6 Ctrl+V reaches Scintilla; newer versions send a
        // command instead, see CommandSubclassProc.
        if (wParam == 'V' && g_initialized && (::GetKeyState(VK_CONTROL) & 0x8000) != 0
            && (::GetKeyState(VK_MENU) & 0x8000) == 0 && (::GetKeyState(VK_SHIFT) & 0x8000) == 0) {
            const auto document = ActiveDocument();
            if (document.scintilla == hwnd && ActiveDocumentIsMarkdown(document) && g_links.HandlePaste(hwnd)) {
                return 0;
            }
        }
        if (wParam != VK_TAB) {
            g_swallowNextTabChar = false;
        }
    } else if (message == WM_CHAR) {
        if (g_swallowNextTabChar && wParam == '\t') {
            g_swallowNextTabChar = false;
            return 0;
        }
        g_swallowNextTabChar = false;
    }
    return ::DefSubclassProc(hwnd, message, wParam, lParam);
}

void EnsureScintillaSubclassed() {
    if (g_scintillaSubclassed) {
        return;
    }
    if (g_nppData._scintillaMainHandle != nullptr) {
        ::SetWindowSubclass(g_nppData._scintillaMainHandle, ScintillaSubclassProc, kScintillaSubclassId, 0);
    }
    if (g_nppData._scintillaSecondHandle != nullptr) {
        ::SetWindowSubclass(g_nppData._scintillaSecondHandle, ScintillaSubclassProc, kScintillaSubclassId, 0);
    }
    g_scintillaSubclassed = true;
}

void RemoveScintillaSubclass() {
    if (!g_scintillaSubclassed) {
        return;
    }
    if (g_nppData._scintillaMainHandle != nullptr) {
        ::RemoveWindowSubclass(g_nppData._scintillaMainHandle, ScintillaSubclassProc, kScintillaSubclassId);
    }
    if (g_nppData._scintillaSecondHandle != nullptr) {
        ::RemoveWindowSubclass(g_nppData._scintillaSecondHandle, ScintillaSubclassProc, kScintillaSubclassId);
    }
    g_scintillaSubclassed = false;
}

void ToggleRenderedView();

bool IsEditingCommand(UINT command) {
    constexpr std::array editing{
        kCheckboxIndex, kRenumberIndex, kFormatTableIndex, kInsertColumnIndex, kDeleteColumnIndex, kCycleAlignmentIndex, kBoldIndex, kItalicIndex, kStrikethroughIndex,
        kInlineCodeIndex, kHeadingUpIndex, kHeadingDownIndex, kBlockquoteIndex, kCodeFenceIndex, kInsertLinkIndex, kInsertImageIndex, kFollowLinkIndex, kFormatDocumentIndex, kTocIndex,
    };
    return nmf::preview::EditsSource(command)
        || std::any_of(editing.begin(), editing.end(), [&](int index) { return static_cast<UINT>(g_funcItems[static_cast<size_t>(index)]._cmdID) == command; });
}

// Runs ahead of Notepad++ for menu commands, toolbar buttons and shortcuts.
// Returns true when the command is dealt with.
bool HandleCommand(UINT command, bool shortcut) {
    const HWND scintilla = nmf::npp::CurrentScintilla(g_nppData);
    const HWND focus = ::GetFocus();
    if (g_webView.IsVisibleFor(scintilla)) {
        // Notepad++ passes cut and paste on to a focused text field, such as
        // the outline's filter. Everything else goes to the editor.
        const bool forTextField = (command == nmf::preview::kCut || command == nmf::preview::kPaste) && focus != nullptr && focus != scintilla && !g_webView.OwnsWindow(focus);
        if (nmf::preview::NeedsSource(command)) {
            ToggleRenderedView();
        } else if (IsEditingCommand(command) && !forTextField) {
            // From the menu the source comes back so the change is visible. A
            // shortcut is more likely a slip while reading.
            if (shortcut) {
                ShowMessage(L"Markdown Features: the preview is read-only, switch to the source to edit");
                return true;
            }
            ToggleRenderedView();
        }
        return false;
    }
    if (command == nmf::preview::kPaste && focus == scintilla) {
        return ActiveDocumentIsMarkdown(ActiveDocument()) && g_links.HandlePaste(scintilla);
    }
    return false;
}

LRESULT CALLBACK CommandSubclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    // HIWORD: 0 for the menu and the toolbar, 1 for shortcuts, else a control's notification.
    if (g_initialized && message == WM_COMMAND && HIWORD(wParam) <= 1 && HandleCommand(LOWORD(wParam), HIWORD(wParam) == 1)) {
        return 0;
    }
    if (g_initialized && message == nmf::npp::NPPM_MENUCOMMAND && HandleCommand(static_cast<UINT>(lParam), false)) {
        return TRUE;
    }
    if (message == WM_SHOWWINDOW && lParam == 0) {
        g_settingsWindow.HandleNppVisibility(wParam != FALSE);
    }
    return ::DefSubclassProc(hwnd, message, wParam, lParam);
}

// Shows a line in whichever of editor and preview is visible.
void JumpToLine(int line) {
    const auto document = ActiveDocument();
    if (document.scintilla == nullptr) {
        return;
    }
    ::SendMessage(document.scintilla, nmf::npp::SCI_ENSUREVISIBLE, static_cast<WPARAM>(line), 0);
    ::SendMessage(document.scintilla, nmf::npp::SCI_GOTOLINE, static_cast<WPARAM>(line), 0);
    nmf::npp::SetScintillaFirstVisibleLine(document.scintilla, line);
    if (g_webView.IsVisibleFor(document.scintilla)) {
        g_webView.ScrollToSourceLine(line + 1.0);
    } else {
        ::SendMessage(document.scintilla, nmf::npp::SCI_GRABFOCUS, 0, 0);
    }
}

// Back to the source when WebView2 is missing or cannot start, so the editor
// is not left behind an empty panel.
void OnPreviewUnavailable(HRESULT reason) {
    g_markdownFeature->OnPreviewUnavailable();
    UpdateToggleCheck();
    SaveSettings();
    wchar_t code[16]{};
    swprintf_s(code, L"0x%08X", static_cast<unsigned>(reason));
    const auto message = std::wstring(L"The preview needs the Microsoft Edge WebView2 Runtime, which could not start (") + code
        + L").\n\nInstall it from https://developer.microsoft.com/microsoft-edge/webview2/ and try again.";
    ::MessageBox(g_nppData._nppHandle, message.c_str(), kPluginName, MB_OK | MB_ICONERROR);
}

// Puts settings changed by the user into effect.
void ApplySettings(const nmf::AppSettings& settings) {
    const auto before = CurrentSettings().markdownView;
    const auto& view = settings.markdownView;
    g_settings = settings;
    if (view.startupMode != before.startupMode || view.extensions != before.extensions || view.theme != before.theme || view.customCssPath != before.customCssPath) {
        g_markdownFeature->UpdateSettings(view);
    }
    if (view.extensions != before.extensions || view.theme != before.theme || view.customCssPath != before.customCssPath) {
        SyncExportRendererSettings();
        g_features.DispatchCommand(PluginCommand::RefreshRenderedView, ActiveDocument());
    }
    if (view.zoom != before.zoom) {
        g_webView.SetZoomFactor(view.zoom);
    }
    ApplyTypingSettings();
    if (settings.outline.visible && !g_outlinePanel.IsVisible()) {
        g_outlinePanel.Show();
    } else if (!settings.outline.visible && g_outlinePanel.IsVisible()) {
        g_outlinePanel.Hide();
    }
    UpdateDocumentInfo();
    SaveSettings();
}

void ReloadCustomCss() {
    if (nmf::ReadTextFile(g_settings.markdownView.customCssPath) == g_export.Renderer().CustomCss()) {
        return;
    }
    g_markdownFeature->UpdateSettings(g_markdownFeature->Settings());
    SyncExportRendererSettings();
    g_features.DispatchCommand(PluginCommand::RefreshRenderedView, ActiveDocument());
}

void EnsureInitialized() {
    if (g_initialized || g_nppData._nppHandle == nullptr) {
        return;
    }
    g_settingsStore = std::make_unique<nmf::SettingsStore>(SettingsPath());
    g_settings = g_settingsStore->Load();

    auto markdownFeature = std::make_unique<nmf::MarkdownViewFeature>(
        ReadDocumentText,
        [](const nmf::ActiveDocument& document) {
            return nmf::npp::ScintillaViewportRatio(document.scintilla);
        },
        [](const nmf::ActiveDocument&) {
            return g_webView.LastScrollTarget();
        },
        [](const nmf::ActiveDocument& document) {
            return nmf::npp::ScintillaFirstVisibleLine(document.scintilla);
        },
        [](HWND scintilla, const std::string& html, const std::wstring& sourcePath, const nmf::ScrollTarget& target) {
            g_webView.ShowHtml(scintilla, html, sourcePath, target);
        },
        []() {
            return g_webView.Hide();
        },
        [](const nmf::ActiveDocument& document, const nmf::ScrollTarget& target) {
            const int line = nmf::EditorLineForTarget(target);
            if (line >= 0) {
                nmf::npp::SetScintillaFirstVisibleLine(document.scintilla, line);
            } else {
                nmf::npp::SetScintillaViewportRatio(document.scintilla, target.ratio);
            }
        },
        ShowMessage);
    g_markdownFeature = markdownFeature.get();
    g_features.Add(std::move(markdownFeature));
    g_features.LoadSettings(g_settings);

    g_status.Initialize(g_nppData._nppHandle);
    g_links.Initialize(g_nppData, JumpToLine);
    g_webView.SetCallbacks({
        [](const std::string& target) {
            ShowMessage(g_links.OpenTarget(ActiveDocument().path, target));
        },
        OnPreviewUnavailable,
        []() {
            g_settingsWindow.Refresh();
        },
    });
    g_outlinePanel.Initialize(g_nppData._nppHandle, kOutlineIndex);
    g_outlinePanel.SetJumpCallback(JumpToLine);
    g_outlinePanel.SetVisibilityCallback([](bool visible) {
        g_settings.outline.visible = visible;
        nmf::npp::SetMenuChecked(g_nppData._nppHandle, g_funcItems[kOutlineIndex]._cmdID, visible);
        SaveSettings();
    });
    g_settingsWindow.Initialize(g_nppData._nppHandle, g_settingsStore->Path(), {CurrentSettings, ApplySettings, ReloadCustomCss});

    EnsureScintillaSubclassed();
    ::SetWindowSubclass(g_nppData._nppHandle, CommandSubclassProc, kScintillaSubclassId, 0);
    ApplyTypingSettings();
    g_webView.SetZoomFactor(g_settings.markdownView.zoom);
    SyncExportRendererSettings();

    g_initialized = true;
    g_features.NotifyDocumentChanged(ActiveDocument());
    UpdateToggleCheck();

    if (g_settings.outline.visible) {
        g_outlinePanel.Show();
    }
    UpdateDocumentInfo();
}

void ToggleRenderedView() {
    EnsureInitialized();
    g_features.DispatchCommand(PluginCommand::ToggleRenderedView, ActiveDocument());
    UpdateToggleCheck();
    SaveSettings();
}

void ToggleOutlinePanel() {
    EnsureInitialized();
    if (g_outlinePanel.IsVisible()) {
        g_outlinePanel.Hide();
    } else {
        g_outlinePanel.Show();
        UpdateDocumentInfo();
    }
}

void ToggleTaskCheckbox() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (ActiveDocumentIsMarkdown(document)) {
        g_listEditing.ToggleCheckbox(document.scintilla);
    }
}

void RenumberList() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (ActiveDocumentIsMarkdown(document)) {
        g_listEditing.RenumberAtCaret(document.scintilla);
    }
}

void ToggleSmartTyping() {
    EnsureInitialized();
    const bool enabled = !g_listEditing.SmartEnterEnabled();
    g_settings.listEditing.smartEnter = enabled;
    g_settings.tableEditing.smartTab = enabled;
    g_settings.linkTools.pasteUrlAsLink = enabled;
    ApplyTypingSettings();
    SaveSettings();
}

void RunTableCommand(bool (nmf::TableEditingController::*command)(HWND)) {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (ActiveDocumentIsMarkdown(document) && !(g_tableEditing.*command)(document.scintilla)) {
        ShowMessage(L"Markdown Features: the caret is not in a table");
    }
}

void FormatTable() {
    RunTableCommand(&nmf::TableEditingController::FormatTableAtCaret);
}

void TableInsertColumn() {
    RunTableCommand(&nmf::TableEditingController::InsertColumn);
}

void TableDeleteColumn() {
    RunTableCommand(&nmf::TableEditingController::DeleteColumn);
}

void TableCycleAlignment() {
    RunTableCommand(&nmf::TableEditingController::CycleColumnAlignment);
}

void WithMarkdownDocument(void (*action)(HWND)) {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (ActiveDocumentIsMarkdown(document)) {
        action(document.scintilla);
    }
}

void ToggleBold() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ToggleInlineMarker(scintilla, "**"); });
}

void ToggleItalic() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ToggleInlineMarker(scintilla, "*"); });
}

void ToggleStrikethrough() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ToggleInlineMarker(scintilla, "~~"); });
}

void ToggleInlineCode() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ToggleInlineMarker(scintilla, "`"); });
}

void HeadingLevelUp() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ChangeHeading(scintilla, 1); });
}

void HeadingLevelDown() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ChangeHeading(scintilla, -1); });
}

void ToggleBlockquoteCommand() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.ToggleBlockquote(scintilla); });
}

void InsertCodeFenceCommand() {
    WithMarkdownDocument([](HWND scintilla) { g_formatting.InsertCodeFence(scintilla); });
}

void InsertLinkCommand() {
    WithMarkdownDocument([](HWND scintilla) { g_links.InsertLink(scintilla, false); });
}

void InsertImageCommand() {
    WithMarkdownDocument([](HWND scintilla) { g_links.InsertLink(scintilla, true); });
}

void FollowLinkCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (ActiveDocumentIsMarkdown(document)) {
        ShowMessage(g_links.FollowLink(document.scintilla, document.path));
    }
}

void InsertUpdateTocCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (!ActiveDocumentIsMarkdown(document)) {
        return;
    }
    const auto lines = nmf::npp::ScintillaLines(document.scintilla);
    bool changed = false;
    const auto updated = nmf::UpdateToc(lines, nmf::npp::ScintillaCaretLine(document.scintilla), changed);
    nmf::npp::ScintillaApplyLines(document.scintilla, lines, updated);
    ShowMessage(changed ? L"Markdown Features: table of contents updated" : L"Markdown Features: table of contents already up to date");
}

void FormatDocumentCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (!ActiveDocumentIsMarkdown(document)) {
        return;
    }
    const auto lines = nmf::npp::ScintillaLines(document.scintilla);
    const auto cleaned = nmf::CleanupDocumentLines(lines, nmf::CleanupOptions{});
    nmf::npp::ScintillaApplyLines(document.scintilla, lines, cleaned);
    ShowMessage(cleaned == lines ? L"Markdown Features: document already clean" : L"Markdown Features: document formatted");
}

void ExportHtmlCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (!ActiveDocumentIsMarkdown(document)) {
        return;
    }
    ShowMessage(g_export.ExportHtml(document.scintilla, g_nppData._nppHandle, document.path, ReadDocumentText(document)));
}

void CopyAsHtmlCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (!ActiveDocumentIsMarkdown(document)) {
        return;
    }
    ShowMessage(g_export.CopyAsHtml(document.scintilla, ReadDocumentText(document)));
}

void PrintRenderedCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (!ActiveDocumentIsMarkdown(document) || g_markdownFeature == nullptr) {
        return;
    }
    if (!g_markdownFeature->IsRenderedMode()) {
        ToggleRenderedView();
    }
    g_webView.Print();
}

void CheckLinksCommand() {
    EnsureInitialized();
    const auto document = ActiveDocument();
    if (!ActiveDocumentIsMarkdown(document)) {
        return;
    }
    const auto result = g_links.CheckLinks(document.scintilla, document.path);
    if (!result.reportUtf8.empty()) {
        ::SendMessage(g_nppData._nppHandle, WM_COMMAND, nmf::npp::IDM_FILE_NEW, 0);
        const auto reportDocument = ActiveDocument();
        if (reportDocument.scintilla != nullptr) {
            nmf::npp::ScintillaApplyLines(reportDocument.scintilla, {""}, nmf::SplitLines(result.reportUtf8));
        }
    }
    ShowMessage(result.status);
}

void OpenSettings() {
    EnsureInitialized();
    SaveSettings();  // the window leads to the file, so there has to be one
    g_settingsWindow.Show();
}

void SetCommand(int index, const wchar_t* name, nmf::npp::PFUNCPLUGINCMD callback, nmf::npp::ShortcutKey* shortcut = nullptr, bool checked = false) {
    wcsncpy_s(g_funcItems[index]._itemName, name, _TRUNCATE);
    g_funcItems[index]._pFunc = callback;
    g_funcItems[index]._cmdID = 0;
    g_funcItems[index]._init2Check = checked;
    g_funcItems[index]._pShKey = shortcut;
}

void RegisterCommands() {
    static bool registered = false;
    if (registered) {
        return;
    }
    static nmf::npp::ShortcutKey toggleShortcut{true, false, true, 'M'};
    static nmf::npp::ShortcutKey outlineShortcut{true, false, true, 'O'};
    static nmf::npp::ShortcutKey checkboxShortcut{true, false, true, 'X'};
    // Fields: Ctrl, Alt, Shift, key. Notepad++ gives its own shortcuts
    // precedence, so none of these may collide with a built-in one.
    static nmf::npp::ShortcutKey formatTableShortcut{true, true, true, 'T'};
    SetCommand(kToggleIndex, L"Toggle Rendered View", ToggleRenderedView, &toggleShortcut);
    SetCommand(kOutlineIndex, L"Document Outline", ToggleOutlinePanel, &outlineShortcut);
    SetCommand(kCheckboxIndex, L"Toggle Task Checkbox", ToggleTaskCheckbox, &checkboxShortcut);
    SetCommand(kRenumberIndex, L"Renumber List", RenumberList);
    SetCommand(kFormatTableIndex, L"Format Table", FormatTable, &formatTableShortcut);
    SetCommand(kInsertColumnIndex, L"Table: Insert Column", TableInsertColumn);
    SetCommand(kDeleteColumnIndex, L"Table: Delete Column", TableDeleteColumn);
    SetCommand(kCycleAlignmentIndex, L"Table: Cycle Column Alignment", TableCycleAlignment);
    SetCommand(kSmartTypingIndex, L"Smart Typing (Lists, Tables)", ToggleSmartTyping, nullptr, true);
    SetCommand(kSettingsIndex, L"Settings...", OpenSettings);
    static nmf::npp::ShortcutKey boldShortcut{true, true, true, 'B'};
    static nmf::npp::ShortcutKey italicShortcut{true, true, true, 'I'};
    static nmf::npp::ShortcutKey strikethroughShortcut{true, true, true, 'S'};
    static nmf::npp::ShortcutKey inlineCodeShortcut{true, true, false, 'C'};
    static nmf::npp::ShortcutKey blockquoteShortcut{true, true, false, 'Q'};
    static nmf::npp::ShortcutKey codeFenceShortcut{true, true, true, 'C'};
    SetCommand(kBoldIndex, L"Bold", ToggleBold, &boldShortcut);
    SetCommand(kItalicIndex, L"Italic", ToggleItalic, &italicShortcut);
    SetCommand(kStrikethroughIndex, L"Strikethrough", ToggleStrikethrough, &strikethroughShortcut);
    SetCommand(kInlineCodeIndex, L"Inline Code", ToggleInlineCode, &inlineCodeShortcut);
    SetCommand(kHeadingUpIndex, L"Heading Level Up", HeadingLevelUp);
    SetCommand(kHeadingDownIndex, L"Heading Level Down", HeadingLevelDown);
    SetCommand(kBlockquoteIndex, L"Toggle Blockquote", ToggleBlockquoteCommand, &blockquoteShortcut);
    SetCommand(kCodeFenceIndex, L"Insert Code Fence", InsertCodeFenceCommand, &codeFenceShortcut);
    static nmf::npp::ShortcutKey insertLinkShortcut{true, true, true, 'L'};
    static nmf::npp::ShortcutKey followLinkShortcut{true, true, false, 'G'};
    SetCommand(kInsertLinkIndex, L"Insert Link", InsertLinkCommand, &insertLinkShortcut);
    SetCommand(kInsertImageIndex, L"Insert Image", InsertImageCommand);
    SetCommand(kFollowLinkIndex, L"Follow Link", FollowLinkCommand, &followLinkShortcut);
    SetCommand(kCheckLinksIndex, L"Check Links", CheckLinksCommand);
    SetCommand(kExportHtmlIndex, L"Export HTML...", ExportHtmlCommand);
    SetCommand(kCopyHtmlIndex, L"Copy as HTML", CopyAsHtmlCommand);
    SetCommand(kPrintIndex, L"Print Rendered View...", PrintRenderedCommand);
    SetCommand(kFormatDocumentIndex, L"Format Document", FormatDocumentCommand);
    SetCommand(kTocIndex, L"Insert/Update TOC", InsertUpdateTocCommand);
    registered = true;
}

void AddToolbarIcon() {
    if (g_toolbarBitmap == nullptr) {
        g_toolbarBitmap = nmf::CreateToolbarBitmap();
    }
    if (g_lightIcon == nullptr) {
        g_lightIcon = nmf::CreateToolbarIcon(false);
    }
    if (g_darkIcon == nullptr) {
        g_darkIcon = nmf::CreateToolbarIcon(true);
    }
    nmf::npp::ToolbarIconsWithDarkMode icons{};
    icons.hToolbarBmp = g_toolbarBitmap;
    icons.hToolbarIcon = g_lightIcon;
    icons.hToolbarIconDarkMode = g_darkIcon;
    ::SendMessage(
        g_nppData._nppHandle,
        nmf::npp::NPPM_ADDTOOLBARICON_FORDARKMODE,
        static_cast<WPARAM>(g_funcItems[kToggleIndex]._cmdID),
        reinterpret_cast<LPARAM>(&icons));
}

void NotifyDocumentChanged() {
    EnsureInitialized();
    g_features.NotifyDocumentChanged(ActiveDocument());
    UpdateToggleCheck();
    UpdateDocumentInfo();
}

// Rebuild the flat plugin menu into grouped submenus. Command IDs
// are preserved, so shortcuts and NPPM_SETMENUITEMCHECK keep working.
void ReorganizeMenu() {
    static bool done = false;
    if (done || g_nppData._nppHandle == nullptr) {
        return;
    }
    const auto pluginsMenu = reinterpret_cast<HMENU>(::SendMessage(g_nppData._nppHandle, nmf::npp::NPPM_GETMENUHANDLE, 0, 0));
    if (pluginsMenu == nullptr) {
        return;
    }
    HMENU ourMenu = nullptr;
    const int topCount = ::GetMenuItemCount(pluginsMenu);
    for (int index = 0; index < topCount; ++index) {
        wchar_t label[128]{};
        ::GetMenuString(pluginsMenu, static_cast<UINT>(index), label, 127, MF_BYPOSITION);
        std::wstring name(label);
        name.erase(std::remove(name.begin(), name.end(), L'&'), name.end());
        if (name == kPluginName) {
            ourMenu = ::GetSubMenu(pluginsMenu, index);
            break;
        }
    }
    if (ourMenu == nullptr) {
        return;
    }

    std::array<std::wstring, kCommandCount> labels;
    for (int index = 0; index < kCommandCount; ++index) {
        wchar_t label[128]{};
        ::GetMenuString(ourMenu, static_cast<UINT>(g_funcItems[index]._cmdID), label, 127, MF_BYCOMMAND);
        labels[static_cast<size_t>(index)] = label;
        if (labels[static_cast<size_t>(index)].empty()) {
            return;  // unexpected menu shape; keep the flat menu
        }
    }
    while (::GetMenuItemCount(ourMenu) > 0) {
        ::RemoveMenu(ourMenu, 0, MF_BYPOSITION);
    }

    const auto append = [&](HMENU menu, int index) {
        ::AppendMenu(menu, MF_STRING, static_cast<UINT_PTR>(g_funcItems[index]._cmdID), labels[static_cast<size_t>(index)].c_str());
    };
    append(ourMenu, kToggleIndex);
    append(ourMenu, kOutlineIndex);
    ::AppendMenu(ourMenu, MF_SEPARATOR, 0, nullptr);

    HMENU formatMenu = ::CreatePopupMenu();
    append(formatMenu, kFormatDocumentIndex);
    append(formatMenu, kTocIndex);
    ::AppendMenu(formatMenu, MF_SEPARATOR, 0, nullptr);
    append(formatMenu, kBoldIndex);
    append(formatMenu, kItalicIndex);
    append(formatMenu, kStrikethroughIndex);
    append(formatMenu, kInlineCodeIndex);
    ::AppendMenu(formatMenu, MF_SEPARATOR, 0, nullptr);
    append(formatMenu, kHeadingUpIndex);
    append(formatMenu, kHeadingDownIndex);
    ::AppendMenu(formatMenu, MF_SEPARATOR, 0, nullptr);
    append(formatMenu, kBlockquoteIndex);
    append(formatMenu, kCodeFenceIndex);
    ::AppendMenu(ourMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(formatMenu), L"Format");

    HMENU listsMenu = ::CreatePopupMenu();
    append(listsMenu, kCheckboxIndex);
    append(listsMenu, kRenumberIndex);
    ::AppendMenu(ourMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(listsMenu), L"Lists");

    HMENU tableMenu = ::CreatePopupMenu();
    append(tableMenu, kFormatTableIndex);
    append(tableMenu, kInsertColumnIndex);
    append(tableMenu, kDeleteColumnIndex);
    append(tableMenu, kCycleAlignmentIndex);
    ::AppendMenu(ourMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(tableMenu), L"Table");

    HMENU linksMenu = ::CreatePopupMenu();
    append(linksMenu, kInsertLinkIndex);
    append(linksMenu, kInsertImageIndex);
    ::AppendMenu(linksMenu, MF_SEPARATOR, 0, nullptr);
    append(linksMenu, kFollowLinkIndex);
    append(linksMenu, kCheckLinksIndex);
    ::AppendMenu(ourMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(linksMenu), L"Links");

    HMENU exportMenu = ::CreatePopupMenu();
    append(exportMenu, kExportHtmlIndex);
    append(exportMenu, kCopyHtmlIndex);
    append(exportMenu, kPrintIndex);
    ::AppendMenu(ourMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(exportMenu), L"Export");

    ::AppendMenu(ourMenu, MF_SEPARATOR, 0, nullptr);
    append(ourMenu, kSmartTypingIndex);
    append(ourMenu, kSettingsIndex);

    // Recreate lost check states.
    UpdateToggleCheck();
    nmf::npp::SetMenuChecked(g_nppData._nppHandle, g_funcItems[kSmartTypingIndex]._cmdID, g_settings.listEditing.smartEnter);
    nmf::npp::SetMenuChecked(g_nppData._nppHandle, g_funcItems[kOutlineIndex]._cmdID, g_outlinePanel.IsVisible());
    done = true;
}

void NotifyFileSaved() {
    EnsureInitialized();
    g_features.NotifyFileSaved(ActiveDocument());
    SaveSettings();
}

void Shutdown() {
    g_settingsWindow.Destroy();
    SaveSettings();
    RemoveScintillaSubclass();
    ::RemoveWindowSubclass(g_nppData._nppHandle, CommandSubclassProc, kScintillaSubclassId);
    if (g_outlineTimer != 0) {
        ::KillTimer(nullptr, g_outlineTimer);
        g_outlineTimer = 0;
    }
    g_outlinePanel.Destroy();
    g_webView.Destroy();
    if (g_lightIcon != nullptr) {
        ::DestroyIcon(g_lightIcon);
        g_lightIcon = nullptr;
    }
    if (g_darkIcon != nullptr) {
        ::DestroyIcon(g_darkIcon);
        g_darkIcon = nullptr;
    }
    if (g_toolbarBitmap != nullptr) {
        ::DeleteObject(g_toolbarBitmap);
        g_toolbarBitmap = nullptr;
    }
    g_markdownFeature = nullptr;
    g_settingsStore.reset();
}

}  // namespace

extern "C" __declspec(dllexport) BOOL isUnicode() {
    return TRUE;
}

extern "C" __declspec(dllexport) void setInfo(nmf::npp::NppData notpadPlusData) {
    g_nppData = notpadPlusData;
    RegisterCommands();
}

extern "C" __declspec(dllexport) const wchar_t* getName() {
    return kPluginName;
}

extern "C" __declspec(dllexport) nmf::npp::FuncItem* getFuncsArray(int* nbF) {
    RegisterCommands();
    *nbF = kCommandCount;
    return g_funcItems.data();
}

extern "C" __declspec(dllexport) void beNotified(nmf::npp::SCNotification* notifyCode) {
    if (notifyCode == nullptr) {
        return;
    }
    switch (notifyCode->nmhdr.code) {
        case nmf::npp::NPPN_READY:
            EnsureInitialized();
            ReorganizeMenu();
            break;
        case nmf::npp::NPPN_TBMODIFICATION:
            AddToolbarIcon();
            break;
        case nmf::npp::NPPN_BUFFERACTIVATED:
        case nmf::npp::NPPN_LANGCHANGED:
        case nmf::npp::NPPN_FILEOPENED:
        case nmf::npp::NPPN_FILECLOSED:
            NotifyDocumentChanged();
            break;
        case nmf::npp::NPPN_FILESAVED:
            NotifyFileSaved();
            break;
        case nmf::npp::NPPN_DARKMODECHANGED:
            g_outlinePanel.HandleDarkModeChanged();
            g_settingsWindow.HandleDarkModeChanged();
            break;
        case nmf::npp::NPPN_SHUTDOWN:
            Shutdown();
            break;
        case nmf::npp::SCN_MODIFIED:
            if ((notifyCode->nmhdr.hwndFrom == g_nppData._scintillaMainHandle || notifyCode->nmhdr.hwndFrom == g_nppData._scintillaSecondHandle)
                && (notifyCode->modificationType & (nmf::npp::SC_MOD_INSERTTEXT | nmf::npp::SC_MOD_DELETETEXT)) != 0) {
                ScheduleIdleUpdate();
            }
            break;
        case nmf::npp::SCN_UPDATEUI:
            if (g_initialized
                && (notifyCode->nmhdr.hwndFrom == g_nppData._scintillaMainHandle || notifyCode->nmhdr.hwndFrom == g_nppData._scintillaSecondHandle)) {
                ScheduleIdleUpdate();
            }
            break;
        case nmf::npp::SCN_CHARADDED:
            if (g_initialized
                && (notifyCode->nmhdr.hwndFrom == g_nppData._scintillaMainHandle || notifyCode->nmhdr.hwndFrom == g_nppData._scintillaSecondHandle)) {
                const auto document = ActiveDocument();
                if (ActiveDocumentIsMarkdown(document) && document.scintilla == notifyCode->nmhdr.hwndFrom) {
                    g_listEditing.OnCharAdded(document.scintilla, notifyCode->ch);
                }
            }
            break;
        default:
            break;
    }
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) {
    return TRUE;
}
