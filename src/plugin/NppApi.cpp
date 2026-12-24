#include "plugin/NppApi.h"

#include "core/LineDiff.h"
#include "core/MarkdownDocument.h"
#include "core/Strings.h"

#include <string>
#include <vector>
#include <algorithm>

namespace nmf::npp {
namespace {

bool IsUtf8(HWND scintilla) {
    return ::SendMessage(scintilla, SCI_GETCODEPAGE, 0, 0) == SC_CP_UTF8;
}

}  // namespace

HINSTANCE PluginInstance() {
    static const HMODULE module = [] {
        HMODULE handle = nullptr;
        ::GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&PluginInstance),
            &handle);
        return handle;
    }();
    return module;
}

HWND CurrentScintilla(const NppData& data) {
    int current = 0;
    ::SendMessage(data._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, reinterpret_cast<LPARAM>(&current));
    if (current == 1) {
        return data._scintillaSecondHandle;
    }
    return data._scintillaMainHandle;
}

std::wstring CurrentFilePath(HWND nppHandle) {
    std::wstring buffer(32768, L'\0');
    const auto ok = ::SendMessage(nppHandle, NPPM_GETFULLCURRENTPATH, buffer.size(), reinterpret_cast<LPARAM>(buffer.data()));
    if (!ok) {
        return {};
    }
    buffer.resize(wcsnlen_s(buffer.c_str(), buffer.size()));
    return buffer;
}

std::wstring PluginConfigDirectory(HWND nppHandle) {
    const auto required = static_cast<size_t>(::SendMessage(nppHandle, NPPM_GETPLUGINSCONFIGDIR, 0, 0));
    if (required == 0) {
        return {};
    }
    std::wstring buffer(required + 1, L'\0');
    const auto ok = ::SendMessage(nppHandle, NPPM_GETPLUGINSCONFIGDIR, buffer.size(), reinterpret_cast<LPARAM>(buffer.data()));
    if (!ok) {
        return {};
    }
    buffer.resize(wcsnlen_s(buffer.c_str(), buffer.size()));
    return buffer;
}

void SetStatus(HWND nppHandle, const std::wstring& text) {
    if (nppHandle != nullptr) {
        ::SendMessage(nppHandle, NPPM_SETSTATUSBAR, STATUSBAR_DOC_TYPE, reinterpret_cast<LPARAM>(text.c_str()));
    }
}

void SetMenuChecked(HWND nppHandle, int commandId, bool checked) {
    if (nppHandle != nullptr && commandId != 0) {
        ::SendMessage(nppHandle, NPPM_SETMENUITEMCHECK, commandId, checked ? TRUE : FALSE);
    }
}

double ScintillaViewportRatio(HWND scintilla) {
    if (scintilla == nullptr) {
        return 0.0;
    }
    const auto firstVisible = static_cast<double>(::SendMessage(scintilla, SCI_GETFIRSTVISIBLELINE, 0, 0));
    const auto lineCount = static_cast<double>(::SendMessage(scintilla, SCI_GETLINECOUNT, 0, 0));
    const auto linesOnScreen = static_cast<double>(::SendMessage(scintilla, SCI_LINESONSCREEN, 0, 0));
    const auto maxFirstVisible = std::max(1.0, lineCount - linesOnScreen);
    return std::clamp(firstVisible / maxFirstVisible, 0.0, 1.0);
}

int ScintillaFirstVisibleLine(HWND scintilla) {
    if (scintilla == nullptr) {
        return 0;
    }
    // SCI_GETFIRSTVISIBLELINE reports display lines; with word wrap or folding
    // these diverge from document lines, which is what source mapping needs.
    const auto displayLine = ::SendMessage(scintilla, SCI_GETFIRSTVISIBLELINE, 0, 0);
    return static_cast<int>(::SendMessage(scintilla, SCI_DOCLINEFROMVISIBLE, displayLine, 0));
}

void SetScintillaViewportRatio(HWND scintilla, double ratio) {
    if (scintilla == nullptr) {
        return;
    }
    ratio = std::clamp(ratio, 0.0, 1.0);
    const auto current = static_cast<int>(::SendMessage(scintilla, SCI_GETFIRSTVISIBLELINE, 0, 0));
    const auto lineCount = static_cast<double>(::SendMessage(scintilla, SCI_GETLINECOUNT, 0, 0));
    const auto linesOnScreen = static_cast<double>(::SendMessage(scintilla, SCI_LINESONSCREEN, 0, 0));
    const auto maxFirstVisible = std::max(0.0, lineCount - linesOnScreen);
    const auto target = static_cast<int>(maxFirstVisible * ratio);
    ::SendMessage(scintilla, SCI_LINESCROLL, 0, target - current);
}

void SetScintillaFirstVisibleLine(HWND scintilla, int line) {
    if (scintilla == nullptr) {
        return;
    }
    const auto displayLine = static_cast<int>(::SendMessage(scintilla, SCI_VISIBLEFROMDOCLINE, line, 0));
    const auto current = static_cast<int>(::SendMessage(scintilla, SCI_GETFIRSTVISIBLELINE, 0, 0));
    ::SendMessage(scintilla, SCI_LINESCROLL, 0, displayLine - current);
}

