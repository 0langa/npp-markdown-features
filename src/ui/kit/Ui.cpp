#include "ui/kit/Ui.h"

#include <algorithm>
#include <cmath>

namespace nmf::kit {
namespace {

constexpr float radius = 6.0f;
constexpr float rowPadding = 16.0f;
constexpr float controlHeight = 32.0f;

constexpr TextLook labelLook{13.5f};
constexpr TextLook hintLook{12.0f};
constexpr TextLook fieldLook{13.0f};
constexpr TextLook sectionLook{14.0f, Weight::Semibold};
constexpr TextLook valueLook{13.0f, Weight::Regular, Align::Right};
constexpr TextLook buttonLook{13.0f, Weight::Regular, Align::Center};

// Every widget has a few numbers of its own for the things it animates.
constexpr WidgetId hoverPart = 0x10000000;
constexpr WidgetId statePart = 0x20000000;

Color readableOn(Color background) {
    // On medium colors such as a clear blue, white looks right although black has a little more contrast.
    const double white = contrast(rgb(0xffffff), background);
    return white >= 3.5 || white >= contrast(rgb(0x101010), background) ? rgb(0xffffff) : rgb(0x101010);
}

}  // namespace

UiColors UiColors::from(Color background, Color text, Color accent) {
    UiColors c;
    c.dark = isDark(background);
    c.background = background;
    c.text = ensureContrast(text, background, 7.0);
    c.muted = ensureContrast(mix(c.text, background, 0.38), background, 4.5);
    c.surface = mix(background, c.text, c.dark ? 0.045 : 0.035);
    c.surfaceHover = mix(background, c.text, c.dark ? 0.085 : 0.07);
    c.border = mix(background, c.text, c.dark ? 0.13 : 0.14);
    c.accent = ensureContrast(accent, background, 3.0);
    c.onAccent = readableOn(c.accent);
    c.danger = ensureContrast(rgb(0xe5484d), c.surfaceHover, 4.5);
    return c;
}

// ---- Frame ----------------------------------------------------------------

WidgetId Ui::id(std::string_view key) {
    WidgetId hash = 2166136261u;
    for (const char c : key) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
    }
    return hash == 0 ? 1 : hash;
}

void Ui::begin(Canvas& canvas, Size size, const UiColors& colors, const Input& input, double time) {
    canvas_ = &canvas;
    colors_ = colors;
    input_ = input;
    lastTime_ = time_ == 0.0 ? time : time_;
    time_ = time;
    animating_ = false;
    handCursor_ = false;

    if (input.pressed) {
        keyboardUsed_ = false;
    }
    if (input.key != 0) {
        keyboardUsed_ = true;
    }
    if (input.key == VK_TAB) {
        moveFocus(input.shift ? -1 : 1);
        input_.key = 0;
    }
    widgets_.clear();
    textEditShown_ = false;
    clip_ = column_ = {0, 0, size.w, size.h};
}

bool Ui::end() {
    if (input_.pressed && active_ == 0) {
        focused_ = 0;
    }
    if (input_.released) {
        active_ = 0;
    }
    action_.reset();
    return animating_;
}

void Ui::moveFocus(int direction) {
    const auto current = std::find_if(widgets_.begin(), widgets_.end(), [this](const WidgetInfo& widget) { return widget.id == focused_; });
    const auto count = static_cast<int>(widgets_.size());
    int index = current != widgets_.end() ? static_cast<int>(current - widgets_.begin()) : direction > 0 ? -1 : count;
    // The focus may also be on a choice that is not selected and so not a stop itself.
    const WidgetId group = current != widgets_.end() ? current->group : 0;
    for (int step = 0; step < count; ++step) {
        index = (index + direction + count) % count;
        const WidgetInfo& next = widgets_[static_cast<std::size_t>(index)];
        if (next.tabStop && (group == 0 || next.group != group)) {
            focused_ = next.id;
            if (next.scrolls) {
                bringIntoView(next.area);
            }
            return;
        }
    }
}

