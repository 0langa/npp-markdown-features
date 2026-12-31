#pragma once

#include "ui/kit/Canvas.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nmf::kit {

using WidgetId = std::uint32_t;

struct UiColors {
    Color background;
    Color surface;
    Color surfaceHover;
    Color border;
    Color text;
    Color muted;
    Color accent;
    Color onAccent;
    Color danger;
    bool dark{};

    // Derives everything from three colors and keeps text readable.
    static UiColors from(Color background, Color text, Color accent);
    // The background of text fields.
    Color field() const {
        return mix(background, text, dark ? 0.02 : 0.0);
    }
};

// What a widget is, for screen readers and for tests.
enum class WidgetRole { Button, Toggle, Group, Choice, Slider, TextField, Heading, Text };

struct WidgetInfo {
    WidgetId id{};
    WidgetRole role{};
    WidgetId group{};  // of a choice
    Rect area;         // in the window, after scrolling
    Rect shown;        // the part of it that is in view
    std::wstring name;
    std::wstring value;
    std::wstring help;
    bool on{};
    bool tabStop{};
    bool scrolls{};  // moves with the page
    double number{};
    double minimum{};
    double maximum{};

    bool visible() const {
        return shown.w > 0 && shown.h > 0;
    }
};

// A small immediate-mode toolkit: every frame, the window describes what it
// shows and gets the answers right away. It draws through `Canvas`, supports
// keyboard and mouse, and keeps a list of its widgets for screen readers.
class Ui {
public:
    struct Input {
        Point mouse{-1, -1};
        bool pressed{};
        bool released{};
        bool down{};
        float wheel{};
        int key{};  // virtual key code
        wchar_t letter{};
        bool shift{};
    };
    // An action from a screen reader or a test, carried out in the next frame.
    // Without a number or a text it presses the widget.
    struct Action {
        WidgetId id{};
        std::optional<double> number{};
        std::optional<std::wstring> text{};
        bool onlyFocus{};  // goes there without pressing it
    };
    struct TextEdit {
        WidgetId id{};
        Rect area;
        std::wstring name;
        std::wstring text;
    };

    static constexpr float rowHeight = 56.0f;
    static constexpr float gap = 4.0f;

    // ---- Frame
    void begin(Canvas& canvas, Size size, const UiColors& colors, const Input& input, double time);
    // True when something is still moving and another frame should follow soon.
    bool end();
    void perform(Action action) {
        action_ = std::move(action);
    }

    Canvas& canvas() {
        return *canvas_;
    }
    const UiColors& colors() const {
        return colors_;
    }
    const std::vector<WidgetInfo>& widgets() const {
        return widgets_;
    }
    WidgetId focused() const {
        return focused_;
    }
    // For a widget that is about to disappear: hands on the focus if it has it.
    void passFocus(std::string_view from, std::string_view to) {
        if (focused_ == id(from)) {
            focused_ = id(to);
        }
    }
    bool wantsHandCursor() const {
        return handCursor_;
    }

    // ---- Text fields are edited by a real edit control, which the window places where the ui asks for it.
    const std::optional<TextEdit>& textEdit() const {
        return textEdit_;
    }
    // False when the page was scrolled until the field left the window.
    bool textEditShown() const {
        return textEditShown_;
    }
    void finishText(const std::wstring& text);
    void cancelText() {
        textEdit_.reset();
    }

    // ---- Layout: a column that grows downwards
    Rect take(float height, float after = gap);
    void beginScroll(const Rect& viewport, float padding);
    void endScroll();
    // The height of everything on the page, once it has been drawn.
    float contentHeight() const {
        return scroll_.content;
    }

    // ---- Widgets. Those with a value return true when the user changed it.
    void section(std::wstring_view text);
    // Two lines of text, for which the second one keeps its end when it is too long.
    void caption(const Rect& area, std::wstring_view title, std::wstring_view detail);
    // A row with a title and an explanation on the left. Returns the place for the control on the right.
    Rect row(std::string_view key, std::wstring_view label, std::wstring_view hint, float controlWidth, bool warning = false);
    bool toggleRow(std::string_view key, std::wstring_view label, std::wstring_view hint, bool& value);
    // One of a few choices, side by side.
    bool choiceRow(std::string_view key, std::wstring_view label, std::wstring_view hint, const std::vector<std::wstring_view>& texts, int& selected);
    // Only stops at the given values. `normal` is marked.
    bool sliderRow(std::string_view key, std::wstring_view label, std::wstring_view hint, const std::vector<int>& stops, int normal, std::wstring_view unit, int& value);
    bool textRow(std::string_view key, std::wstring_view label, std::wstring_view hint, float width, std::wstring& value);

    // `reserved` is kept free at the right end, for a button inside the field.
    bool textField(std::string_view key, const Rect& area, std::wstring_view name, std::wstring_view hint, std::wstring_view placeholder, float reserved, std::wstring& value);
    bool button(std::string_view key, const Rect& area, std::wstring_view text, wchar_t symbol = 0, bool quiet = false);
    bool iconButton(std::string_view key, const Rect& area, wchar_t symbol, std::wstring_view name);
    float buttonWidth(std::wstring_view text, wchar_t symbol = 0);

    static WidgetId id(std::string_view key);

private:
    struct Interaction {
        bool hot{};
        bool active{};
        bool clicked{};
        bool focused{};
    };
    struct Scroll {
        float offset{};
        float target{};
        float content{};
    };

    // Something changed after parts of this frame were drawn, so another one has to follow.
    void drawAgain() {
        animating_ = true;
    }
    Interaction interact(WidgetId id, const Rect& area);
    WidgetInfo& describe(WidgetId id, WidgetRole role, const Rect& area, std::wstring_view name, std::wstring_view help = {});
    float animate(WidgetId id, float target, float seconds = 0.12f);
    void focusRing(const Rect& area, float radius, bool focused);
    void moveFocus(int direction);
    // Scrolls the page so far that `area`, where it was last drawn, can be seen.
    void bringIntoView(const Rect& area);

    Canvas* canvas_{};
    UiColors colors_{};
    Input input_{};
    double time_{};
    double lastTime_{};
    bool animating_{};
    bool handCursor_{};
    bool keyboardUsed_{};

    std::vector<WidgetInfo> widgets_;
    WidgetId active_{};
    WidgetId focused_{};
    std::optional<Action> action_;
    std::unordered_map<WidgetId, float> animations_;

    Rect column_{};
    Rect clip_{};
    Scroll scroll_{};
    Rect scrollView_{};
    float scrollStart_{};
    float scrollPadding_{};
    bool scrolling_{};

    std::optional<TextEdit> textEdit_;
    bool textEditShown_{};
    bool textEditSeen_{};
    std::optional<std::pair<WidgetId, std::wstring>> typed_;
};

}  // namespace nmf::kit
