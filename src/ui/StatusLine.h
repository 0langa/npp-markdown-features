#pragma once

#include <string>
#include <windows.h>

namespace nmf {

// Writes to the wide left field of the Notepad++ status bar, which otherwise
// names the document type. Messages stay for a few seconds and win over the
// live statistics; clearing brings Notepad++'s own text back.
class StatusLine {
public:
    void Initialize(HWND npp);
    void ShowMessage(const std::wstring& text);
    void ShowStats(const std::wstring& text);
    void ClearStats();
    // Milliseconds until a message makes room again, 0 when none is shown.
    UINT MessageTimeLeft() const;

private:
    std::wstring Read() const;
    void Write(const std::wstring& text);

    HWND npp_{};
    HWND statusBar_{};
    std::wstring original_{};  // what Notepad++ had there
    std::wstring written_{};   // what we put there
    ULONGLONG messageUntil_{0};
};

}  // namespace nmf
