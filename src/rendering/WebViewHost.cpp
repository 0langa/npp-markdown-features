#include "rendering/WebViewHost.h"

#include "core/HtmlExport.h"
#include "core/LinkTools.h"
#include "core/PreviewUrl.h"
#include "core/Strings.h"
#include "plugin/NppApi.h"
#include "plugin/PluginResources.h"
#include "plugin/PreviewCommands.h"
#include "rendering/PreviewScript.h"
#include "rendering/WebViewUserDataFolder.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <nlohmann/json.hpp>
#include <shlwapi.h>

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace nmf {
namespace {

constexpr wchar_t kHostWindowClass[] = L"NppMarkdownFeaturesWebViewHost";
constexpr UINT kFocusPage = WM_APP + 1;
constexpr UINT kOpenLink = WM_APP + 2;     // lParam: std::string* the receiver frees
constexpr UINT kUnavailable = WM_APP + 3;  // wParam: HRESULT
constexpr UINT kRestart = WM_APP + 4;
constexpr UINT_PTR kLayoutTimer = 1;

// Always show the current files, and run nothing on the page: the sandbox stops
// scripts, forms and automatic redirects. Links work, FollowLink handles them.
constexpr wchar_t kResponseHeaders[] = L"Cache-Control: no-store\r\nContent-Security-Policy: sandbox allow-same-origin allow-popups\r\n";

constexpr UINT kSciSetHScrollBar = 2130;
constexpr UINT kSciGetHScrollBar = 2131;
constexpr UINT kSciSetVScrollBar = 2280;
constexpr UINT kSciGetVScrollBar = 2281;

// Embedded scripts are injected via ExecuteScript (host-privileged), so page
// scripts stay disabled and Markdown content cannot run its own JavaScript.
std::wstring ReadEmbeddedScript(int resourceId) {
    HMODULE module = npp::PluginInstance();
    HRSRC resource = ::FindResource(module, MAKEINTRESOURCE(resourceId), RT_RCDATA);
    if (resource == nullptr) {
        return {};
    }
    HGLOBAL handle = ::LoadResource(module, resource);
    const auto size = ::SizeofResource(module, resource);
    const auto* data = handle != nullptr ? static_cast<const char*>(::LockResource(handle)) : nullptr;
    return data != nullptr ? Utf8ToWide(std::string(data, size)) : std::wstring{};
}

const std::wstring& HighlightScript() {
    static const std::wstring script = ReadEmbeddedScript(IDR_NMF_HLJS);
    return script;
}

const std::wstring& MermaidScript() {
    static const std::wstring script = ReadEmbeddedScript(IDR_NMF_MERMAID);
    return script;
}

void RegisterHostWindowClass() {
    static bool registered = false;
    if (registered) {
        return;
    }
    WNDCLASSEX wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WebViewHost::WindowProc;
    wc.hInstance = npp::PluginInstance();
    wc.hCursor = ::LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kHostWindowClass;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    ::RegisterClassEx(&wc);
    registered = true;
}

template <typename Args>
std::wstring UriOf(Args* args) {
    LPWSTR raw = nullptr;
    if (FAILED(args->get_Uri(&raw)) || raw == nullptr) {
        return {};
    }
    std::wstring uri(raw);
    ::CoTaskMemFree(raw);
    return uri;
}

// Addresses that are absolute on disk cannot resolve against the page's own
// address, so point them into the preview explicitly.
std::string ServeAbsolutePaths(const std::string& html, unsigned generation, const std::wstring& documentPath) {
    return RewriteUrls(html, [&](const std::string& url) -> std::optional<std::string> {
        if (ClassifyLinkTarget(url) != LinkKind::LocalFile) {
            return std::nullopt;
        }
        const auto target = SplitLocalTarget(url);
        if (!std::filesystem::path(Utf8ToWideLossy(target.path)).has_root_path()) {
            return std::nullopt;
        }
        const auto address = PreviewUrl(generation, ResolveLocalPath(documentPath, target.path).wstring());
        return target.fragment.empty() ? address : address + "#" + target.fragment;
    });
}

}  // namespace

WebViewHost::WebViewHost() = default;

WebViewHost::~WebViewHost() {
    Destroy();
}

void WebViewHost::SetCallbacks(Callbacks callbacks) {
    callbacks_ = std::move(callbacks);
}

bool WebViewHost::IsVisibleFor(HWND scintilla) const {
    return parentScintilla_ == scintilla && hostWindow_ && ::IsWindowVisible(hostWindow_);
}

bool WebViewHost::OwnsWindow(HWND window) const {
    return hostWindow_ != nullptr && window != nullptr && (window == hostWindow_ || ::IsChild(hostWindow_, window));
}

void WebViewHost::ShowHtml(HWND scintillaParent, const std::string& html, const std::wstring& sourcePath, const ScrollTarget& scrollTarget) {
    parentScintilla_ = scintillaParent;
    sourcePath_ = sourcePath;
    ++generation_;
    html_ = ServeAbsolutePaths(html, generation_, sourcePath_);
    pageReady_ = false;
    pageLoaded_ = false;
    scrollTarget_ = scrollTarget;
    scrollTarget_.ratio = std::clamp(scrollTarget_.ratio, 0.0, 1.0);
    if (!EnsureHostWindow(scintillaParent)) {
        return;
    }
    HideEditorScrollbars(scintillaParent);
    ::ShowWindow(hostWindow_, SW_SHOW);
    ::SetTimer(hostWindow_, kLayoutTimer, 250, nullptr);
    Resize();
    EnsureWebView();
    Navigate();
    TakeFocus();
}

ScrollTarget WebViewHost::Hide() {
    if (hostWindow_ != nullptr) {
        ::KillTimer(hostWindow_, kLayoutTimer);
        const bool focused = OwnsWindow(::GetFocus());
        ::ShowWindow(hostWindow_, SW_HIDE);
        if (focused) {
            ::SetFocus(parentScintilla_);
        }
    }
    RestoreEditorScrollbars();
    return scrollTarget_;
}

ScrollTarget WebViewHost::LastScrollTarget() const {
    return scrollTarget_;
}

void WebViewHost::ScrollToSourceLine(double sourceLine) {
    scrollTarget_ = {scrollTarget_.ratio, sourceLine};
    if (pageReady_) {
        PlacePage(scrollTarget_);
    }
}

void WebViewHost::TakeFocus() {
    if (hostWindow_ != nullptr) {
        ::PostMessage(hostWindow_, kFocusPage, 0, 0);
    }
}

void WebViewHost::Print() {
    printPending_ = true;
    PrintIfComplete();
}

void WebViewHost::PrintIfComplete() {
    if (!printPending_ || !webView_ || !pageLoaded_ || !diagramsDrawn_) {
        return;
    }
    printPending_ = false;
    ComPtr<ICoreWebView2_16> webView16;
    if (SUCCEEDED(webView_.As(&webView16)) && webView16) {
        webView16->ShowPrintUI(COREWEBVIEW2_PRINT_DIALOG_KIND_BROWSER);
        return;
    }
    webView_->ExecuteScript(L"window.print();", nullptr);
}

double WebViewHost::ZoomFactor() const {
    return zoomFactor_;
}

void WebViewHost::SetZoomFactor(double zoom) {
    zoomFactor_ = std::clamp(zoom, 0.25, 5.0);
    if (controller_) {
        controller_->put_ZoomFactor(zoomFactor_);
    }
}

void WebViewHost::Resize() {
    if (hostWindow_ == nullptr || parentScintilla_ == nullptr) {
        return;
    }
    RECT rect{};
    ::GetClientRect(parentScintilla_, &rect);
    // A delayed controller creation or timer must not reopen a dismissed preview.
    ::SetWindowPos(hostWindow_, HWND_TOP, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOACTIVATE);
    if (controller_) {
        controller_->put_Bounds(rect);
    }
}

void WebViewHost::Destroy() {
    RestoreEditorScrollbars();
    if (controller_) {
        controller_->Close();
    }
    ReleaseWebView();
    if (hostWindow_ != nullptr) {
        ::KillTimer(hostWindow_, kLayoutTimer);
        ::DestroyWindow(hostWindow_);
        hostWindow_ = nullptr;
    }
}

void WebViewHost::HideEditorScrollbars(HWND scintilla) {
    if (scintilla == scrollbarsHiddenOn_) {
        return;
    }
    RestoreEditorScrollbars();
    savedVScrollBar_ = ::SendMessage(scintilla, kSciGetVScrollBar, 0, 0) != 0;
    savedHScrollBar_ = ::SendMessage(scintilla, kSciGetHScrollBar, 0, 0) != 0;
    ::SendMessage(scintilla, kSciSetVScrollBar, FALSE, 0);
    ::SendMessage(scintilla, kSciSetHScrollBar, FALSE, 0);
    scrollbarsHiddenOn_ = scintilla;
}

void WebViewHost::RestoreEditorScrollbars() {
    if (scrollbarsHiddenOn_ == nullptr) {
        return;
    }
    if (::IsWindow(scrollbarsHiddenOn_)) {
        ::SendMessage(scrollbarsHiddenOn_, kSciSetVScrollBar, savedVScrollBar_ ? TRUE : FALSE, 0);
        ::SendMessage(scrollbarsHiddenOn_, kSciSetHScrollBar, savedHScrollBar_ ? TRUE : FALSE, 0);
    }
    scrollbarsHiddenOn_ = nullptr;
}

bool WebViewHost::EnsureHostWindow(HWND scintillaParent) {
    if (scintillaParent == nullptr) {
        return false;
    }
    RegisterHostWindowClass();
    if (hostWindow_ != nullptr) {
        if (::GetParent(hostWindow_) != scintillaParent) {
            ::SetParent(hostWindow_, scintillaParent);
        }
        return true;
    }
    hostWindow_ = ::CreateWindowEx(
        0,
        kHostWindowClass,
        L"",
        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0,
        0,
        0,
        0,
        scintillaParent,
        nullptr,
        npp::PluginInstance(),
        this);
    return hostWindow_ != nullptr;
}

void WebViewHost::EnsureWebView() {
    if (webView_ || webViewCreating_) {
        return;
    }
    webViewCreating_ = true;
    const auto userDataFolder = DefaultWebViewUserDataFolder();
    std::error_code ec;
    std::filesystem::create_directories(userDataFolder, ec);
    const HRESULT started = CreateCoreWebView2EnvironmentWithOptions(
        nullptr,
        userDataFolder.c_str(),
        nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                if (hostWindow_ == nullptr) {
                    return S_OK;  // shut down in the meantime
                }
                if (FAILED(result) || environment == nullptr) {
                    ReportUnavailable(result);
                    return S_OK;
                }
                environment_ = environment;
                environment_->CreateCoreWebView2Controller(
                    hostWindow_,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [this](HRESULT controllerResult, ICoreWebView2Controller* controller) -> HRESULT {
                            if (hostWindow_ == nullptr) {
                                return S_OK;
                            }
                            if (FAILED(controllerResult) || controller == nullptr) {
                                ReportUnavailable(controllerResult);
                                return S_OK;
                            }
                            webViewCreating_ = false;
                            OnControllerCreated(controller);
                            return S_OK;
                        })
                        .Get());
                return S_OK;
            })
            .Get());
    if (FAILED(started)) {
        ReportUnavailable(started);
    }
}

