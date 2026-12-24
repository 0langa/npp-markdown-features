#pragma once

#include "plugin/NppApi.h"

#include <functional>
#include <string>
#include <windows.h>

namespace nmf {

// Scintilla/NPP glue for core/LinkTools: insert link/image scaffolds, follow
// links, paste-URL-over-selection, and a local link checker.
class LinkController {
public:
    // Shows a line of the active document, in the editor or the preview.
    using JumpCallback = std::function<void(int line)>;
    void Initialize(const npp::NppData& npp, JumpCallback jump);

    void SetPasteUrlEnabled(bool enabled);
    bool PasteUrlEnabled() const;

    // Insert [text](url) or ![alt](url) around the selection; caret lands in
    // the first empty slot.
    void InsertLink(HWND scintilla, bool image);

    // Open the link at the caret: a heading in this document, or any other
    // target through OpenTarget. Returns a status bar message.
    std::wstring FollowLink(HWND scintilla, const std::wstring& documentPath);

    // Open a web address in the browser and a file in Notepad++; pictures,
    // media and office documents open in their own app. Nothing is ever run,
    // and other kinds of address ask first. Returns a status bar message.
    std::wstring OpenTarget(const std::wstring& documentPath, const std::string& target);

    // Validate all local links/anchors in the document. status is always
    // set; reportUtf8 is non-empty when issues were found (caller shows it).
    struct CheckResult {
        std::wstring status;
        std::string reportUtf8;
    };
    CheckResult CheckLinks(HWND scintilla, const std::wstring& documentPath);

    // A URL on the clipboard and a text selection -> [sel](url). Returns true
    // when that replaced the normal paste.
    bool HandlePaste(HWND scintilla);

private:
    npp::NppData npp_{};
    JumpCallback jump_{};
    bool pasteUrlEnabled_{true};
};

}  // namespace nmf
