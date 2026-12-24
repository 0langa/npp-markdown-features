#include "core/ListEditing.h"

#include "core/MarkdownDocument.h"

#include <algorithm>
#include <cctype>
#include <cmark-gfm.h>

namespace nmf {
namespace {

bool IsBlankOrSpaces(const std::string& value, size_t from = 0) {
    return std::all_of(value.begin() + static_cast<ptrdiff_t>(std::min(from, value.size())), value.end(), [](unsigned char ch) { return std::isspace(ch) != 0; });
}

size_t IndentLength(const std::string& line) {
    size_t index = 0;
    while (index < line.size() && (line[index] == ' ' || line[index] == '\t')) {
        ++index;
    }
    return index;
}

// "* * *" and "- - -" are horizontal rules, not list items.
bool IsThematicBreak(const std::string& line) {
    char marker = 0;
    int count = 0;
    for (const char ch : line) {
        if (ch == ' ' || ch == '\t') {
            continue;
        }
        if ((ch != '*' && ch != '-' && ch != '_') || (marker != 0 && ch != marker)) {
            return false;
        }
        marker = ch;
        ++count;
    }
    return count >= 3;
}

// Parses an optional task box at `index`; returns length consumed (0 if none).
size_t ParseTaskBox(const std::string& line, size_t index, bool& checked) {
    if (index + 2 >= line.size() || line[index] != '[' || line[index + 2] != ']') {
        return 0;
    }
    const char mark = line[index + 1];
    if (mark != ' ' && mark != 'x' && mark != 'X') {
        return 0;
    }
    // Must be followed by a space or end of line to be a task box.
    if (index + 3 < line.size() && line[index + 3] != ' ' && line[index + 3] != '\t') {
        return 0;
    }
    checked = mark != ' ';
    return 3;
}

}  // namespace

std::optional<ListItemInfo> ParseListItem(const std::string& line) {
    if (IsThematicBreak(line)) {
        return std::nullopt;
    }
    ListItemInfo info;
    const size_t indentLength = IndentLength(line);
    info.indent = line.substr(0, indentLength);
    size_t index = indentLength;
    if (index >= line.size()) {
        return std::nullopt;
    }

    if (line[index] == '>') {
        info.isQuote = true;
        size_t prefixEnd = index;
        while (prefixEnd < line.size() && (line[prefixEnd] == '>' || line[prefixEnd] == ' ')) {
            ++prefixEnd;
        }
        // Keep the exact quote prefix (supports nesting like "> > ").
        size_t lastMarker = line.find_last_of('>', prefixEnd - 1);
        size_t contentStart = lastMarker + 1;
        if (contentStart < line.size() && line[contentStart] == ' ') {
            ++contentStart;
        }
        info.quotePrefix = line.substr(indentLength, contentStart - indentLength);
        info.content = line.substr(contentStart);
        return info;
    }

    const char first = line[index];
    if (first == '-' || first == '*' || first == '+') {
        if (index + 1 < line.size() && line[index + 1] != ' ' && line[index + 1] != '\t') {
            return std::nullopt;
        }
        info.bulletChar = first;
        ++index;
    } else if (std::isdigit(static_cast<unsigned char>(first)) != 0) {
        size_t digitEnd = index;
        while (digitEnd < line.size() && std::isdigit(static_cast<unsigned char>(line[digitEnd])) != 0) {
            ++digitEnd;
        }
        if (digitEnd - index > 9 || digitEnd >= line.size() || (line[digitEnd] != '.' && line[digitEnd] != ')')) {
            return std::nullopt;
        }
        if (digitEnd + 1 < line.size() && line[digitEnd + 1] != ' ' && line[digitEnd + 1] != '\t') {
            return std::nullopt;
        }
        info.isOrdered = true;
        info.orderedNumber = std::stoi(line.substr(index, digitEnd - index));
        info.orderedWidth = static_cast<int>(digitEnd - index);
        info.orderedDelimiter = line[digitEnd];
        index = digitEnd + 1;
    } else {
        return std::nullopt;
    }

    // Skip the single run of spaces after the marker.
    while (index < line.size() && (line[index] == ' ' || line[index] == '\t')) {
        ++index;
    }
    bool checked = false;
    const size_t taskLength = ParseTaskBox(line, index, checked);
    if (taskLength > 0) {
        info.isTask = true;
        info.taskChecked = checked;
        index += taskLength;
        while (index < line.size() && (line[index] == ' ' || line[index] == '\t')) {
            ++index;
        }
    }
    info.content = line.substr(index);
    return info;
}

std::optional<ContinuationResult> ContinuationForLine(const std::string& previousLine) {
    const auto item = ParseListItem(previousLine);
    if (!item) {
        return std::nullopt;
    }

    if (item->isQuote) {
        if (IsBlankOrSpaces(item->content)) {
            return ContinuationResult{{}, true};
        }
        return ContinuationResult{item->indent + item->quotePrefix, false};
    }

    if (IsBlankOrSpaces(item->content)) {
        return ContinuationResult{{}, true};
    }

    std::string prefix = item->indent;
    if (item->isOrdered) {
        std::string number = std::to_string(item->orderedNumber + 1);
        // Preserve zero-padded widths like "01." -> "02.".
        while (static_cast<int>(number.size()) < item->orderedWidth) {
            number.insert(number.begin(), '0');
        }
        prefix += number;
        prefix.push_back(item->orderedDelimiter);
    } else {
        prefix.push_back(item->bulletChar);
    }
    prefix.push_back(' ');
    if (item->isTask) {
        prefix += "[ ] ";
    }
    return ContinuationResult{prefix, false};
}

std::string ToggleTaskCheckbox(const std::string& line) {
    const auto item = ParseListItem(line);
    if (item && !item->isQuote && item->isTask) {
        // Flip the existing box in place.
        const auto boxPos = line.find(item->taskChecked ? "[x]" : "[ ]");
        const auto boxPosUpper = line.find("[X]");
        auto position = boxPos;
        if (item->taskChecked && boxPosUpper != std::string::npos && (boxPos == std::string::npos || boxPosUpper < boxPos)) {
            position = boxPosUpper;
        }
        if (position == std::string::npos) {
            return line;
        }
        std::string toggled = line;
        toggled[position + 1] = item->taskChecked ? ' ' : 'x';
        return toggled;
    }
    if (item && !item->isQuote) {
        // Plain list item: insert an unchecked box after the marker.
        const size_t contentPos = line.size() - item->content.size();
        const bool spaced = contentPos > 0 && (line[contentPos - 1] == ' ' || line[contentPos - 1] == '\t');
        return line.substr(0, contentPos) + (spaced ? "[ ] " : " [ ] ") + item->content;
    }
    if (IsBlankOrSpaces(line)) {
        return line + "- [ ] ";
    }
    // Plain text line: convert to an unchecked task item, keeping indentation.
    const size_t indentLength = IndentLength(line);
    return line.substr(0, indentLength) + "- [ ] " + line.substr(indentLength);
}

namespace {

struct OrderedItem {
    int firstLine{0};
    int lastLine{0};
    size_t column{0};  // where the number starts
    size_t digits{0};
    int number{0};
};

std::vector<OrderedItem> OrderedItems(cmark_node* list, const std::vector<std::string>& lines) {
    std::vector<OrderedItem> items;
    for (cmark_node* node = cmark_node_first_child(list); node != nullptr; node = cmark_node_next(node)) {
        OrderedItem item;
        item.firstLine = cmark_node_get_start_line(node) - 1;
        item.lastLine = std::min(cmark_node_get_end_line(node), static_cast<int>(lines.size())) - 1;
        item.column = static_cast<size_t>(std::max(cmark_node_get_start_column(node) - 1, 0));
        const auto& line = lines[static_cast<size_t>(item.firstLine)];
        while (item.column + item.digits < line.size() && std::isdigit(static_cast<unsigned char>(line[item.column + item.digits])) != 0) {
            ++item.digits;
        }
        if (item.digits == 0 || item.digits > 9) {
            return {};
        }
        item.number = std::stoi(line.substr(item.column, item.digits));
        items.push_back(item);
    }
    return items;
}

// Screen column of a character, with tab stops every four columns.
size_t ColumnOf(const std::string& line, size_t index) {
    size_t column = 0;
    for (size_t position = 0; position < index; ++position) {
        column += line[position] == '\t' ? 4 - column % 4 : 1;
    }
    return column;
}

// Moves an item's content after its number changed width. Lazily wrapped text
// that is not indented under the item stays where it is. Content indented with
// tabs only has to move when the tabs no longer reach far enough.
void ShiftContent(std::vector<std::string>& lines, const OrderedItem& item, size_t newDigits) {
    struct Indent {
        std::string& line;
        size_t end;
        size_t width;
    };
    std::vector<Indent> indents;
    bool tabsSuffice = true;
    const std::string prefix = lines[static_cast<size_t>(item.firstLine)].substr(0, item.column);
    for (int index = item.firstLine + 1; index <= item.lastLine; ++index) {
        auto& line = lines[static_cast<size_t>(index)];
        const auto leading = line.substr(0, std::min(item.column, line.size()));
        if (leading != prefix && leading.find_first_not_of(' ') != std::string::npos) {
            continue;
        }
        const auto end = line.find_first_not_of(" \t", item.column);
        if (end == std::string::npos) {
            continue;
        }
        const size_t width = ColumnOf(line, end) - ColumnOf(line, item.column);
        if (width < item.digits + 2) {
            continue;
        }
        indents.push_back({line, end, width});
        tabsSuffice = tabsSuffice && line.find('\t', item.column) < end && width >= newDigits + 2;
    }
    if (tabsSuffice) {
        return;
    }
    for (const auto& indent : indents) {
        indent.line.replace(item.column, indent.end - item.column, indent.width + newDigits - item.digits, ' ');
    }
}

// True for lists that repeat one number, not counting the item being typed.
bool RepeatsOneNumber(const std::vector<OrderedItem>& items, int editedLine) {
    std::vector<int> numbers;
    for (const auto& item : items) {
        if (item.firstLine != editedLine) {
            numbers.push_back(item.number);
        }
    }
    return numbers.size() >= 2 && numbers[0] == numbers[1];
}

void RenumberList(cmark_node* list, std::vector<std::string>& lines, const std::vector<std::string>& original, bool keepRepeated, int editedLine) {
    const auto items = OrderedItems(list, original);
    if (items.size() < 2) {
        return;
    }
    const bool constant = keepRepeated && RepeatsOneNumber(items, editedLine);
    for (size_t index = 1; index < items.size(); ++index) {
        const auto& item = items[index];
        auto number = std::to_string(items[0].number + (constant ? 0 : static_cast<int>(index)));
        if (number.size() < items[0].digits) {
            number.insert(0, items[0].digits - number.size(), '0');
        }
        auto& line = lines[static_cast<size_t>(item.firstLine)];
        if (line.compare(item.column, item.digits, number) == 0 && number.size() == item.digits) {
            continue;
        }
        line.replace(item.column, item.digits, number);
        if (number.size() != item.digits) {
            ShiftContent(lines, item, number.size());
        }
    }
}

// The outermost list whose lines include `line`.
cmark_node* ListAround(cmark_node* parent, int line) {
    for (cmark_node* node = cmark_node_first_child(parent); node != nullptr; node = cmark_node_next(node)) {
        if (line < cmark_node_get_start_line(node) - 1 || line > cmark_node_get_end_line(node) - 1) {
            continue;
        }
        return cmark_node_get_type(node) == CMARK_NODE_LIST ? node : ListAround(node, line);
    }
    return nullptr;
}

}  // namespace

std::vector<std::string> RenumberListAt(const std::vector<std::string>& documentLines, int line, RepeatedNumbers repeated) {
    const MarkdownDocument document(documentLines);
    auto lines = documentLines;
    cmark_node* outermost = ListAround(document.Root(), line);
    if (outermost == nullptr) {
        return lines;
    }
    // Inner lists first: positions come from the original text, and an outer
    // item only ever shifts what is already finished inside it.
    cmark_iter* iter = cmark_iter_new(outermost);
    cmark_event_type event;
    while ((event = cmark_iter_next(iter)) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iter);
        if (event == CMARK_EVENT_EXIT && cmark_node_get_type(node) == CMARK_NODE_LIST && cmark_node_get_list_type(node) == CMARK_ORDERED_LIST) {
            RenumberList(node, lines, documentLines, repeated == RepeatedNumbers::Keep, line);
        }
    }
    cmark_iter_free(iter);
    return lines;
}

}  // namespace nmf