void Ui::bringIntoView(const Rect& area) {
    // What counts is where the page is going, because it may still be moving.
    const float top = area.y - scrollStart_;
    const float before = scroll_.target;
    if (top < scroll_.target + 12) {
        scroll_.target = top - rowHeight;
    } else if (top + area.h > scroll_.target + scrollView_.h - 12) {
        scroll_.target = top + area.h - scrollView_.h + rowHeight;
    }
    if (scroll_.target != before) {
        drawAgain();
    }
}

float Ui::animate(WidgetId key, float target, float seconds) {
    const auto [entry, added] = animations_.try_emplace(key, target);
    if (added || entry->second == target) {
        entry->second = target;
        return target;
    }
    BOOL wanted = TRUE;
    ::SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &wanted, 0);
    const auto step = static_cast<float>(std::min(0.05, time_ - lastTime_)) / seconds;
    if (wanted == FALSE || std::fabs(target - entry->second) <= step) {
        entry->second = target;
    } else {
        entry->second += target > entry->second ? step : -step;
        animating_ = true;
    }
    return entry->second;
}

Ui::Interaction Ui::interact(WidgetId key, const Rect& area) {
    Interaction result;
    result.hot = area.contains(input_.mouse) && clip_.contains(input_.mouse) && (active_ == 0 || active_ == key);
    if (result.hot && input_.pressed) {
        active_ = key;
        focused_ = key;
    }
    result.active = active_ == key;
    result.clicked = result.active && input_.released && result.hot;
    if (action_ && action_->id == key) {
        if (scrolling_) {
            bringIntoView(area);
        }
        if (action_->onlyFocus) {
            focused_ = key;
            keyboardUsed_ = true;
            action_.reset();
        } else if (!action_->number && !action_->text) {
            result.clicked = true;
            action_.reset();
        }
    }
    result.focused = focused_ == key;
    if (result.focused && (input_.key == VK_RETURN || input_.key == VK_SPACE)) {
        result.clicked = true;
        input_.key = 0;
        input_.letter = 0;
    }
    if (result.clicked) {
        drawAgain();
    }
    handCursor_ = handCursor_ || result.hot;
    return result;
}

WidgetInfo& Ui::describe(WidgetId key, WidgetRole role, const Rect& area, std::wstring_view name, std::wstring_view help) {
    WidgetInfo info;
    info.id = key;
    info.role = role;
    info.area = area;
    info.name = name;
    info.help = help;
    info.tabStop = role != WidgetRole::Heading && role != WidgetRole::Text && role != WidgetRole::Group;
    info.scrolls = scrolling_;
    info.shown = area.clippedTo(clip_);
    widgets_.push_back(std::move(info));
    return widgets_.back();
}

void Ui::focusRing(const Rect& area, float cornerRadius, bool focused) {
    if (focused && keyboardUsed_) {
        canvas_->outline(area.inset(-3), cornerRadius + 3, colors_.accent, 2);
    }
}

// ---- Layout ---------------------------------------------------------------

Rect Ui::take(float height, float after) {
    const Rect area{column_.x, column_.y, column_.w, height};
    column_.y += height + after;
    return area;
}

void Ui::beginScroll(const Rect& viewport, float padding) {
    scrollView_ = viewport;
    scrollPadding_ = padding;
    scrolling_ = true;
    const float limit = std::max(0.0f, scroll_.content - viewport.h);
    if (viewport.contains(input_.mouse) && input_.wheel != 0) {
        scroll_.target -= input_.wheel * 96.0f;
    }
    scroll_.target = std::clamp(scroll_.target, 0.0f, limit);
    const float distance = scroll_.target - scroll_.offset;
    if (std::fabs(distance) < 0.5f) {
        scroll_.offset = scroll_.target;
    } else {
        const auto part = static_cast<float>(1.0 - std::exp(-(time_ - lastTime_) * 22.0));
        scroll_.offset += distance * std::clamp(part, 0.12f, 1.0f);
        animating_ = true;
    }
    canvas_->pushClip(viewport);
    clip_ = viewport;
    scrollStart_ = viewport.y - canvas_->snap(scroll_.offset);
    column_ = {viewport.x + padding, scrollStart_ + padding, viewport.w - 2 * padding, 0};
}