void WebViewHost::OnControllerCreated(ICoreWebView2Controller* controller) {
    controller_ = controller;
    controller_->get_CoreWebView2(&webView_);
    if (!webView_) {
        ReportUnavailable(E_FAIL);
        return;
    }

    EventRegistrationToken token{};
    controller_->add_AcceleratorKeyPressed(
        Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
            [this](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT {
                HandleAccelerator(args);
                return S_OK;
            })
            .Get(),
        &token);
    controller_->put_ZoomFactor(zoomFactor_);
    controller_->add_ZoomFactorChanged(
        Callback<ICoreWebView2ZoomFactorChangedEventHandler>(
            [this](ICoreWebView2Controller* sender, IUnknown*) -> HRESULT {
                double zoom = 1.0;
                if (sender != nullptr && SUCCEEDED(sender->get_ZoomFactor(&zoom))) {
                    zoomFactor_ = zoom;
                    if (callbacks_.zoomChanged) {
                        callbacks_.zoomChanged();
                    }
                }
                return S_OK;
            })
            .Get(),
        &token);

    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(webView_->get_Settings(&settings)) && settings) {
        settings->put_IsScriptEnabled(FALSE);
        settings->put_AreDefaultContextMenusEnabled(TRUE);
        settings->put_AreDevToolsEnabled(TRUE);
    }

    webView_->AddWebResourceRequestedFilter((std::wstring(kPreviewOrigin) + L"*").c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    webView_->add_WebResourceRequested(
        Callback<ICoreWebView2WebResourceRequestedEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                ComPtr<ICoreWebView2WebResourceRequest> request;
                if (SUCCEEDED(args->get_Request(&request)) && request) {
                    args->put_Response(Respond(UriOf(request.Get())).Get());
                }
                return S_OK;
            })
            .Get(),
        &token);
    webView_->add_NavigationStarting(
        Callback<ICoreWebView2NavigationStartingEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                OnNavigationStarting(args);
                return S_OK;
            })
            .Get(),
        &token);
    // Links with a target window, and Ctrl or middle clicks.
    webView_->add_NewWindowRequested(
        Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                BOOL userInitiated = FALSE;
                args->get_IsUserInitiated(&userInitiated);
                args->put_Handled(TRUE);
                FollowLink(UriOf(args), userInitiated != FALSE);
                return S_OK;
            })
            .Get(),
        &token);
    ComPtr<ICoreWebView2_2> webView2;
    if (SUCCEEDED(webView_.As(&webView2)) && webView2) {
        webView2->add_DOMContentLoaded(
            Callback<ICoreWebView2DOMContentLoadedEventHandler>(
                [this](ICoreWebView2*, ICoreWebView2DOMContentLoadedEventArgs* args) -> HRESULT {
                    UINT64 id = 0;
                    if (SUCCEEDED(args->get_NavigationId(&id)) && id == navigationId_) {
                        OnPageReady();
                    }
                    return S_OK;
                })
                .Get(),
            &token);
    }
    webView_->add_NavigationCompleted(
        Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                // Replaced renderings complete too, as cancelled navigations.
                UINT64 id = 0;
                if (SUCCEEDED(args->get_NavigationId(&id)) && id == navigationId_) {
                    OnPageLoaded();
                }
                return S_OK;
            })
            .Get(),
        &token);

    webView_->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                // Only kDiagramScript sends one, when it is done.
                LPWSTR page = nullptr;
                if (SUCCEEDED(args->get_Source(&page)) && page != nullptr) {
                    if (IsCurrentPage(page)) {
                        diagramsDrawn_ = true;
                        PrintIfComplete();
                    }
                    ::CoTaskMemFree(page);
                }
                return S_OK;
            })
            .Get(),
        &token);
    webView_->add_ProcessFailed(
        Callback<ICoreWebView2ProcessFailedEventHandler>(
            [this](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* args) -> HRESULT {
                COREWEBVIEW2_PROCESS_FAILED_KIND kind{};
                args->get_ProcessFailedKind(&kind);
                OnProcessFailed(kind);
                return S_OK;
            })
            .Get(),
        &token);

    Resize();
    Navigate();
    TakeFocus();
}

