#pragma once

#include "ui/kit/Ui.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <windows.h>

namespace nmf::kit {

// Tells screen readers and other assistive software what the drawn window
// shows, through UI Automation.
class Accessibility {
public:
    // `perform` presses a widget or sets its value.
    Accessibility(HWND window, std::function<void(const Ui::Action&)> perform);
    ~Accessibility();
    Accessibility(const Accessibility&) = delete;
    Accessibility& operator=(const Accessibility&) = delete;

    // The answer to WM_GETOBJECT.
    LRESULT answer(WPARAM wParam, LPARAM lParam);
    // Takes over what the last frame showed and reports the differences.
    void update(const std::vector<WidgetInfo>& widgets, WidgetId focused, float scale);

    // Gives a real control, which has no label of its own, a name.
    static void setName(HWND control, const std::wstring& name);

    struct State;

private:
    std::shared_ptr<State> state_;
};

}  // namespace nmf::kit
