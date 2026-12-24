#include "ui/SettingsDialog.h"

#include "core/Strings.h"
#include "plugin/NppApi.h"
#include "plugin/PluginResources.h"

#include <commdlg.h>

namespace nmf {
namespace {

struct DialogState {
    HWND npp{};
    AppSettings& settings;
    const std::filesystem::path& settingsPath;
};

void FillCombo(HWND dialog, int id, std::initializer_list<const wchar_t*> choices, int selected) {
    for (const auto* choice : choices) {
        ::SendDlgItemMessage(dialog, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(choice));
    }
    ::SendDlgItemMessage(dialog, id, CB_SETCURSEL, static_cast<WPARAM>(selected), 0);
}

int Selected(HWND dialog, int id) {
    return static_cast<int>(::SendDlgItemMessage(dialog, id, CB_GETCURSEL, 0, 0));
}

std::wstring TextOf(HWND dialog, int id) {
    const HWND control = ::GetDlgItem(dialog, id);
    std::wstring text(static_cast<size_t>(::GetWindowTextLength(control)) + 1, L'\0');
    text.resize(static_cast<size_t>(::GetWindowText(control, text.data(), static_cast<int>(text.size()))));
    return Trim(text);
}

void Load(HWND dialog, const DialogState& state) {
    const auto& view = state.settings.markdownView;
    // The entries match the order of StartupMode.
    FillCombo(dialog, IDC_NMF_STARTUP_MODE, {L"Last used view", L"Source", L"Preview"}, static_cast<int>(view.startupMode));
    FillCombo(dialog, IDC_NMF_THEME, {L"Follow Windows", L"Light", L"Dark"}, view.theme == L"light" ? 1 : view.theme == L"dark" ? 2 : 0);
    ::SetDlgItemText(dialog, IDC_NMF_EXTENSIONS, JoinExtensions(view.extensions).c_str());
    ::SetDlgItemText(dialog, IDC_NMF_CUSTOM_CSS, view.customCssPath.c_str());
    ::CheckDlgButton(dialog, IDC_NMF_STATS, state.settings.statusBar.stats ? BST_CHECKED : BST_UNCHECKED);
    ::SetDlgItemText(dialog, IDC_NMF_SETTINGS_PATH, state.settingsPath.c_str());
}

// False when something has to be corrected first.
bool Save(HWND dialog, DialogState& state) {
    const auto css = TextOf(dialog, IDC_NMF_CUSTOM_CSS);
    std::error_code ec;
    if (!css.empty() && !std::filesystem::is_regular_file(css, ec)) {
        ::MessageBox(dialog, (L"The custom CSS file does not exist:\n\n" + css).c_str(), L"Markdown Features", MB_OK | MB_ICONWARNING);
        ::SetFocus(::GetDlgItem(dialog, IDC_NMF_CUSTOM_CSS));
        return false;
    }
    auto& view = state.settings.markdownView;
    view.startupMode = static_cast<StartupMode>(Selected(dialog, IDC_NMF_STARTUP_MODE));
    const int theme = Selected(dialog, IDC_NMF_THEME);
    view.theme = theme == 1 ? L"light" : theme == 2 ? L"dark" : L"auto";
    view.extensions = SplitExtensions(TextOf(dialog, IDC_NMF_EXTENSIONS));
    view.customCssPath = css;
    state.settings.statusBar.stats = ::IsDlgButtonChecked(dialog, IDC_NMF_STATS) == BST_CHECKED;
    return true;
}

void BrowseForCss(HWND dialog) {
    wchar_t file[MAX_PATH]{};
    OPENFILENAME open{};
    open.lStructSize = sizeof(open);
    open.hwndOwner = dialog;
    open.lpstrFilter = L"Stylesheets (*.css)\0*.css\0All files (*.*)\0*.*\0";
    open.lpstrFile = file;
    open.nMaxFile = MAX_PATH;
    open.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (::GetOpenFileName(&open)) {
        ::SetDlgItemText(dialog, IDC_NMF_CUSTOM_CSS, file);
    }
}

INT_PTR CALLBACK SettingsProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_INITDIALOG) {
        ::SetWindowLongPtr(dialog, GWLP_USERDATA, lParam);
        const auto& state = *reinterpret_cast<DialogState*>(lParam);
        Load(dialog, state);
        ::SendMessage(state.npp, npp::NPPM_DARKMODESUBCLASSANDTHEME, npp::kDarkModeSubclassInit, reinterpret_cast<LPARAM>(dialog));
        return TRUE;
    }
    if (message != WM_COMMAND) {
        return FALSE;
    }
    switch (LOWORD(wParam)) {
        case IDC_NMF_BROWSE_CSS:
            BrowseForCss(dialog);
            return TRUE;
        case IDOK:
            if (Save(dialog, *reinterpret_cast<DialogState*>(::GetWindowLongPtr(dialog, GWLP_USERDATA)))) {
                ::EndDialog(dialog, IDOK);
            }
            return TRUE;
        case IDCANCEL:
            ::EndDialog(dialog, IDCANCEL);
            return TRUE;
        default:
            return FALSE;
    }
}

}  // namespace

bool ShowSettingsDialog(HWND npp, AppSettings& settings, const std::filesystem::path& settingsPath) {
    DialogState state{npp, settings, settingsPath};
    return ::DialogBoxParam(npp::PluginInstance(), MAKEINTRESOURCE(IDD_NMF_SETTINGS), npp, SettingsProc, reinterpret_cast<LPARAM>(&state)) == IDOK;
}

}  // namespace nmf