// The browser runs in its own processes, which can crash or be ended. Load the
// page again, but only once in case the page itself is the reason.
void WebViewHost::OnProcessFailed(COREWEBVIEW2_PROCESS_FAILED_KIND kind) {
    const bool browser = kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
    if (!browser && kind != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) {
        return;  // helper processes restart by themselves
    }
    pageReady_ = false;
    if (browser) {
        ::PostMessage(hostWindow_, kRestart, 0, 0);
    } else if (recoveredGeneration_ != generation_) {
        recoveredGeneration_ = generation_;
        Navigate();
    }
}

void WebViewHost::ReleaseWebView() {
    webView_.Reset();
    controller_.Reset();
    environment_.Reset();
}

void WebViewHost::ReportUnavailable(HRESULT reason) {
    webViewCreating_ = false;
    printPending_ = false;
    ReleaseWebView();
    ::PostMessage(hostWindow_, kUnavailable, static_cast<WPARAM>(reason), 0);
}

void WebViewHost::Navigate() {
    if (webView_ && generation_ != 0) {
        webView_->Navigate(Utf8ToWide(PreviewUrl(generation_, sourcePath_)).c_str());
    }
}

bool WebViewHost::IsCurrentPage(const std::wstring& url) const {
    const auto address = ParsePreviewUrl(url);
    return address && address->generation == generation_ && address->filePath == sourcePath_;
}

