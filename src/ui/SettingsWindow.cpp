#include "ui/SettingsWindow.h"

#include "plugin/NppApi.h"
#include "ui/SettingsPage.h"
#include "ui/kit/Accessibility.h"
#include "ui/kit/Canvas.h"
#include "ui/kit/Ui.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>

#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <uiautomation.h>
#include <windowsx.h>

namespace nmf {
namespace {

constexpr wchar_t kWindowClass[] = L"NppMarkdownFeaturesSettings";
constexpr wchar_t kWebsite[] = L"https://github.com/0langa/npp-markdown-features";
constexpr DWORD kStyle = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN;
constexpr DWORD kExtendedStyle = WS_EX_DLGMODALFRAME;  // no icon in the title bar
constexpr UINT_PTR kFrameTimer = 1;
constexpr UINT_PTR kEditSubclass = 1;
constexpr UINT kEditDone = WM_APP + 1;  // wParam: keep the text, lParam: a key to go on with
constexpr UINT kCarryOut = WM_APP + 2;  // wParam: a SettingsPage::Request
constexpr float kSmallestWidth = 640.0f;
constexpr float kSmallestHeight = 320.0f;

double SecondsNow() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::wstring TextOf(HWND control) {
    std::wstring text(static_cast<size_t>(::GetWindowTextLength(control)) + 1, L'\0');
    text.resize(static_cast<size_t>(::GetWindowText(control, text.data(), static_cast<int>(text.size()))));
    return text;
}

kit::Color SystemColor(int index) {
    return kit::fromColorRef(::GetSysColor(index));
}

kit::Color WindowsAccent() {
    DWORD color = 0xD47800;
    DWORD size = sizeof(color);
    ::RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, nullptr, &color, &size);
    return kit::fromColorRef(color);
}

// Those of Notepad++ in its dark mode, which also covers light tones chosen
// there, and otherwise those of Windows.
kit::UiColors WindowColors(HWND nppHandle) {
    if (::SendMessage(nppHandle, npp::NPPM_ISDARKMODEENABLED, 0, 0) != 0) {
        npp::DarkModeColors colors;
        if (::SendMessage(nppHandle, npp::NPPM_GETDARKMODECOLORS, sizeof(colors), reinterpret_cast<LPARAM>(&colors)) == 0) {
            return kit::UiColors::from(kit::rgb(0x202020), kit::rgb(0xE0E0E0), WindowsAccent());
        }
        // Links are yellow unless somebody chose a color, and yellow switches would look like a warning.
        constexpr COLORREF usualLink = RGB(0xFF, 0xFF, 0);
        const auto accent = colors.linkText == usualLink ? WindowsAccent() : kit::fromColorRef(colors.linkText);
        return kit::UiColors::from(kit::fromColorRef(colors.pureBackground), kit::fromColorRef(colors.text), accent);
    }
    HIGHCONTRAST contrast{sizeof(contrast)};
    const bool highContrast = ::SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) && (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    auto colors = kit::UiColors::from(SystemColor(COLOR_WINDOW), SystemColor(COLOR_WINDOWTEXT), highContrast ? SystemColor(COLOR_HIGHLIGHT) : WindowsAccent());
    if (highContrast) {
        colors.border = colors.muted = colors.text;
    }
    return colors;
}

}  // namespace

class SettingsWindow::Window {
public:
    Window(HWND nppHandle, const std::filesystem::path& settingsPath, Callbacks callbacks)
        : npp_(nppHandle), settingsPath_(settingsPath), callbacks_(std::move(callbacks)), page_(settingsPath) {}
    ~Window();

    void Show();
    void Refresh();
    void HandleDarkModeChanged();
    void HandleNppVisibility(bool visible);
    void Close();

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK EditProc(HWND edit, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);

    bool EnsureCreated();
    void Place();
    void Hide();
    void Frame();
    void RequestFrame() const;
    void UpdateColors();
    void PlaceEdit();
    void FinishEdit(bool keep);
    void SetMouse(POINT point);
    void CarryOut(SettingsPage::Request request);
    void BrowseForCss();
    void ShowSettingsFile() const;

    HWND npp_{};
    std::filesystem::path settingsPath_;
    Callbacks callbacks_;
    SettingsPage page_;
    kit::Ui ui_;
    kit::Ui::Input input_{};
    kit::Canvas canvas_;
    kit::BackBuffer buffer_;
    kit::UiColors colors_{};
    std::unique_ptr<kit::Accessibility> accessibility_;