std::string ScintillaEol(HWND scintilla) {
    switch (::SendMessage(scintilla, SCI_GETEOLMODE, 0, 0)) {
        case SC_EOL_CRLF:
            return "\r\n";
        case SC_EOL_CR:
            return "\r";
        default:
            return "\n";
    }
}

int ScintillaCaretLine(HWND scintilla) {
    const auto caret = ::SendMessage(scintilla, SCI_GETCURRENTPOS, 0, 0);
    return static_cast<int>(::SendMessage(scintilla, SCI_LINEFROMPOSITION, static_cast<WPARAM>(caret), 0));
}

std::string ScintillaText(HWND scintilla) {
    return ScintillaText(scintilla, 0, static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETLENGTH, 0, 0)));
}

std::string ScintillaText(HWND scintilla, ptrdiff_t start, ptrdiff_t end) {
    start = std::max<ptrdiff_t>(start, 0);
    end = std::min(end, static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETLENGTH, 0, 0)));
    if (start >= end) {
        return {};
    }
    const auto* bytes = reinterpret_cast<const char*>(::SendMessage(scintilla, SCI_GETRANGEPOINTER, static_cast<WPARAM>(start), end - start));
    if (bytes == nullptr) {
        return {};
    }
    std::string text(bytes, static_cast<size_t>(end - start));
    return IsUtf8(scintilla) ? text : AnsiToUtf8(text);
}

std::string ScintillaSelection(HWND scintilla) {
    return ScintillaText(
        scintilla,
        static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETSELECTIONSTART, 0, 0)),
        static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETSELECTIONEND, 0, 0)));
}

std::string ScintillaLineText(HWND scintilla, int line) {
    return ScintillaText(
        scintilla,
        static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_POSITIONFROMLINE, static_cast<WPARAM>(line), 0)),
        static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETLINEENDPOSITION, static_cast<WPARAM>(line), 0)));
}

std::vector<std::string> ScintillaLines(HWND scintilla) {
    return SplitLines(ScintillaText(scintilla));
}

ptrdiff_t ScintillaLengthOf(HWND scintilla, const std::string& textUtf8) {
    return static_cast<ptrdiff_t>((IsUtf8(scintilla) ? textUtf8 : Utf8ToAnsi(textUtf8)).size());
}

ptrdiff_t ScintillaReplaceRange(HWND scintilla, ptrdiff_t start, ptrdiff_t end, const std::string& textUtf8) {
    const auto bytes = IsUtf8(scintilla) ? textUtf8 : Utf8ToAnsi(textUtf8);
    ::SendMessage(scintilla, SCI_SETTARGETSTART, static_cast<WPARAM>(start), 0);
    ::SendMessage(scintilla, SCI_SETTARGETEND, static_cast<WPARAM>(end), 0);
    ::SendMessage(scintilla, SCI_REPLACETARGET, bytes.size(), reinterpret_cast<LPARAM>(bytes.c_str()));
    return static_cast<ptrdiff_t>(bytes.size());
}

void ScintillaApplyLines(HWND scintilla, const std::vector<std::string>& current, const std::vector<std::string>& updated) {
    const auto edits = DiffLines(current, updated);
    if (edits.empty()) {
        return;
    }
    const auto lineStart = [scintilla](int line) { return static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_POSITIONFROMLINE, static_cast<WPARAM>(line), 0)); };
    const auto lineEnd = [scintilla](int line) { return static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETLINEENDPOSITION, static_cast<WPARAM>(line), 0)); };
    const auto eol = ScintillaEol(scintilla);

    UndoGroup undo(scintilla);
    for (size_t index = edits.size(); index-- > 0;) {
        const auto& edit = edits[index];
        if (edit.kind == LineEdit::Kind::Change) {
            const bool hasCaret = edit.line == ScintillaCaretLine(scintilla);
            const auto column = static_cast<ptrdiff_t>(::SendMessage(scintilla, SCI_GETCURRENTPOS, 0, 0)) - lineStart(edit.line);
            const auto length = ScintillaReplaceRange(scintilla, lineStart(edit.line), lineEnd(edit.line), edit.text);
            if (hasCaret) {
                ::SendMessage(scintilla, SCI_SETEMPTYSELECTION, static_cast<WPARAM>(lineStart(edit.line) + std::min(column, length)), 0);
            }
            continue;
        }
        // Whole lines come and go in one step per block, which is much faster.
        const int step = edit.kind == LineEdit::Kind::Remove ? 1 : 0;
        const int last = edit.line;
        const size_t end = index + 1;
        while (index > 0 && edits[index - 1].kind == edit.kind && edits[index - 1].line == edits[index].line - step) {
            --index;
        }
        const int first = edits[index].line;
        if (edit.kind == LineEdit::Kind::Insert) {
            std::string block;
            for (size_t added = index; added < end; ++added) {
                block += first > 0 ? eol + edits[added].text : edits[added].text + eol;
            }
            const auto position = first > 0 ? lineEnd(first - 1) : 0;
            ScintillaReplaceRange(scintilla, position, position, block);
        } else if (first > 0) {
            ScintillaReplaceRange(scintilla, lineEnd(first - 1), lineEnd(last), "");
        } else {
            ScintillaReplaceRange(scintilla, 0, std::max(lineStart(last + 1), lineEnd(last)), "");
        }
    }
}

}  // namespace nmf::npp