ComPtr<ICoreWebView2WebResourceResponse> WebViewHost::Respond(const std::wstring& url) const {
    ComPtr<IStream> content;
    std::wstring type;
    const auto address = ParsePreviewUrl(url);
    if (IsCurrentPage(url)) {
        content.Attach(::SHCreateMemStream(reinterpret_cast<const BYTE*>(html_.data()), static_cast<UINT>(html_.size())));
        type = L"text/html; charset=utf-8";
    } else if (address && address->generation == generation_ && !IsOnForeignServer(address->filePath, sourcePath_)) {
        if (const wchar_t* embeddable = EmbeddableContentType(address->filePath)) {
            type = embeddable;
            ::SHCreateStreamOnFileEx(address->filePath.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, nullptr, &content);
        }
    }
    ComPtr<ICoreWebView2WebResourceResponse> response;
    environment_->CreateWebResourceResponse(
        content.Get(),
        content ? 200 : 404,
        content ? L"OK" : L"Not Found",
        (std::wstring(kResponseHeaders) + L"Content-Type: " + (content ? type : L"text/plain")).c_str(),
        &response);
    return response;
}

void WebViewHost::OnNavigationStarting(ICoreWebView2NavigationStartingEventArgs* args) {
    const auto url = UriOf(args);
    if (IsCurrentPage(url)) {
        args->get_NavigationId(&navigationId_);
        pageReady_ = false;
        pageLoaded_ = false;
        return;
    }
    // Links leave the preview, and going back would show a page that no longer
    // matches the open tab.
    BOOL userInitiated = FALSE;
    args->get_IsUserInitiated(&userInitiated);
    args->put_Cancel(TRUE);
    FollowLink(url, userInitiated != FALSE);
}