void Ui::endScroll() {
    const float content = column_.y - gap + scrollPadding_ - scrollStart_;
    if (content != scroll_.content) {
        scroll_.content = content;
        drawAgain();
    }
    const Rect& view = scrollView_;
    // These keys scroll unless a widget has used them.
    const float before = scroll_.target;
    switch (textEdit_ ? 0 : input_.key) {
        case VK_UP:
            scroll_.target -= rowHeight + gap;
            break;
        case VK_DOWN:
            scroll_.target += rowHeight + gap;
            break;
        case VK_PRIOR:
            scroll_.target -= view.h * 0.85f;
            break;
        case VK_NEXT:
            scroll_.target += view.h * 0.85f;
            break;
        case VK_HOME:
            scroll_.target = 0;
            break;
        case VK_END:
            scroll_.target = content - view.h;
            break;
        default:
            break;
    }
    if (scroll_.target != before) {
        drawAgain();
    }
    if (content > view.h + 1) {
        const float length = std::max(36.0f, view.h * view.h / content);
        const float travel = view.h - length - 8;
        const float range = content - view.h;
        const WidgetId bar = id("scrollbar");
        const Interaction state = interact(bar, view.rightPart(14));
        if (state.active && input_.down) {
            const float at = (input_.mouse.y - view.y - 4 - length / 2) / travel;
            scroll_.target = scroll_.offset = std::clamp(at, 0.0f, 1.0f) * range;
            drawAgain();
        }
        const float hover = animate(bar, state.hot || state.active ? 1.0f : 0.0f);
        const float width = 3.0f + 3.0f * hover;
        canvas_->fillRounded({view.right() - 4 - width, view.y + 4 + travel * scroll_.offset / range, width, length}, width / 2, colors_.text, 0.22f + 0.2f * hover);
    }
    canvas_->popClip();
    clip_ = {0, 0, view.right(), 1.0e6f};
    scrolling_ = false;
}

// ---- Rows -----------------------------------------------------------------

void Ui::section(std::wstring_view text) {
    if (column_.y > scrollStart_ + scrollPadding_) {
        column_.y += 14;
    }
    const Rect area = take(26);
    canvas_->text(text, area, sectionLook, colors_.text);
    describe(id("section") + static_cast<WidgetId>(widgets_.size()), WidgetRole::Heading, area, text);
}

void Ui::caption(const Rect& area, std::wstring_view title, std::wstring_view detail) {
    const float top = area.center().y - 18;
    canvas_->text(title, {area.x, top, area.w, 18}, hintLook, colors_.text);
    canvas_->text(canvas_->keepEnd(detail, hintLook, area.w), {area.x, top + 18, area.w, 18}, hintLook, colors_.muted);
    describe(id("caption") + static_cast<WidgetId>(widgets_.size()), WidgetRole::Text, area, std::wstring(title) + L", " + std::wstring(detail));
}

Rect Ui::row(std::string_view key, std::wstring_view label, std::wstring_view hint, float controlWidth, bool warning) {
    const Rect area = take(rowHeight);
    const bool under = area.contains(input_.mouse) && clip_.contains(input_.mouse);
    const float hover = animate(id(key) + hoverPart, under ? 1.0f : 0.0f);
    canvas_->fillRounded(area, radius, mix(colors_.surface, colors_.surfaceHover, hover * 0.5));
    canvas_->outline(area, radius, colors_.border, 1.0f, 0.6f);
    const Rect inside = area.inset(rowPadding, 0);
    const Rect text = inside.leftPart(inside.w - controlWidth - rowPadding);
    canvas_->text(label, {text.x, text.y + 9, text.w, 20}, labelLook, colors_.text);
    canvas_->text(hint, {text.x, text.y + 28, text.w, 18}, hintLook, warning ? colors_.danger : colors_.muted);
    return inside.rightPart(controlWidth).centered(controlWidth, controlHeight);
}

