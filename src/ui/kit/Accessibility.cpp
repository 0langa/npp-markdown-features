#include "ui/kit/Accessibility.h"

#include <algorithm>
#include <optional>
#include <utility>

#include <ole2.h>

#include <initguid.h>  // PROPID_ACC_NAME is not in any library

#include <oleacc.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <wrl/implements.h>

namespace nmf::kit {

using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Make;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

// What the window shows, shared with the objects handed out to screen readers.
// They may outlive the window.
struct Accessibility::State {
    HWND window{};
    std::function<void(const Ui::Action&)> perform;
    std::vector<WidgetInfo> widgets;
    WidgetId focused{};
    float scale{1.0f};

    const WidgetInfo* find(WidgetId id) const {
        const auto found = std::find_if(widgets.begin(), widgets.end(), [id](const WidgetInfo& widget) { return widget.id == id; });
        return found == widgets.end() ? nullptr : &*found;
    }
    // The first or last widget of a group, or of the window itself for group 0.
    const WidgetInfo* edge(WidgetId group, bool first) const {
        const auto belongs = [group](const WidgetInfo& widget) { return widget.group == group; };
        if (first) {
            const auto found = std::find_if(widgets.begin(), widgets.end(), belongs);
            return found == widgets.end() ? nullptr : &*found;
        }
        const auto found = std::find_if(widgets.rbegin(), widgets.rend(), belongs);
        return found == widgets.rend() ? nullptr : &*found;
    }
    const WidgetInfo* neighbor(const WidgetInfo& widget, int direction) const {
        const auto count = static_cast<int>(widgets.size());
        for (auto index = static_cast<int>(&widget - widgets.data()) + direction; index >= 0 && index < count; index += direction) {
            const auto& other = widgets[static_cast<std::size_t>(index)];
            if (other.group == widget.group) {
                return &other;
            }
        }
        return nullptr;
    }
};

namespace {

using State = Accessibility::State;

void setText(VARIANT& result, const std::wstring& text) {
    result.vt = VT_BSTR;
    result.bstrVal = ::SysAllocStringLen(text.data(), static_cast<UINT>(text.size()));
}

VARIANT variantOf(bool value) {
    VARIANT result{};
    result.vt = VT_BOOL;
    result.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
    return result;
}

VARIANT variantOf(long value) {
    VARIANT result{};
    result.vt = VT_I4;
    result.lVal = value;
    return result;
}

VARIANT variantOf(double value) {
    VARIANT result{};
    result.vt = VT_R8;
    result.dblVal = value;
    return result;
}

long controlType(WidgetRole role) {
    switch (role) {
        case WidgetRole::Button:
            return UIA_ButtonControlTypeId;
        case WidgetRole::Toggle:
            return UIA_CheckBoxControlTypeId;
        case WidgetRole::Group:
            return UIA_GroupControlTypeId;
        case WidgetRole::Choice:
            return UIA_RadioButtonControlTypeId;
        case WidgetRole::Slider:
            return UIA_SliderControlTypeId;
        case WidgetRole::TextField:
            return UIA_EditControlTypeId;
        case WidgetRole::Heading:
        case WidgetRole::Text:
        default:
            return UIA_TextControlTypeId;
    }
}

// One widget.
class Element : public RuntimeClass<
                    RuntimeClassFlags<ClassicCom>, IRawElementProviderSimple, IRawElementProviderFragment, IInvokeProvider, IToggleProvider,
                    IRangeValueProvider, IValueProvider, ISelectionProvider, ISelectionItemProvider> {
public:
    Element(std::shared_ptr<State> state, WidgetId id) : state_(std::move(state)), id_(id) {}

    // IRawElementProviderSimple
    IFACEMETHODIMP get_ProviderOptions(ProviderOptions* options) override {
        *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    IFACEMETHODIMP GetPatternProvider(PATTERNID pattern, IUnknown** provider) override {
        *provider = nullptr;
        const auto* widget = info();
        if (widget == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        const WidgetRole role = widget->role;
        if (pattern == UIA_InvokePatternId && role == WidgetRole::Button) {
            *provider = static_cast<IInvokeProvider*>(this);
        } else if (pattern == UIA_TogglePatternId && role == WidgetRole::Toggle) {
            *provider = static_cast<IToggleProvider*>(this);
        } else if (pattern == UIA_RangeValuePatternId && role == WidgetRole::Slider) {
            *provider = static_cast<IRangeValueProvider*>(this);
        } else if (pattern == UIA_ValuePatternId && (role == WidgetRole::TextField || role == WidgetRole::Slider)) {
            *provider = static_cast<IValueProvider*>(this);
        } else if (pattern == UIA_SelectionPatternId && role == WidgetRole::Group) {
            *provider = static_cast<ISelectionProvider*>(this);
        } else if (pattern == UIA_SelectionItemPatternId && role == WidgetRole::Choice) {
            *provider = static_cast<ISelectionItemProvider*>(this);
        }
        if (*provider != nullptr) {
            (*provider)->AddRef();
        }
        return S_OK;
    }
    IFACEMETHODIMP GetPropertyValue(PROPERTYID property, VARIANT* result) override {
        result->vt = VT_EMPTY;
        const auto* widget = info();
        if (widget == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        const bool focusable = widget->role != WidgetRole::Heading && widget->role != WidgetRole::Text && widget->role != WidgetRole::Group;
        switch (property) {
            case UIA_ControlTypePropertyId:
                *result = variantOf(controlType(widget->role));
                break;
            case UIA_NamePropertyId:
                setText(*result, widget->name);
                break;
            case UIA_HelpTextPropertyId:
                setText(*result, widget->help);
                break;
            case UIA_AutomationIdPropertyId:
                setText(*result, std::to_wstring(widget->id));
                break;
            case UIA_IsKeyboardFocusablePropertyId:
                *result = variantOf(focusable);
                break;
            case UIA_HasKeyboardFocusPropertyId:
                *result = variantOf(state_->focused == id_);
                break;
            case UIA_IsOffscreenPropertyId:
                *result = variantOf(!widget->visible());
                break;
            case UIA_IsEnabledPropertyId:
                *result = variantOf(::IsWindowEnabled(state_->window) != FALSE);
                break;
            case UIA_IsControlElementPropertyId:
            case UIA_IsContentElementPropertyId:
                *result = variantOf(true);
                break;
            case UIA_HeadingLevelPropertyId:
                if (widget->role == WidgetRole::Heading) {
                    *result = variantOf(static_cast<long>(HeadingLevel1));
                }
                break;
            default:
                break;
        }
        return S_OK;
    }
    IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** provider) override {
        *provider = nullptr;
        return S_OK;
    }

    // IRawElementProviderFragment
    IFACEMETHODIMP Navigate(NavigateDirection direction, IRawElementProviderFragment** fragment) override;
    IFACEMETHODIMP GetRuntimeId(SAFEARRAY** id) override {
        int parts[] = {UiaAppendRuntimeId, static_cast<int>(id_)};
        *id = ::SafeArrayCreateVector(VT_I4, 0, 2);
        if (*id == nullptr) {
            return E_OUTOFMEMORY;
        }
        for (LONG i = 0; i < 2; ++i) {
            ::SafeArrayPutElement(*id, &i, &parts[i]);
        }
        return S_OK;
    }
    IFACEMETHODIMP get_BoundingRectangle(UiaRect* area) override {
        const auto* widget = info();
        if (widget == nullptr) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        POINT origin{};
        ::ClientToScreen(state_->window, &origin);
        const double scale = state_->scale;
        *area = {origin.x + widget->area.x * scale, origin.y + widget->area.y * scale, widget->area.w * scale, widget->area.h * scale};
        return S_OK;
    }
    IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** roots) override {
        *roots = nullptr;
        return S_OK;
    }
    IFACEMETHODIMP SetFocus() override {
        Ui::Action action{id_};
        action.onlyFocus = true;
        return perform(action);
    }
    IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** root) override;

    // IInvokeProvider, IToggleProvider
    IFACEMETHODIMP Invoke() override {
        return perform({id_});
    }
    IFACEMETHODIMP Toggle() override {
        return perform({id_});
    }
    IFACEMETHODIMP get_ToggleState(ToggleState* toggle) override {
        const auto* widget = info();
        *toggle = widget != nullptr && widget->on ? ToggleState_On : ToggleState_Off;
        return S_OK;
    }

    // ISelectionProvider, for a group of choices
    IFACEMETHODIMP GetSelection(SAFEARRAY** selection) override {
        *selection = nullptr;
        const auto selected = std::find_if(state_->widgets.begin(), state_->widgets.end(), [this](const WidgetInfo& widget) { return widget.group == id_ && widget.on; });
        const bool any = state_->window != nullptr && selected != state_->widgets.end();
        *selection = ::SafeArrayCreateVector(VT_UNKNOWN, 0, any ? 1 : 0);
        if (*selection == nullptr) {
            return E_OUTOFMEMORY;
        }
        if (any) {
            const ComPtr<Element> element = Make<Element>(state_, selected->id);
            LONG index = 0;
            ::SafeArrayPutElement(*selection, &index, static_cast<IRawElementProviderSimple*>(element.Get()));
        }
        return S_OK;
    }
    IFACEMETHODIMP get_CanSelectMultiple(BOOL* multiple) override {
        *multiple = FALSE;
        return S_OK;
    }
    IFACEMETHODIMP get_IsSelectionRequired(BOOL* required) override {
        *required = TRUE;
        return S_OK;
    }

    // ISelectionItemProvider, for a choice
    IFACEMETHODIMP Select() override {
        return perform({id_});
    }
    IFACEMETHODIMP AddToSelection() override {
        return perform({id_});
    }
    IFACEMETHODIMP RemoveFromSelection() override {
        return UIA_E_INVALIDOPERATION;
    }
    IFACEMETHODIMP get_IsSelected(BOOL* selected) override {
        const auto* widget = info();
        *selected = widget != nullptr && widget->on;
        return S_OK;
    }
    IFACEMETHODIMP get_SelectionContainer(IRawElementProviderSimple** container) override {
        *container = nullptr;
        const auto* widget = info();
        return widget != nullptr ? Make<Element>(state_, widget->group).CopyTo(container) : UIA_E_ELEMENTNOTAVAILABLE;
    }

    // IRangeValueProvider
    IFACEMETHODIMP SetValue(double wanted) override {
        Ui::Action action{id_};
        action.number = wanted;
        return perform(action);
    }
    IFACEMETHODIMP get_Value(double* result) override {
        return number(result, &WidgetInfo::number);
    }
    IFACEMETHODIMP get_Minimum(double* result) override {
        return number(result, &WidgetInfo::minimum);
    }
    IFACEMETHODIMP get_Maximum(double* result) override {
        return number(result, &WidgetInfo::maximum);
    }
    IFACEMETHODIMP get_SmallChange(double* result) override {
        *result = 10;
        return S_OK;
    }
    IFACEMETHODIMP get_LargeChange(double* result) override {
        *result = 50;
        return S_OK;
    }

    // IValueProvider
    IFACEMETHODIMP SetValue(LPCWSTR wanted) override {
        const auto* widget = info();
        if (widget == nullptr || widget->role != WidgetRole::TextField) {
            return UIA_E_INVALIDOPERATION;
        }
        Ui::Action action{id_};
        action.text = wanted != nullptr ? wanted : L"";
        return perform(action);
    }
    IFACEMETHODIMP get_Value(BSTR* result) override {
        const auto* widget = info();
        *result = widget != nullptr ? ::SysAllocStringLen(widget->value.data(), static_cast<UINT>(widget->value.size())) : nullptr;
        return S_OK;
    }
    // Also part of IRangeValueProvider. A slider changes through that one.
    IFACEMETHODIMP get_IsReadOnly(BOOL* readOnly) override {
        *readOnly = info() == nullptr;
        return S_OK;
    }

private:
    const WidgetInfo* info() const {
        return state_->window != nullptr ? state_->find(id_) : nullptr;
    }
    HRESULT perform(const Ui::Action& action) {
        if (info() == nullptr || !state_->perform) {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (::IsWindowEnabled(state_->window) == FALSE) {
            return UIA_E_ELEMENTNOTENABLED;  // a dialog is open
        }
        state_->perform(action);
        return S_OK;
    }
    HRESULT number(double* result, double WidgetInfo::*member) const {
        const auto* widget = info();
        *result = widget != nullptr ? widget->*member : 0.0;
        return S_OK;
    }

    std::shared_ptr<State> state_;
    WidgetId id_;
};

// The window itself.
class Root : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IRawElementProviderSimple, IRawElementProviderFragment, IRawElementProviderFragmentRoot> {
public:
    explicit Root(std::shared_ptr<State> state) : state_(std::move(state)) {}

    IFACEMETHODIMP get_ProviderOptions(ProviderOptions* options) override {
        *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    IFACEMETHODIMP GetPatternProvider(PATTERNID, IUnknown** provider) override {
        *provider = nullptr;
        return S_OK;
    }
    IFACEMETHODIMP GetPropertyValue(PROPERTYID property, VARIANT* result) override {
        result->vt = VT_EMPTY;
        if (property == UIA_ControlTypePropertyId) {
            *result = variantOf(static_cast<long>(UIA_WindowControlTypeId));
        }
        return S_OK;
    }
    IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** provider) override {
        *provider = nullptr;
        return state_->window != nullptr ? ::UiaHostProviderFromHwnd(state_->window, provider) : UIA_E_ELEMENTNOTAVAILABLE;
    }
    IFACEMETHODIMP Navigate(NavigateDirection direction, IRawElementProviderFragment** fragment) override {
        *fragment = nullptr;
        if (direction == NavigateDirection_FirstChild || direction == NavigateDirection_LastChild) {
            if (const auto* child = state_->edge(0, direction == NavigateDirection_FirstChild)) {
                return Make<Element>(state_, child->id).CopyTo(fragment);
            }
        }
        return S_OK;
    }
    IFACEMETHODIMP GetRuntimeId(SAFEARRAY** id) override {
        *id = nullptr;  // Windows knows the window
        return S_OK;
    }
    IFACEMETHODIMP get_BoundingRectangle(UiaRect* area) override {
        RECT client{};
        POINT origin{};
        ::GetClientRect(state_->window, &client);
        ::ClientToScreen(state_->window, &origin);
        *area = {static_cast<double>(origin.x), static_cast<double>(origin.y), static_cast<double>(client.right), static_cast<double>(client.bottom)};
        return S_OK;
    }
    IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** roots) override {
        *roots = nullptr;
        return S_OK;
    }
    IFACEMETHODIMP SetFocus() override {
        return S_OK;
    }
    IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** root) override {
        return QueryInterface(IID_PPV_ARGS(root));
    }
    IFACEMETHODIMP ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** fragment) override {
        *fragment = nullptr;
        POINT origin{};
        ::ClientToScreen(state_->window, &origin);
        const Point point{static_cast<float>(x - origin.x) / state_->scale, static_cast<float>(y - origin.y) / state_->scale};
        // The last ones are drawn on top.
        for (auto widget = state_->widgets.rbegin(); widget != state_->widgets.rend(); ++widget) {
            if (widget->shown.contains(point)) {
                return Make<Element>(state_, widget->id).CopyTo(fragment);
            }
        }
        return S_OK;
    }
    IFACEMETHODIMP GetFocus(IRawElementProviderFragment** fragment) override {
        *fragment = nullptr;
        return state_->find(state_->focused) != nullptr ? Make<Element>(state_, state_->focused).CopyTo(fragment) : S_OK;
    }

private:
    std::shared_ptr<State> state_;
};