    HWND window_{};
    HWND edit_{};
    HFONT editFont_{};
    HBRUSH editBrush_{};
    RECT editVisible_{};
    float scale_{1.0f};
    HMONITOR nppScreen_{};  // where Notepad++ was when the window got its place
    bool hiddenWithNpp_{false};
    bool tracking_{false};  // the mouse is over the window
    bool drawing_{false};
    bool missedFrame_{false};  // asked for while another one was being drawn
};

SettingsWindow::Window::~Window() {
    if (window_ != nullptr) {
        ::SendMessage(npp_, npp::NPPM_MODELESSDIALOG, npp::MODELESSDIALOGREMOVE, reinterpret_cast<LPARAM>(window_));
        ::DestroyWindow(window_);
    }
    if (editFont_ != nullptr) {
        ::DeleteObject(editFont_);
    }
    if (editBrush_ != nullptr) {
        ::DeleteObject(editBrush_);
    }
    ::UnregisterClass(kWindowClass, npp::PluginInstance());
}

bool SettingsWindow::Window::EnsureCreated() {
    if (window_ != nullptr) {
        return true;
    }
    WNDCLASSEX windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = npp::PluginInstance();
    windowClass.hCursor = ::LoadCursor(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kWindowClass;
    ::RegisterClassEx(&windowClass);
    ::CreateWindowEx(kExtendedStyle, kWindowClass, L"Markdown Features Settings", kStyle, 0, 0, 800, 600, npp_, nullptr, npp::PluginInstance(), this);
    if (window_ == nullptr) {
        return false;
    }
    // Notepad++ would take keys such as Ctrl+C and Tab for its own otherwise.
    ::SendMessage(npp_, npp::NPPM_MODELESSDIALOG, npp::MODELESSDIALOGADD, reinterpret_cast<LPARAM>(window_));
    return true;
}

void SettingsWindow::Window::Show() {
    if (!EnsureCreated()) {
        return;
    }
    if (!::IsWindowVisible(window_)) {
        page_.CheckFiles();
        UpdateColors();
        Frame();  // tells how high the page is
        // Where it was, unless Notepad++ has moved to another screen since.
        const auto screen = ::MonitorFromWindow(npp_, MONITOR_DEFAULTTONEAREST);
        if (std::exchange(nppScreen_, screen) != screen || ::MonitorFromWindow(window_, MONITOR_DEFAULTTONULL) == nullptr) {
            Place();
        }
    }
    ::ShowWindow(window_, SW_SHOWNORMAL);
    ::SetForegroundWindow(window_);
    RequestFrame();
}

// In the middle of Notepad++, as high as the page if the screen allows it.
void SettingsWindow::Window::Place() {
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    ::GetMonitorInfo(::MonitorFromWindow(npp_, MONITOR_DEFAULTTONEAREST), &monitor);
    const RECT& work = monitor.rcWork;
    RECT around{};
    if (::IsIconic(npp_) || !::GetWindowRect(npp_, &around)) {
        around = work;
    }
    const UINT dpi = ::GetDpiForWindow(npp_);
    const auto pixels = [dpi](float value) { return static_cast<LONG>(std::ceil(value * static_cast<float>(dpi) / 96.0f)); };
    RECT size{0, 0, pixels(SettingsPage::kWidth), pixels(ui_.contentHeight() + SettingsPage::kFooterHeight)};
    ::AdjustWindowRectExForDpi(&size, kStyle, FALSE, kExtendedStyle, dpi);
    const LONG width = std::min(size.right - size.left, work.right - work.left);
    const LONG height = std::min(size.bottom - size.top, work.bottom - work.top);
    const LONG x = std::clamp((around.left + around.right - width) / 2, work.left, work.right - width);
    const LONG y = std::clamp((around.top + around.bottom - height) / 2, work.top, work.bottom - height);
    // Windows changes the size itself when the window gets to a screen with another scaling, hence twice.
    ::SetWindowPos(window_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    ::SetWindowPos(window_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void SettingsWindow::Window::Hide() {
    if (edit_ != nullptr) {
        FinishEdit(true);
        Frame();
    }
    ::ShowWindow(window_, SW_HIDE);
    buffer_.release();
}

void SettingsWindow::Window::Close() {
    if (window_ != nullptr && ::IsWindowVisible(window_)) {
        Hide();
        ::SetActiveWindow(npp_);
    }
}

void SettingsWindow::Window::Refresh() {
    if (window_ != nullptr && ::IsWindowVisible(window_)) {
        RequestFrame();
    }
}

void SettingsWindow::Window::HandleDarkModeChanged() {
    if (window_ != nullptr) {
        UpdateColors();
    }
}

// Windows takes care of this when Notepad++ is minimized, but not when it is hidden.
void SettingsWindow::Window::HandleNppVisibility(bool visible) {
    if (!visible && window_ != nullptr && ::IsWindowVisible(window_)) {
        hiddenWithNpp_ = true;
        Hide();
    } else if (visible && std::exchange(hiddenWithNpp_, false)) {
        ::ShowWindow(window_, SW_SHOWNA);
    }
}

void SettingsWindow::Window::UpdateColors() {
    colors_ = WindowColors(npp_);
    const BOOL dark = colors_.dark ? TRUE : FALSE;
    const COLORREF caption = kit::toColorRef(colors_.background);
    const COLORREF text = kit::toColorRef(colors_.text);
    ::DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    ::DwmSetWindowAttribute(window_, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    ::DwmSetWindowAttribute(window_, DWMWA_TEXT_COLOR, &text, sizeof(text));
    RequestFrame();
}

void SettingsWindow::Window::RequestFrame() const {
    ::InvalidateRect(window_, nullptr, FALSE);
}

void SettingsWindow::Window::Frame() {
    if (std::exchange(drawing_, true)) {
        missedFrame_ = true;
        return;
    }
    RECT client{};
    ::GetClientRect(window_, &client);
    const HDC dc = ::GetDC(window_);
    const HDC target = buffer_.prepare(dc, client.right, client.bottom);
    auto settings = callbacks_.read();
    bool changed = false;
    bool moving = false;
    if (target != nullptr && canvas_.begin(target, client, scale_)) {
        const kit::Size size{static_cast<float>(client.right) / scale_, static_cast<float>(client.bottom) / scale_};
        ui_.begin(canvas_, size, colors_, input_, SecondsNow());
        changed = page_.Draw(ui_, size, settings);
        moving = ui_.end();
        canvas_.end();
        ::BitBlt(dc, 0, 0, client.right, client.bottom, target, 0, 0, SRCCOPY);
        if (accessibility_) {
            accessibility_->update(ui_.widgets(), ui_.focused(), scale_);
        }
    }
    ::ReleaseDC(window_, dc);
    // Presses and keys count once.
    input_.pressed = input_.released = false;
    input_.wheel = 0;
    input_.key = 0;
    input_.letter = 0;
    PlaceEdit();
    if (moving) {
        ::SetTimer(window_, kFrameTimer, 15, nullptr);
    } else {
        ::KillTimer(window_, kFrameTimer);
    }
    if (const auto request = page_.TakeRequest(); request != SettingsPage::Request::None) {
        ::PostMessage(window_, kCarryOut, static_cast<WPARAM>(request), 0);
    }
    drawing_ = false;
    if (std::exchange(missedFrame_, false)) {
        RequestFrame();
    }
    if (changed) {
        const bool focused = ::GetFocus() == window_;
        callbacks_.apply(settings);
        if (focused && ::GetFocus() != window_) {
            ::SetFocus(window_);  // the outline takes it when it appears
        }
    }
}

// Text fields are drawn, but typing happens in a real edit control. It brings
// the caret, selection, clipboard, undo and input methods that people expect.
void SettingsWindow::Window::PlaceEdit() {
    const auto& wanted = ui_.textEdit();
    if (!wanted) {
        FinishEdit(false);  // a screen reader has set the text meanwhile
        return;
    }
    if (edit_ != nullptr && !ui_.textEditShown()) {
        FinishEdit(true);  // scrolled out of sight
        return;
    }
    const auto pixels = [this](float value) { return static_cast<int>(std::lround(value * scale_)); };
    const int fontHeight = pixels(13);
    const int height = pixels(19);
    const int x = pixels(wanted->area.x);
    const int y = pixels(wanted->area.center().y) - height / 2;
    const int width = pixels(wanted->area.right()) - x;
    // A control would cover the footer when its field is only partly in view.
    RECT client{};
    ::GetClientRect(window_, &client);
    const RECT visible{x, y, x + width, std::min<LONG>(y + height, client.bottom - pixels(SettingsPage::kFooterHeight))};
    if (edit_ != nullptr && ::EqualRect(&visible, &editVisible_)) {
        return;  // moving it would ask for the next frame, and so on forever
    }
    editVisible_ = visible;
    if (edit_ == nullptr) {
        if (editFont_ != nullptr) {
            ::DeleteObject(editFont_);
        }
        editFont_ = ::CreateFont(
            -fontHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_NATURAL_QUALITY, DEFAULT_PITCH, kit::Canvas::interfaceFont().c_str());
        edit_ = ::CreateWindowEx(0, WC_EDIT, wanted->text.c_str(), WS_CHILD | ES_AUTOHSCROLL, x, y, width, height, window_, nullptr, npp::PluginInstance(), nullptr);
        ::SetWindowSubclass(edit_, EditProc, kEditSubclass, reinterpret_cast<DWORD_PTR>(this));
        ::SendMessage(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), FALSE);
        ::SendMessage(edit_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
        ::SendMessage(edit_, EM_SETSEL, 0, -1);
        kit::Accessibility::setName(edit_, wanted->name);
        ::ShowWindow(edit_, SW_SHOWNA);
        ::SetFocus(edit_);
    } else {
        ::SetWindowPos(edit_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    ::SetWindowRgn(edit_, ::CreateRectRgn(0, 0, width, visible.bottom - y), TRUE);
}

void SettingsWindow::Window::FinishEdit(bool keep) {
    const HWND edit = std::exchange(edit_, nullptr);
    if (edit == nullptr) {
        return;
    }
    if (keep) {
        ui_.finishText(TextOf(edit));
    } else {
        ui_.cancelText();
    }
    const bool hadFocus = ::GetFocus() == edit;
    ::DestroyWindow(edit);
    if (hadFocus) {
        ::SetFocus(window_);
    }
    RequestFrame();
}

LRESULT CALLBACK SettingsWindow::Window::EditProc(HWND edit, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data) {
    const auto& self = *reinterpret_cast<const Window*>(data);
    switch (message) {
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS | DLGC_WANTCHARS | DLGC_HASSETSEL;
        case WM_KEYDOWN:
            if (wParam == VK_RETURN || wParam == VK_TAB) {
                ::PostMessage(self.window_, kEditDone, TRUE, wParam == VK_TAB ? VK_TAB : 0);
                return 0;
            }
            if (wParam == VK_ESCAPE) {
                ::PostMessage(self.window_, kEditDone, FALSE, 0);
                return 0;
            }
            break;
        case WM_CHAR:
            if (wParam == VK_RETURN || wParam == VK_TAB || wParam == VK_ESCAPE) {
                return 0;  // these would only beep
            }
            break;
        case WM_KILLFOCUS:
            if (self.edit_ == edit) {
                ::PostMessage(self.window_, kEditDone, TRUE, 0);
            }
            break;
        case WM_NCDESTROY:
            ::RemoveWindowSubclass(edit, EditProc, id);
            break;
        default:
            break;
    }
    return ::DefSubclassProc(edit, message, wParam, lParam);
}

void SettingsWindow::Window::CarryOut(SettingsPage::Request request) {
    switch (request) {
        case SettingsPage::Request::BrowseForCss:
            BrowseForCss();
            break;
        case SettingsPage::Request::ShowSettingsFile:
            ShowSettingsFile();
            break;
        case SettingsPage::Request::OpenWebsite:
            ::ShellExecute(window_, L"open", kWebsite, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        default:
            break;
    }
}

void SettingsWindow::Window::BrowseForCss() {
    std::wstring file(32768, L'\0');
    OPENFILENAME open{};
    open.lStructSize = sizeof(open);
    open.hwndOwner = window_;
    open.lpstrFilter = L"Stylesheets (*.css)\0*.css\0All files (*.*)\0*.*\0";
    open.lpstrFile = file.data();
    open.nMaxFile = static_cast<DWORD>(file.size());
    open.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    // The dialog only blocks this window, but Notepad++ must not be closed meanwhile either.
    const HWND window = window_;
    const HWND npp = npp_;
    const bool wasDisabled = ::EnableWindow(npp, FALSE) != FALSE;
    const bool chosen = ::GetOpenFileName(&open) != FALSE;
    ::EnableWindow(npp, wasDisabled ? FALSE : TRUE);
    if (!::IsWindow(window)) {
        return;  // an installer closes it all the same, and then this object is gone
    }
    if (chosen) {
        auto settings = callbacks_.read();
        settings.markdownView.customCssPath = file.c_str();
        callbacks_.apply(settings);
        RequestFrame();
    }
}

void SettingsWindow::Window::ShowSettingsFile() const {
    if (auto* item = ::ILCreateFromPath(settingsPath_.c_str()); item != nullptr) {
        ::SHOpenFolderAndSelectItems(item, 0, nullptr, 0);
        ::ILFree(item);
    }
}

LRESULT CALLBACK SettingsWindow::Window::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* self = static_cast<Window*>(reinterpret_cast<const CREATESTRUCT*>(lParam)->lpCreateParams);
        self->window_ = hwnd;
        self->scale_ = static_cast<float>(::GetDpiForWindow(hwnd)) / 96.0f;
        ::SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<Window*>(::GetWindowLongPtr(hwnd, GWLP_USERDATA));
    if (self == nullptr) {
        return ::DefWindowProc(hwnd, message, wParam, lParam);
    }
    if (message == WM_NCDESTROY) {
        self->accessibility_.reset();
        self->window_ = nullptr;
        self->edit_ = nullptr;
        ::SetWindowLongPtr(hwnd, GWLP_USERDATA, 0);
        return ::DefWindowProc(hwnd, message, wParam, lParam);
    }
    return self->HandleMessage(message, wParam, lParam);
}

void SettingsWindow::Window::SetMouse(POINT point) {
    input_.mouse = {static_cast<float>(point.x) / scale_, static_cast<float>(point.y) / scale_};
}

LRESULT SettingsWindow::Window::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS;
        case WM_GETOBJECT:
            if (static_cast<LONG>(lParam) == UiaRootObjectId) {
                if (!accessibility_) {
                    accessibility_ = std::make_unique<kit::Accessibility>(window_, [this](const kit::Ui::Action& action) {
                        ui_.perform(action);
                        Frame();
                    });
                    accessibility_->update(ui_.widgets(), ui_.focused(), scale_);
                }
                return accessibility_->answer(wParam, lParam);
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            ::BeginPaint(window_, &paint);
            ::EndPaint(window_, &paint);
            Frame();
            return 0;
        }
        case WM_PRINTCLIENT:
            ::BitBlt(reinterpret_cast<HDC>(wParam), 0, 0, buffer_.width(), buffer_.height(), buffer_.prepare(nullptr, buffer_.width(), buffer_.height()), 0, 0, SRCCOPY);
            return 0;
        case WM_TIMER:
            if (wParam == kFrameTimer) {
                Frame();
                return 0;
            }
            break;
        case WM_SIZE:
            RequestFrame();
            ::UpdateWindow(window_);
            return 0;
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = {static_cast<LONG>(kSmallestWidth * scale_), static_cast<LONG>(kSmallestHeight * scale_)};
            return 0;
        case WM_DPICHANGED: {
            FinishEdit(true);
            scale_ = static_cast<float>(HIWORD(wParam)) / 96.0f;
            const auto& suggested = *reinterpret_cast<const RECT*>(lParam);
            ::SetWindowPos(window_, nullptr, suggested.left, suggested.top, suggested.right - suggested.left, suggested.bottom - suggested.top, SWP_NOZORDER | SWP_NOACTIVATE);
            RequestFrame();
            return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
        case WM_THEMECHANGED:
        case WM_DWMCOLORIZATIONCOLORCHANGED:
            UpdateColors();
            break;
        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE) {
                page_.CheckFiles();
                callbacks_.reloadCss();
                RequestFrame();
            }
            break;
        case WM_MOUSEMOVE:
            SetMouse({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            if (!std::exchange(tracking_, true)) {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window_, 0};
                ::TrackMouseEvent(&track);
            }
            RequestFrame();
            return 0;
        case WM_MOUSELEAVE:
            tracking_ = false;
            if (!input_.down) {
                input_.mouse = {-1, -1};
            }
            RequestFrame();
            return 0;
        case WM_LBUTTONDOWN:
            SetMouse({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            ::SetFocus(window_);
            ::SetCapture(window_);
            input_.down = true;
            input_.pressed = true;
            Frame();
            return 0;
        case WM_LBUTTONUP:
            SetMouse({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            input_.released = std::exchange(input_.down, false);  // before giving up the mouse, which looks like a loss of it
            if (::GetCapture() == window_) {
                ::ReleaseCapture();
            }
            Frame();
            return 0;
        case WM_CAPTURECHANGED:
            if (input_.down && reinterpret_cast<HWND>(lParam) != window_) {
                input_.down = false;
                input_.released = true;
                input_.mouse = {-1, -1};
                RequestFrame();
            }
            return 0;
        case WM_MOUSEWHEEL: {
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ::ScreenToClient(window_, &point);
            SetMouse(point);
            input_.wheel += static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA;
            RequestFrame();
            return 0;
        }
        case WM_KEYDOWN:
            if ((HIWORD(lParam) & KF_REPEAT) != 0 && (wParam == VK_SPACE || wParam == VK_RETURN || wParam == VK_ESCAPE)) {
                return 0;  // holding a key must not press a button again and again
            }
            if (wParam == VK_ESCAPE) {
                Close();
                return 0;
            }
            input_.shift = ::GetKeyState(VK_SHIFT) < 0;
            input_.key = static_cast<int>(wParam);
            Frame();
            // Notepad++ passes messages through IsDialogMessage, which drops
            // letters meant for the window itself rather than for one of its
            // controls. So they are taken before Notepad++ sees them.
            for (MSG typed{}; ::PeekMessage(&typed, window_, WM_CHAR, WM_CHAR, PM_REMOVE);) {
                HandleMessage(WM_CHAR, typed.wParam, typed.lParam);
            }
            return 0;
        case WM_CHAR:
            if (wParam >= L' ' && (::GetKeyState(VK_CONTROL) >= 0 || ::GetKeyState(VK_MENU) < 0)) {
                const bool editing = edit_ != nullptr;
                input_.letter = static_cast<wchar_t>(wParam);
                Frame();
                if (!editing && edit_ != nullptr) {
                    ::SendMessage(edit_, WM_CHAR, wParam, lParam);  // the letter that opened the field belongs into it
                }
            }
            return 0;
        case WM_CTLCOLOREDIT: {
            const COLORREF fill = kit::toColorRef(colors_.field());
            ::SetTextColor(reinterpret_cast<HDC>(wParam), kit::toColorRef(colors_.text));
            ::SetBkColor(reinterpret_cast<HDC>(wParam), fill);
            if (editBrush_ != nullptr) {
                ::DeleteObject(editBrush_);
            }
            editBrush_ = ::CreateSolidBrush(fill);
            return reinterpret_cast<LRESULT>(editBrush_);
        }
        case kEditDone:
            if (edit_ != nullptr) {
                FinishEdit(wParam != FALSE);
                input_.shift = ::GetKeyState(VK_SHIFT) < 0;
                input_.key = static_cast<int>(lParam);
                Frame();
            }
            return 0;
        case kCarryOut:
            CarryOut(static_cast<SettingsPage::Request>(wParam));
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT && reinterpret_cast<HWND>(wParam) == window_) {
                ::SetCursor(::LoadCursor(nullptr, ui_.wantsHandCursor() ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_CLOSE:
            Close();
            return 0;
        default:
            break;
    }
    return ::DefWindowProc(window_, message, wParam, lParam);
}

SettingsWindow::SettingsWindow() = default;
SettingsWindow::~SettingsWindow() = default;

void SettingsWindow::Initialize(HWND nppHandle, const std::filesystem::path& settingsPath, Callbacks callbacks) {
    window_ = std::make_unique<Window>(nppHandle, settingsPath, std::move(callbacks));
}

void SettingsWindow::Show() {
    if (window_) {
        window_->Show();
    }
}

void SettingsWindow::Refresh() {
    if (window_) {
        window_->Refresh();
    }
}

void SettingsWindow::HandleDarkModeChanged() {
    if (window_) {
        window_->HandleDarkModeChanged();
    }
}

void SettingsWindow::HandleNppVisibility(bool visible) {
    if (window_) {
        window_->HandleNppVisibility(visible);
    }
}

void SettingsWindow::Destroy() {
    if (window_) {
        window_->Close();
        window_.reset();
    }
}

}  // namespace nmf
