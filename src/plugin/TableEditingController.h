#pragma once

#include "core/TableEditing.h"

#include <optional>
#include <string>
#include <vector>
#include <windows.h>

namespace nmf {

// Scintilla glue for core/TableEditing: Tab-to-next-cell navigation and the
// table commands. All edits are single undo actions; callers gate to
// Markdown documents.
class TableEditingController {
public:
    void SetSmartTabEnabled(bool enabled);
    bool SmartTabEnabled() const;

    // Tab / Shift+Tab cell navigation, invoked from the Scintilla window
    // subclass before Scintilla sees the key. Returns true when the caret was
    // inside a pipe table and the key was consumed.
    bool NavigateCell(HWND scintilla, bool forward);

    // These return false when the caret is not in a table.
    bool FormatTableAtCaret(HWND scintilla);
    bool InsertColumn(HWND scintilla);
    bool DeleteColumn(HWND scintilla);
    bool CycleColumnAlignment(HWND scintilla);

private:
    struct TableContext {
        int firstLine{0};
        int lastLine{0};
        bool hasDelimiter{false};
        std::vector<std::string> lines;
        MarkdownTable table;
        size_t cellIndex{0};
        int bodyRowIndex{-1};  // -1 = header (or delimiter) line
    };

    std::optional<TableContext> LoadContext(HWND scintilla);
    void ReplaceBlock(HWND scintilla, const TableContext& context, const std::vector<std::string>& formatted);
    void SelectCell(HWND scintilla, int firstLine, const std::vector<std::string>& formatted, int bodyRowIndex, size_t cellIndex);

    bool smartTabEnabled_{true};
};

}  // namespace nmf