IFACEMETHODIMP Element::Navigate(NavigateDirection direction, IRawElementProviderFragment** fragment) {
    *fragment = nullptr;
    const auto* widget = info();
    if (widget == nullptr) {
        return UIA_E_ELEMENTNOTAVAILABLE;
    }
    const WidgetInfo* next = nullptr;
    switch (direction) {
        case NavigateDirection_Parent:
            if (widget->group == 0) {
                return Make<Root>(state_).CopyTo(fragment);
            }
            next = state_->find(widget->group);
            break;
        case NavigateDirection_NextSibling:
            next = state_->neighbor(*widget, 1);
            break;
        case NavigateDirection_PreviousSibling:
            next = state_->neighbor(*widget, -1);
            break;
        case NavigateDirection_FirstChild:
        case NavigateDirection_LastChild:
            next = state_->edge(id_, direction == NavigateDirection_FirstChild);
            break;
        default:
            break;
    }
    return next != nullptr ? Make<Element>(state_, next->id).CopyTo(fragment) : S_OK;
}

IFACEMETHODIMP Element::get_FragmentRoot(IRawElementProviderFragmentRoot** root) {
    return Make<Root>(state_).CopyTo(root);
}

}  // namespace

Accessibility::Accessibility(HWND window, std::function<void(const Ui::Action&)> perform) : state_(std::make_shared<State>()) {
    state_->window = window;
    state_->perform = std::move(perform);
}