bool Ui::toggleRow(std::string_view key, std::wstring_view label, std::wstring_view hint, bool& value) {
    const WidgetId widget = id(key);
    const Rect control = row(key, label, hint, 40);
    const Rect area{column_.x, control.center().y - rowHeight / 2, column_.w, rowHeight};
    const Interaction state = interact(widget, area);
    if (state.clicked) {
        value = !value;
    }
    describe(widget, WidgetRole::Toggle, area, label, hint).on = value;

    const float position = animate(widget + statePart, value ? 1.0f : 0.0f, 0.14f);
    const Rect track = control.centered(40, 20);
    canvas_->fillRounded(track, 10, mix(mix(colors_.background, colors_.text, 0.1), colors_.accent, position));
    if (position < 1) {
        canvas_->outline(track, 10, colors_.muted, 1.2f, 1 - position);
    }
    canvas_->fillCircle({track.x + 10 + position * 20, track.center().y}, 6, mix(colors_.muted, colors_.onAccent, position));
    focusRing(area.inset(3), radius, state.focused);
    return state.clicked;
}

bool Ui::choiceRow(std::string_view key, std::wstring_view label, std::wstring_view hint, const std::vector<std::wstring_view>& texts, int& selected) {
    float width = 4;
    std::vector<float> widths;
    for (const auto text : texts) {
        widths.push_back(canvas_->measure(text, buttonLook) + 24);
        width += widths.back();
    }
    const Rect frame = row(key, label, hint, width);
    canvas_->fillRounded(frame, radius, mix(colors_.background, colors_.text, colors_.dark ? 0.02 : 0.05));
    canvas_->outline(frame, radius, colors_.border);

    const WidgetId group = id(key);
    const auto partId = [group](int index) { return group + 1 + static_cast<WidgetId>(index); };
    describe(group, WidgetRole::Group, frame, label, hint);
    const auto count = static_cast<int>(texts.size());
    const int before = selected;
    const std::size_t first = widgets_.size();
    std::vector<Interaction> states;
    float x = frame.x + 2;
    for (int i = 0; i < count; ++i) {
        const auto index = static_cast<std::size_t>(i);
        const Rect part{x, frame.y + 2, widths[index], frame.h - 4};
        x += part.w;
        states.push_back(interact(partId(i), part));
        describe(partId(i), WidgetRole::Choice, part, texts[index]).group = group;
        if (states.back().clicked) {
            selected = i;
        }
    }
    // As in every group of choices, the arrows select. Tab goes on to the next row.
    const bool forward = input_.key == VK_RIGHT || input_.key == VK_DOWN;
    if ((forward || input_.key == VK_LEFT || input_.key == VK_UP) && focused_ >= partId(0) && focused_ < partId(count)) {
        const auto current = static_cast<int>(focused_ - partId(0));
        selected = (current + (forward ? 1 : count - 1)) % count;
        focused_ = partId(selected);
        input_.key = 0;
        drawAgain();
    }
    for (int i = 0; i < count; ++i) {
        const auto index = static_cast<std::size_t>(i);
        WidgetInfo& info = widgets_[first + index];
        info.on = info.tabStop = i == selected;
        const float hover = animate(info.id, states[index].hot ? 1.0f : 0.0f);
        if (info.on) {
            canvas_->fillRounded(info.area, radius - 2, colors_.accent);
        } else if (hover > 0) {
            canvas_->fillRounded(info.area, radius - 2, colors_.surfaceHover, hover);
        }
        canvas_->text(texts[index], info.area, {12.5f, Weight::Regular, Align::Center}, info.on ? colors_.onAccent : colors_.text);
        focusRing(info.area, radius, focused_ == info.id);
    }
    return selected != before;
}

