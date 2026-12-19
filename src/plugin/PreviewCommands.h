#pragma once

#include <windows.h>

namespace nmf::preview {

// Notepad++ menuCmdID.h. The native commands retain the user's search options
// and the normal close/save/cancel flow.
constexpr UINT kClose = 41003;
constexpr UINT kFind = 43001;
constexpr UINT kFindNext = 43002;
constexpr UINT kReplace = 43003;
constexpr UINT kFindPrevious = 43010;

constexpr bool NeedsSource(UINT command) {
    switch (command) {
        case kFind:
        case kFindNext:
        case kReplace:
        case kFindPrevious:
        case 43011:  // incremental search
        case 43014:  // find next/previous using the selection
        case 43015:
        case 43048:  // set and find next/previous
        case 43049:
        case 43054:  // mark
            return true;
        default:
            return false;
    }
}

constexpr UINT Shortcut(UINT key, bool ctrl, bool shift, bool alt) {
    if (alt) return 0;
    if (!ctrl && key == VK_F3) return shift ? kFindPrevious : kFindNext;
    if (!ctrl || shift) return 0;
    switch (key) {
        case 'W': return kClose;
        case 'F': return kFind;
        case 'H': return kReplace;
        default: return 0;
    }
}

}  // namespace nmf::preview
