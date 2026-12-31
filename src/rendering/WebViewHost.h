#pragma once

#include "core/ScrollSync.h"

#include <functional>
#include <string>
#include <windows.h>
#include <unknwn.h>
#include <EventToken.h>
#include <WebView2.h>
#include <wrl.h>

namespace nmf {

// The rendered page, laid over the Scintilla window whose document it shows.
class WebViewHost {
public:
    struct Callbacks {
        // The reader followed a link: a web address, or a file: URL for
        // anything on disk.
        std::function<void(const std::string& target)> openLink;
        // WebView2 cannot run; the source has to be shown again.
        std::function<void(HRESULT reason)> unavailable;
        std::function<void()> zoomChanged;
    };

    WebViewHost();
    ~WebViewHost();

    WebViewHost(const WebViewHost&) = delete;
    WebViewHost& operator=(const WebViewHost&) = delete;

    void SetCallbacks(Callbacks callbacks);
    bool IsVisibleFor(HWND scintilla) const;
    bool OwnsWindow(HWND window) const;  // the page or something inside it
    void ShowHtml(HWND scintillaParent, const std::string& html, const std::wstring& sourcePath, const ScrollTarget& scrollTarget);
    ScrollTarget Hide();
    ScrollTarget LastScrollTarget() const;
    void ScrollToSourceLine(double sourceLine);
    // Moves the keyboard focus from the covered editor to the page, once the
    // message being handled is done.
    void TakeFocus();
    // Opens the browser's print dialog as soon as the page is complete.
    void Print();
    double ZoomFactor() const;
    void SetZoomFactor(double zoom);  // applied now and on controller creation
    void Resize();
    void Destroy();
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

private:
    bool EnsureHostWindow(HWND scintillaParent);
    void EnsureWebView();
    void OnControllerCreated(ICoreWebView2Controller* controller);
    void OnProcessFailed(COREWEBVIEW2_PROCESS_FAILED_KIND kind);
    void ReleaseWebView();
    void ReportUnavailable(HRESULT reason);
    void Navigate();
    void OnNavigationStarting(ICoreWebView2NavigationStartingEventArgs* args);
    void OnPageReady();   // the document is parsed
    void OnPageLoaded();  // images have arrived too
    Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> Respond(const std::wstring& url) const;
    bool IsCurrentPage(const std::wstring& url) const;
    void FollowLink(const std::wstring& url, bool userInitiated);
    void HandleAccelerator(ICoreWebView2AcceleratorKeyPressedEventArgs* args);
    void PrintIfComplete();
    void PlacePage(const ScrollTarget& target);
    void CaptureScrollPosition();
    // The host is a child of Scintilla and only covers its client area, so the
    // editor's own scrollbars would show beside the WebView's; hide them while shown.
    void HideEditorScrollbars(HWND scintilla);
    void RestoreEditorScrollbars();

    HWND parentScintilla_{};
    HWND scrollbarsHiddenOn_{};
    bool savedVScrollBar_{true};
    bool savedHScrollBar_{true};
    HWND hostWindow_{};
    Callbacks callbacks_{};

    std::wstring sourcePath_{};
    std::string html_{};
    unsigned generation_{0};   // which rendering the page belongs to
    unsigned recoveredGeneration_{0};  // reloaded after a crash
    UINT64 navigationId_{0};
    bool pageReady_{false};
    bool pageLoaded_{false};
    bool diagramsDrawn_{true};
    ScrollTarget scrollTarget_{};

    bool altAlone_{false};  // Alt went down and no other key since
    bool webViewCreating_{false};
    bool printPending_{false};
    double zoomFactor_{1.0};
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment_;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
    Microsoft::WRL::ComPtr<ICoreWebView2> webView_;
};

}  // namespace nmf