bool Ui::sliderRow(std::string_view key, std::wstring_view label, std::wstring_view hint, const std::vector<int>& stops, int normal, std::wstring_view unit, int& value) {
    constexpr float trackWidth = 200;
    constexpr float valueWidth = 56;
    const WidgetId widget = id(key);
    const Rect control = row(key, label, hint, trackWidth + valueWidth);
    const Rect track{control.x, control.center().y - 2, trackWidth, 4};
    const Interaction state = interact(widget, {track.x - 10, control.y, track.w + 20, control.h});

    const int before = value;
    const auto last = static_cast<float>(stops.size() - 1);
    if (state.active && input_.down) {
        const float part = std::clamp((input_.mouse.x - track.x) / track.w, 0.0f, 1.0f);
        value = stops[static_cast<std::size_t>(std::lround(part * last))];
    }
    if (state.focused && (input_.key == VK_RIGHT || input_.key == VK_UP)) {
        const auto next = std::upper_bound(stops.begin(), stops.end(), value);
        value = next == stops.end() ? stops.back() : *next;
        input_.key = 0;
    } else if (state.focused && (input_.key == VK_LEFT || input_.key == VK_DOWN)) {
        const auto next = std::lower_bound(stops.begin(), stops.end(), value);
        value = next == stops.begin() ? stops.front() : *std::prev(next);
        input_.key = 0;
    } else if (state.focused && (input_.key == VK_HOME || input_.key == VK_END)) {
        value = input_.key == VK_HOME ? stops.front() : stops.back();
        input_.key = 0;
    }
    if (action_ && action_->id == widget && action_->number) {
        const double wanted = *action_->number;
        value = *std::min_element(stops.begin(), stops.end(), [wanted](int a, int b) { return std::fabs(a - wanted) < std::fabs(b - wanted); });
        // A small step must not end where it began, or screen readers could never leave that place.
        if (wanted > before && value <= before && before < stops.back()) {
            value = *std::upper_bound(stops.begin(), stops.end(), before);
        } else if (wanted < before && value >= before && before > stops.front()) {
            value = *std::prev(std::lower_bound(stops.begin(), stops.end(), before));
        }
        action_.reset();
    }
    if (value != before) {
        drawAgain();
    }

    const std::wstring shown = std::to_wstring(value) + std::wstring(unit);
    auto& info = describe(widget, WidgetRole::Slider, {track.x - 10, control.y, control.w + 10, control.h}, label, hint);
    info.value = shown;
    info.number = value;
    info.minimum = stops.front();
    info.maximum = stops.back();

    // The value may lie between two stops when it was set elsewhere.
    const auto place = [&](int number) {
        const auto next = std::lower_bound(stops.begin(), stops.end(), number);
        if (next == stops.begin() || next == stops.end()) {
            return next == stops.begin() ? track.x : track.right();
        }
        const auto step = static_cast<float>(next - stops.begin()) - static_cast<float>(*next - number) / static_cast<float>(*next - *std::prev(next));
        return track.x + track.w * step / last;
    };
    const Point knob{place(value), track.center().y};
    canvas_->fillRounded(track, 2, colors_.text, 0.18f);
    canvas_->fill({place(normal) - 1, track.y - 6, 2, 16}, colors_.text, 0.18f);
    canvas_->fillRounded({track.x, track.y, knob.x - track.x, track.h}, 2, colors_.accent);
    const float size = 7.0f + animate(widget, state.hot || state.active ? 1.0f : 0.0f);
    canvas_->fillCircle(knob, size + 1, colors_.background);
    canvas_->fillCircle(knob, size, colors_.accent);
    canvas_->text(shown, control.rightPart(valueWidth), valueLook, colors_.muted);
    focusRing({column_.x + 3, control.center().y - rowHeight / 2 + 3, column_.w - 6, rowHeight - 6}, radius, state.focused);
    return value != before;
}

bool Ui::textRow(std::string_view key, std::wstring_view label, std::wstring_view hint, float width, std::wstring& value) {
    return textField(key, row(key, label, hint, width), label, hint, {}, 0, value);
}

// ---- Text fields ----------------------------------------------------------

void Ui::finishText(const std::wstring& text) {
    if (textEdit_) {
        typed_ = {textEdit_->id, text};
        textEdit_.reset();
    }
}