Accessibility::~Accessibility() {
    // Objects that are still held by a screen reader report from now on that they are gone.
    ::UiaReturnRawElementProvider(state_->window, 0, 0, nullptr);
    state_->window = nullptr;
    state_->perform = nullptr;
    state_->widgets.clear();
}

LRESULT Accessibility::answer(WPARAM wParam, LPARAM lParam) {
    const auto root = Make<Root>(state_);
    return ::UiaReturnRawElementProvider(state_->window, wParam, lParam, root.Get());
}

void Accessibility::update(const std::vector<WidgetInfo>& widgets, WidgetId focused, float scale) {
    const auto before = std::exchange(state_->widgets, widgets);
    const WidgetId focusBefore = std::exchange(state_->focused, focused);
    state_->scale = scale;
    if (::UiaClientsAreListening() == FALSE) {
        return;
    }
    const bool sameWidgets = std::equal(before.begin(), before.end(), widgets.begin(), widgets.end(), [](const WidgetInfo& a, const WidgetInfo& b) { return a.id == b.id; });
    if (!sameWidgets) {
        const auto root = Make<Root>(state_);
        int id[] = {UiaAppendRuntimeId, 0};
        ::UiaRaiseStructureChangedEvent(root.Get(), StructureChangeType_ChildrenInvalidated, id, 2);
    } else {
        for (std::size_t i = 0; i < widgets.size(); ++i) {
            const auto& old = before[i];
            const auto& now = widgets[i];
            const auto report = [&](PROPERTYID property, VARIANT from, VARIANT to) {
                const auto element = Make<Element>(state_, now.id);
                ::UiaRaiseAutomationPropertyChangedEvent(element.Get(), property, from, to);
                ::VariantClear(&from);
                ::VariantClear(&to);
            };
            const auto reportText = [&](PROPERTYID property, const std::wstring& from, const std::wstring& to) {
                VARIANT values[2]{};
                setText(values[0], from);
                setText(values[1], to);
                report(property, values[0], values[1]);
            };
            if (old.number != now.number) {
                report(UIA_RangeValueValuePropertyId, variantOf(old.number), variantOf(now.number));
            }
            if (old.value != now.value) {
                reportText(UIA_ValueValuePropertyId, old.value, now.value);
            }
            if (old.help != now.help) {
                reportText(UIA_HelpTextPropertyId, old.help, now.help);
            }
            if (old.on != now.on && now.role == WidgetRole::Toggle) {
                report(UIA_ToggleToggleStatePropertyId, variantOf(static_cast<long>(old.on ? ToggleState_On : ToggleState_Off)), variantOf(static_cast<long>(now.on ? ToggleState_On : ToggleState_Off)));
            } else if (old.on != now.on && now.on) {
                const auto element = Make<Element>(state_, now.id);
                ::UiaRaiseAutomationEvent(element.Get(), UIA_SelectionItem_ElementSelectedEventId);
            }
        }
    }
    if (focused != focusBefore && state_->find(focused) != nullptr) {
        const auto element = Make<Element>(state_, focused);
        ::UiaRaiseAutomationEvent(element.Get(), UIA_AutomationFocusChangedEventId);
    }
}

void Accessibility::setName(HWND control, const std::wstring& name) {
    ComPtr<IAccPropServices> services;
    if (SUCCEEDED(::CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&services)))) {
        services->SetHwndPropStr(control, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, PROPID_ACC_NAME, name.c_str());
    }
}

}  // namespace nmf::kit
