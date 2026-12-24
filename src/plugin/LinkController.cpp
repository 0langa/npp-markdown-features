#include "plugin/LinkController.h"

#include "core/LinkTools.h"
#include "core/MarkdownDocument.h"
#include "core/Strings.h"
#include "plugin/NppApi.h"

#include <filesystem>
#include <shellapi.h>
#include <sstream>
#include <vector>

namespace nmf {
namespace {

ptrdiff_t Position(HWND scintilla, UINT message, WPARAM wParam = 0, LPARAM lParam = 0) {
    return static_cast<ptrdiff_t>(::SendMessage(scintilla, message, wParam, lParam));
}

std::wstring ReadClipboardText() {
    if (!::OpenClipboard(nullptr)) {
        return {};
    }
    std::wstring text;
    if (HANDLE handle = ::GetClipboardData(CF_UNICODETEXT)) {
        if (const auto* data = static_cast<const wchar_t*>(::GlobalLock(handle))) {
            text = data;
            ::GlobalUnlock(handle);
        }
    }
    ::CloseClipboard();
    return text;
}

std::wstring TrimWide(const std::wstring& value) {
    const auto begin = value.find_first_not_of(L" \t\r\n");
    if (begin == std::wstring::npos) {
        return {};
    }
    const auto end = value.find_last_not_of(L" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

bool IsWebAddress(const std::string& value) {
    return ClassifyLinkTarget(value) == LinkKind::Web && value[0] != '/' && value.find_first_of(" \t\r\n<>") == std::string::npos;
}

}  // namespace

void LinkController::Initialize(const npp::NppData& npp, JumpCallback jump) {
    npp_ = npp;
    jump_ = std::move(jump);
}

void LinkController::SetPasteUrlEnabled(bool enabled) {
    pasteUrlEnabled_ = enabled;
}

bool LinkController::PasteUrlEnabled() const {
    return pasteUrlEnabled_;
}

void LinkController::InsertLink(HWND scintilla, bool image) {
    if (scintilla == nullptr || ::SendMessage(scintilla, npp::SCI_GETSELECTIONS, 0, 0) != 1) {
        return;
    }
    const auto start = Position(scintilla, npp::SCI_GETSELECTIONSTART);
    const auto end = Position(scintilla, npp::SCI_GETSELECTIONEND);
    const auto selected = npp::ScintillaText(scintilla, start, end);

    npp::UndoGroup undo(scintilla);
    const std::string prefix = image ? "![" : "[";
    const std::string replacement = prefix + selected + "]()";
    const auto length = npp::ScintillaReplaceRange(scintilla, start, end, replacement);
    if (selected.empty()) {
        // Caret between the brackets to type the text first.
        ::SendMessage(scintilla, npp::SCI_GOTOPOS, static_cast<WPARAM>(start + static_cast<ptrdiff_t>(prefix.size())), 0);
    } else {
        // Caret between the parens to type the URL.
        ::SendMessage(scintilla, npp::SCI_GOTOPOS, static_cast<WPARAM>(start + length - 1), 0);
    }
}

std::wstring LinkController::FollowLink(HWND scintilla, const std::wstring& documentPath) {
    if (scintilla == nullptr) {
        return {};
    }
    const auto caret = Position(scintilla, npp::SCI_GETCURRENTPOS);
    const int line = npp::ScintillaCaretLine(scintilla);
    const auto lineStart = Position(scintilla, npp::SCI_POSITIONFROMLINE, static_cast<WPARAM>(line));
    const auto link = LinkAtPosition(npp::ScintillaLineText(scintilla, line), npp::ScintillaText(scintilla, lineStart, caret).size());
    if (!link) {
        return L"Markdown Features: no link at the caret";
    }

    const MarkdownDocument document(npp::ScintillaText(scintilla));
    std::string target = link->target;
    if (!link->reference.empty()) {
        const auto resolved = ResolveReference(document.Lines(), link->reference);
        if (!resolved) {
            return L"Markdown Features: no definition for [" + Utf8ToWideLossy(link->reference) + L"]";
        }
        target = *resolved;
    }
    if (target.empty()) {
        return L"Markdown Features: the link has no destination";
    }
    if (ClassifyLinkTarget(target) != LinkKind::Anchor) {
        return OpenTarget(documentPath, target);
    }
    const int heading = AnchorIndex(document).Find(target.substr(1));
    if (heading < 0) {
        return L"Markdown Features: no heading for " + Utf8ToWideLossy(target);
    }
    jump_(heading);
    return {};
}

std::wstring LinkController::OpenTarget(const std::wstring& documentPath, const std::string& target) {
    const auto open = [](const std::wstring& what) {
        ::ShellExecute(nullptr, L"open", what.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    const auto confirm = [this](const std::wstring& what, const std::wstring& address) {
        const auto question = what + L"\n\n" + address.substr(0, 300) + L"\n\nOpen it?";
        return ::MessageBox(npp_._nppHandle, question.c_str(), L"Markdown Features", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
    };
    const auto kind = ClassifyLinkTarget(target);
    if (kind == LinkKind::Web) {
        open(Utf8ToWideLossy(target.rfind("//", 0) == 0 ? "https:" + target : target));
        return {};
    }
    if (kind == LinkKind::OtherScheme) {
        const auto address = Utf8ToWideLossy(target);
        if (confirm(L"This link opens another app:", address)) {
            open(address);
        }
        return {};
    }

    const auto local = SplitLocalTarget(target);
    const auto path = ResolveLocalPath(documentPath, local.path);
    if (IsOnForeignServer(path, documentPath) && !confirm(L"This link opens a file on another computer:", path.wstring())) {
        return {};
    }
    std::error_code ec;
    if (local.path.empty() || !std::filesystem::exists(path, ec)) {
        return L"Markdown Features: not found: " + path.wstring();
    }
    if (std::filesystem::is_directory(path, ec) || IsViewableDocument(path)) {
        open(path.wstring());
        return {};
    }
    if (!::SendMessage(npp_._nppHandle, npp::NPPM_DOOPEN, 0, reinterpret_cast<LPARAM>(path.c_str()))) {
        return L"Markdown Features: could not open " + path.wstring();
    }
    if (!local.fragment.empty()) {
        const int heading = AnchorIndex(MarkdownDocument(npp::ScintillaText(npp::CurrentScintilla(npp_)))).Find(local.fragment);
        if (heading >= 0) {
            jump_(heading);
        }
    }
    return {};
}

LinkController::CheckResult LinkController::CheckLinks(HWND scintilla, const std::wstring& documentPath) {
    if (scintilla == nullptr) {
        return {};
    }
    const auto report = CheckDocumentLinks(MarkdownDocument(npp::ScintillaText(scintilla)), documentPath);
    if (report.issues.empty()) {
        return {L"Markdown Features: no broken links (" + std::to_wstring(report.links) + L" found, " + std::to_wstring(report.unchecked) + L" online or external not checked)", {}};
    }
    std::ostringstream text;
    text << "Markdown link check: " << report.issues.size() << " issue(s)\n";
    text << "Document: " << WideToUtf8(documentPath) << "\n\n";
    for (const auto& issue : report.issues) {
        text << "line " << (issue.line + 1) << ": " << issue.target << " - " << issue.reason << "\n";
    }
    return {L"Markdown Features: " + std::to_wstring(report.issues.size()) + L" link issue(s) found", text.str()};
}

bool LinkController::HandlePaste(HWND scintilla) {
    if (!pasteUrlEnabled_ || scintilla == nullptr || ::SendMessage(scintilla, npp::SCI_GETSELECTIONS, 0, 0) != 1) {
        return false;
    }
    const auto start = Position(scintilla, npp::SCI_GETSELECTIONSTART);
    const auto end = Position(scintilla, npp::SCI_GETSELECTIONEND);
    const int line = static_cast<int>(Position(scintilla, npp::SCI_LINEFROMPOSITION, static_cast<WPARAM>(start)));
    if (start >= end || line != static_cast<int>(Position(scintilla, npp::SCI_LINEFROMPOSITION, static_cast<WPARAM>(end)))) {
        return false;
    }
    const auto url = WideToUtf8(TrimWide(ReadClipboardText()));
    const auto selected = npp::ScintillaText(scintilla, start, end);
    if (!IsWebAddress(url) || IsWebAddress(selected) || BlockMap(MarkdownDocument(npp::ScintillaText(scintilla))).IsCode(line)) {
        return false;
    }

    npp::UndoGroup undo(scintilla);
    const std::string replacement = "[" + selected + "](" + url + ")";
    const auto length = npp::ScintillaReplaceRange(scintilla, start, end, replacement);
    ::SendMessage(scintilla, npp::SCI_GOTOPOS, static_cast<WPARAM>(start + length), 0);
    return true;
}

}  // namespace nmf