bool Ui::textField(std::string_view key, const Rect& area, std::wstring_view name, std::wstring_view hint, std::wstring_view placeholder, float reserved, std::wstring& value) {
    const WidgetId widget = id(key);
    const Rect reach = area.leftPart(area.w - reserved);
    const Interaction state = interact(widget, reach);
    bool changed = false;
    if (typed_ && typed_->first == widget) {
        changed = value != typed_->second;
        value = typed_->second;
        typed_.reset();
        drawAgain();
    }
    if (action_ && action_->id == widget && action_->text) {
        changed = value != *action_->text;
        value = *action_->text;
        action_.reset();
        if (textEdit_ && textEdit_->id == widget) {
            textEdit_.reset();  // or it would bring the old text back
        }
        drawAgain();
    }

    const Rect inside = reach.inset(10, 0);
    const bool typing = state.focused && input_.letter >= L' ';
    if (!textEdit_ && (state.clicked || typing || (state.hot && input_.pressed))) {
        textEdit_ = TextEdit{widget, inside, std::wstring(name), value};
        textEditSeen_ = false;
        if (scrolling_) {
            bringIntoView(area);
        }
    }
    const bool editing = textEdit_ && textEdit_->id == widget;
    if (editing) {
        textEdit_->area = inside;
        const bool inView = area.overlaps(clip_);
        textEditSeen_ = textEditSeen_ || inView;
        textEditShown_ = inView || !textEditSeen_;  // a letter opens a field anywhere, and then the page moves there
    }
    canvas_->fillRounded(area, radius, colors_.field());
    canvas_->outline(area, radius, editing ? colors_.accent : state.hot ? colors_.muted : colors_.border, editing ? 1.5f : 1.0f);
    if (!editing) {
        canvas_->text(value.empty() ? std::wstring(placeholder) : canvas_->keepEnd(value, fieldLook, inside.w), inside, fieldLook, value.empty() ? colors_.muted : colors_.text);
    }
    describe(widget, WidgetRole::TextField, reach, name, hint).value = value;
    focusRing(area, radius, state.focused && !editing);
    return changed;
}

// ---- Buttons --------------------------------------------------------------

float Ui::buttonWidth(std::wstring_view text, wchar_t symbol) {
    return canvas_->measure(text, buttonLook) + (symbol != 0 ? 24 : 0) + 28;
}

bool Ui::button(std::string_view key, const Rect& area, std::wstring_view text, wchar_t symbol, bool quiet) {
    const WidgetId widget = id(key);
    const Interaction state = interact(widget, area);
    const float hover = animate(widget, state.hot ? 1.0f : 0.0f);
    canvas_->fillRounded(area, radius, mix(colors_.surface, colors_.surfaceHover, hover), quiet ? hover : 1.0f);
    if (!quiet) {
        canvas_->outline(area, radius, colors_.border);
    }
    const float push = state.active && state.hot ? 0.75f : 1.0f;
    Rect label = area;
    if (symbol != 0) {
        const float left = area.x + (area.w - canvas_->measure(text, buttonLook) - 24) / 2;
        canvas_->icon(symbol, {left, area.y, 16, area.h}, 13, colors_.text, push);
        label = {left + 24, area.y, area.right() - left - 24, area.h};
    }
    canvas_->text(text, label, {buttonLook.size, buttonLook.weight, symbol != 0 ? Align::Left : Align::Center}, colors_.text, push);
    describe(widget, WidgetRole::Button, area, text);
    focusRing(area, radius, state.focused);
    return state.clicked;
}

bool Ui::iconButton(std::string_view key, const Rect& area, wchar_t symbol, std::wstring_view name) {
    const WidgetId widget = id(key);
    const Interaction state = interact(widget, area);
    const float hover = animate(widget, state.hot ? 1.0f : 0.0f);
    canvas_->fillRounded(area, radius - 2, colors_.surfaceHover, hover);
    canvas_->icon(symbol, area, 10, colors_.muted);
    describe(widget, WidgetRole::Button, area, name);
    focusRing(area.inset(3), radius - 2, state.focused);
    return state.clicked;
}

}  // namespace nmf::kit
