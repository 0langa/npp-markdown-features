#pragma once

#include <windows.h>

namespace nmf::preview {

// Notepad++ menuCmdID.h.
constexpr UINT kCut = 42001;
constexpr UINT kPaste = 42005;

// Commands that select text or jump to a line in the editor. The source is
// revealed first so the user sees the result.
constexpr bool NeedsSource(UINT command) {
    switch (command) {
        case 43001:  // find
        case 43002:  // find next
        case 43003:  // replace
        case 43004:  // go to line
        case 43006:  // next/previous bookmark
        case 43007:
        case 43009:  // go to matching brace
        case 43010:  // find previous
        case 43011:  // incremental search
        case 43014:  // find next/previous using the selection
        case 43015:
        case 43046:  // next/previous search result
        case 43047:
        case 43048:  // set and find next/previous
        case 43049:
        case 43052:  // find characters in range
        case 43053:  // select between braces
        case 43054:  // mark
        case 43067:  // next/previous change
        case 43068:
            return true;
        default:
            return command >= 43033 && command <= 43044;  // next/previous styled text
    }
}

// Commands that change the document at the caret or selection. The Edit menu
// is one id range; everything in it edits text except the ids listed here.
constexpr bool EditsSource(UINT command) {
    if (command == 43018 || command == 43020 || command == 43021 || command == 43051) {
        return true;  // cut, paste and delete bookmarked lines
    }
    if (command <= 42000 || command >= 43000) {
        return false;
    }
    switch (command) {
        case 42002:  // copy
        case 42007:  // select all
        case 42020:  // begin/end select
        case 42026:  // text direction
        case 42027:
        case 42028:  // read-only state
        case 42029:  // copy path, name or folder
        case 42030:
        case 42031:
        case 42033:  // read-only file attribute
        case 42037:  // column mode tip
        case 42048:  // copy binary content
        case 42051:  // character and clipboard history panels
        case 42052:
        case 42073:  // open, reveal or search the selection
        case 42074:
        case 42075:
        case 42076:
        case 42082:  // copy link, names or paths
        case 42087:
        case 42088:
        case 42089:  // begin/end select in column mode
        case 42090:  // multi-select
        case 42091:
        case 42092:
        case 42093:
        case 42094:
        case 42095:
        case 42096:
        case 42097:
        case 42098:
        case 42099:
        case 42102:  // read-only state of all documents
        case 42103:
            return false;
        default:
            return true;
    }
}

// Whether a key pressed in the focused preview belongs to the page: scrolling,
// selecting and copying text, following links, zoom and printing. All other
// Ctrl, Alt and function keys are for Notepad++.
constexpr bool BelongsToPage(UINT key, bool ctrl, bool shift, bool alt) {
    if (alt) {
        return false;
    }
    if (!ctrl) {
        return key < VK_F1 || key > VK_F24;
    }
    switch (key) {
        case VK_CONTROL:
        case VK_SHIFT:
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
        case VK_HOME:
        case VK_END:
        case VK_INSERT:
            return true;
        case 'A':
        case 'C':
        case 'P':
        case '0':
        case VK_NUMPAD0:
        case VK_ADD:
        case VK_SUBTRACT:
        case VK_OEM_PLUS:
        case VK_OEM_MINUS:
            return !shift || key == VK_OEM_PLUS;
        default:
            return false;
    }
}

}  // namespace nmf::preview