void WebViewHost::FollowLink(const std::wstring& url, bool userInitiated) {
    std::string target = WideToUtf8(url);
    const bool local = target.rfind("file:", 0) == 0;  // a file dropped onto the page
    if (const auto address = ParsePreviewUrl(url)) {
        if (address->generation != generation_) {
            return;
        }
        const auto path = target.find('/', std::wstring(kPreviewOrigin).size());
        target = "file:///" + target.substr(path + 1);
    } else if (url.rfind(kPreviewOrigin, 0) == 0 || url.rfind(L"view-source:", 0) == 0) {
        return;
    }
    // A page may redirect by itself; only the reader opens links.
    if (userInitiated || local) {
        ::PostMessage(hostWindow_, kOpenLink, 0, reinterpret_cast<LPARAM>(new std::string(std::move(target))));
    }
}

void WebViewHost::OnPageReady() {
    webView_->ExecuteScript(kPreviewScript, nullptr);
    // Before the libraries: they take long enough for the page's top to show.
    PlacePage(scrollTarget_);
    if (html_.find("<pre") != std::string::npos && !HighlightScript().empty()) {
        webView_->ExecuteScript(HighlightScript().c_str(), nullptr);
        webView_->ExecuteScript(L"if (window.hljs) { hljs.highlightAll(); }", nullptr);
    }
    diagramsDrawn_ = html_.find("language-mermaid") == std::string::npos || MermaidScript().empty();
    if (!diagramsDrawn_) {
        webView_->ExecuteScript(MermaidScript().c_str(), nullptr);
        webView_->ExecuteScript(kDiagramScript, nullptr);
    }
    pageReady_ = true;
}

void WebViewHost::OnPageLoaded() {
    webView_->ExecuteScript(L"nmfPreview.settle();", nullptr);
    pageLoaded_ = true;
    PrintIfComplete();
}

void WebViewHost::PlacePage(const ScrollTarget& target) {
    webView_->ExecuteScript((L"nmfPreview.place(" + std::to_wstring(target.sourceLine) + L", " + std::to_wstring(target.ratio) + L");").c_str(), nullptr);
}

