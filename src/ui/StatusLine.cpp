#include "ui/StatusLine.h"

#include "plugin/NppApi.h"

#include <commctrl.h>

namespace nmf {
namespace {

constexpr ULONGLONG kMessageDuration = 5000;

}  // namespace

void StatusLine::Initialize(HWND npp) {
    npp_ = npp;
    statusBar_ = ::FindWindowEx(npp, nullptr, STATUSCLASSNAME, nullptr);
}

void StatusLine::ShowMessage(const std::wstring& text) {
    if (text.empty()) {
        return;
    }
    Write(text);
    messageUntil_ = ::GetTickCount64() + kMessageDuration;
}

void StatusLine::ShowStats(const std::wstring& text) {
    if (MessageTimeLeft() == 0) {
        Write(text);
    }
}

void StatusLine::ClearStats() {
    if (MessageTimeLeft() != 0 || written_.empty()) {
        return;
    }
    // Notepad++ may have replaced our text already, for example when another
    // document became active.
    if (Read() == written_) {
        npp::SetStatus(npp_, original_);
    }
    written_.clear();
}

UINT StatusLine::MessageTimeLeft() const {
    const auto now = ::GetTickCount64();
    return messageUntil_ > now ? static_cast<UINT>(messageUntil_ - now) : 0;
}

std::wstring StatusLine::Read() const {
    const auto length = LOWORD(::SendMessage(statusBar_, SB_GETTEXTLENGTH, npp::STATUSBAR_DOC_TYPE, 0));
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    ::SendMessage(statusBar_, SB_GETTEXT, npp::STATUSBAR_DOC_TYPE, reinterpret_cast<LPARAM>(text.data()));
    text.resize(length);
    return text;
}

void StatusLine::Write(const std::wstring& text) {
    const auto current = Read();
    if (written_.empty() || current != written_) {
        original_ = current;
    }
    if (current != text) {
        npp::SetStatus(npp_, text);
    }
    written_ = text;
}

}  // namespace nmf