void WebViewHost::CaptureScrollPosition() {
    if (!webView_ || !pageReady_) {
        return;
    }
    webView_->ExecuteScript(
        L"nmfPreview.capture();",
        Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [this, generation = generation_](HRESULT result, LPCWSTR json) -> HRESULT {
                if (FAILED(result) || json == nullptr || generation != generation_ || !pageReady_) {
                    return S_OK;
                }
                const auto position = nlohmann::json::parse(WideToUtf8(json), nullptr, false);
                if (position.is_object() && position["line"].is_number() && position["ratio"].is_number()) {
                    scrollTarget_ = {std::clamp(position["ratio"].get<double>(), 0.0, 1.0), position["line"].get<double>()};
                }
                return S_OK;
            })
            .Get());
}

void WebViewHost::HandleAccelerator(ICoreWebView2AcceleratorKeyPressedEventArgs* args) {
    COREWEBVIEW2_KEY_EVENT_KIND kind{};
    UINT key = 0;
    INT lParam = 0;
    if (FAILED(args->get_KeyEventKind(&kind)) || FAILED(args->get_VirtualKey(&key)) || FAILED(args->get_KeyEventLParam(&lParam))) {
        return;
    }
    const bool systemKey = kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN || kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_UP;
    if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_UP || kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_UP) {
        // Windows opens the menu bar when Alt is tapped, but not from a page
        // that runs in another process.
        if (key == VK_MENU && altAlone_) {
            ::PostMessage(::GetAncestor(hostWindow_, GA_ROOT), WM_SYSCOMMAND, SC_KEYMENU, 0);
        }
        return;
    }
    altAlone_ = systemKey && key == VK_MENU;

    const auto down = [](int modifier) { return (::GetKeyState(modifier) & 0x8000) != 0; };
    if (key == VK_MENU || preview::BelongsToPage(key, down(VK_CONTROL), down(VK_SHIFT), down(VK_MENU))) {
        return;
    }
    args->put_Handled(TRUE);
    COREWEBVIEW2_PHYSICAL_KEY_STATUS status{};
    if (SUCCEEDED(args->get_PhysicalKeyStatus(&status)) && status.WasKeyDown) {
        return;
    }
    // Notepad++'s message loop matches posted keys against its own shortcuts,
    // remapped and plugin ones included. Whatever it does not know ends in the
    // host window, which ignores it, and never in the covered editor.
    ::PostMessage(hostWindow_, systemKey ? WM_SYSKEYDOWN : WM_KEYDOWN, key, lParam);
}

LRESULT CALLBACK WebViewHost::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<CREATESTRUCT*>(lParam);
        ::SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* self = reinterpret_cast<WebViewHost*>(::GetWindowLongPtr(hwnd, GWLP_USERDATA));
    if (self == nullptr) {
        return ::DefWindowProc(hwnd, message, wParam, lParam);
    }
    switch (message) {
        case WM_SIZE:
            self->Resize();
            break;
        case WM_TIMER:
            if (wParam == kLayoutTimer) {
                self->Resize();
                self->CaptureScrollPosition();
                return 0;
            }
            break;
        case WM_SETFOCUS:
            self->TakeFocus();
            return 0;
        case kFocusPage:
            if (self->controller_ && ::IsWindowVisible(hwnd) && (::GetFocus() == self->parentScintilla_ || ::GetFocus() == hwnd)) {
                self->controller_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            }
            return 0;
        case kOpenLink: {
            const std::unique_ptr<std::string> target(reinterpret_cast<std::string*>(lParam));
            if (self->callbacks_.openLink) {
                self->callbacks_.openLink(*target);
            }
            return 0;
        }
        case kRestart:
            self->ReleaseWebView();
            if (::IsWindowVisible(hwnd) && self->recoveredGeneration_ != self->generation_) {
                self->recoveredGeneration_ = self->generation_;
                self->EnsureWebView();
            }
            return 0;
        case kUnavailable:
            if (self->callbacks_.unavailable) {
                self->callbacks_.unavailable(static_cast<HRESULT>(wParam));
            }
            return 0;
        default:
            break;
    }
    return ::DefWindowProc(hwnd, message, wParam, lParam);
}

}  // namespace nmf
