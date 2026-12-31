#include "ui/kit/Canvas.h"

#include <algorithm>
#include <cmath>

namespace nmf::kit {
namespace {

using Microsoft::WRL::ComPtr;

// The factories are never released. That would happen while Windows unloads
// the plugin, when Direct2D may already be gone.
ID2D1Factory* drawingFactory() {
    static ID2D1Factory* const factory = [] {
        ID2D1Factory* created = nullptr;
        ::D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &created);
        return created;
    }();
    return factory;
}

IDWriteFactory* textFactory() {
    static IDWriteFactory* const factory = [] {
        IUnknown* created = nullptr;
        ::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), &created);
        return static_cast<IDWriteFactory*>(created);
    }();
    return factory;
}

bool fontExists(const wchar_t* family) {
    ComPtr<IDWriteFontCollection> fonts;
    if (textFactory() == nullptr || FAILED(textFactory()->GetSystemFontCollection(&fonts))) {
        return false;
    }
    UINT32 index = 0;
    BOOL exists = FALSE;
    return SUCCEEDED(fonts->FindFamilyName(family, &index, &exists)) && exists != FALSE;
}

const std::wstring& iconFont() {
    static const std::wstring name = fontExists(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    return name;
}

D2D1_COLOR_F colorValue(Color c, float alpha) {
    return D2D1::ColorF(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, alpha);
}

D2D1_RECT_F rectValue(const Rect& r) {
    return D2D1::RectF(r.x, r.y, r.right(), r.bottom());
}

D2D1_ROUNDED_RECT roundedValue(const Rect& r, float radius) {
    const float limited = std::min({radius, r.w / 2, r.h / 2});
    return D2D1::RoundedRect(rectValue(r), limited, limited);
}

}  // namespace

const std::wstring& Canvas::interfaceFont() {
    static const std::wstring name = fontExists(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    return name;
}

bool Canvas::begin(HDC dc, const RECT& area, float scale) {
    if (drawingFactory() == nullptr || textFactory() == nullptr) {
        return false;
    }
    if (!target_) {
        const auto properties = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
        if (FAILED(drawingFactory()->CreateDCRenderTarget(&properties, &target_)) || FAILED(target_->CreateSolidColorBrush(D2D1::ColorF(0), &brush_))) {
            target_.Reset();
            return false;
        }
    }
    if (FAILED(target_->BindDC(dc, &area))) {
        return false;
    }
    scale_ = scale;
    target_->SetDpi(96.0f * scale, 96.0f * scale);
    target_->BeginDraw();
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    return true;
}

void Canvas::end() {
    if (target_ && target_->EndDraw() == D2DERR_RECREATE_TARGET) {
        brush_.Reset();
        target_.Reset();
    }
}

float Canvas::snap(float value) const {
    return std::round(value * scale_) / scale_;
}

Rect Canvas::snap(const Rect& r) const {
    const float x = snap(r.x);
    const float y = snap(r.y);
    return {x, y, snap(r.right()) - x, snap(r.bottom()) - y};
}

ID2D1SolidColorBrush* Canvas::brush(Color color, float alpha) {
    brush_->SetColor(colorValue(color, alpha));
    return brush_.Get();
}

void Canvas::fill(const Rect& rect, Color color, float alpha) {
    target_->FillRectangle(rectValue(rect), brush(color, alpha));
}

void Canvas::fillRounded(const Rect& rect, float radius, Color color, float alpha) {
    target_->FillRoundedRectangle(roundedValue(rect, radius), brush(color, alpha));
}

void Canvas::outline(const Rect& rect, float radius, Color color, float width, float alpha) {
    // Lines are centered on the edge, so they move half their width inwards.
    target_->DrawRoundedRectangle(roundedValue(rect.inset(width / 2), radius), brush(color, alpha), width);
}

void Canvas::fillCircle(Point center, float radius, Color color, float alpha) {
    target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius, radius), brush(color, alpha));
}

IDWriteTextFormat* Canvas::format(const TextLook& look, const std::wstring& family) {
    const std::wstring key = family + L'|' + std::to_wstring(static_cast<int>(look.size * 4)) + L'|' + std::to_wstring(static_cast<int>(look.weight)) + std::to_wstring(static_cast<int>(look.align));
    auto& entry = formats_[key];
    if (!entry) {
        textFactory()->CreateTextFormat(
            family.c_str(), nullptr, look.weight == Weight::Semibold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, look.size, L"", &entry);
        if (!entry) {
            return nullptr;
        }
        entry->SetTextAlignment(look.align == Align::Left ? DWRITE_TEXT_ALIGNMENT_LEADING : look.align == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
        entry->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        entry->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        ComPtr<IDWriteInlineObject> ellipsis;
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        if (SUCCEEDED(textFactory()->CreateEllipsisTrimmingSign(entry.Get(), &ellipsis))) {
            entry->SetTrimming(&trimming, ellipsis.Get());
        }
    }
    return entry.Get();
}

ComPtr<IDWriteTextLayout> Canvas::layout(std::wstring_view text, const TextLook& look, const std::wstring& family, float width, float height) {
    ComPtr<IDWriteTextLayout> result;
    if (auto* textFormat = format(look, family); textFormat != nullptr) {
        textFactory()->CreateTextLayout(text.data(), static_cast<UINT32>(text.size()), textFormat, std::max(0.0f, width), std::max(0.0f, height), &result);
    }
    return result;
}

void Canvas::text(std::wstring_view text, const Rect& rect, const TextLook& look, Color color, float alpha) {
    if (text.empty() || rect.w <= 0) {
        return;
    }
    if (const auto shaped = layout(text, look, interfaceFont(), rect.w, rect.h)) {
        target_->DrawTextLayout(D2D1::Point2F(rect.x, rect.y), shaped.Get(), brush(color, alpha), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

float Canvas::measure(std::wstring_view text, const TextLook& look) {
    const auto shaped = layout(text, {look.size, look.weight, Align::Left}, interfaceFont(), 100000.0f, 1000.0f);
    DWRITE_TEXT_METRICS metrics{};
    return shaped && SUCCEEDED(shaped->GetMetrics(&metrics)) ? std::ceil(metrics.widthIncludingTrailingWhitespace) : 0.0f;
}

std::wstring Canvas::keepEnd(std::wstring_view text, const TextLook& look, float width) {
    if (measure(text, look) <= width) {
        return std::wstring(text);
    }
    std::size_t low = 1;
    std::size_t high = text.size();
    while (low < high) {  // how many characters have to go
        const auto middle = (low + high) / 2;
        if (measure(L"\u2026" + std::wstring(text.substr(middle)), look) <= width) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return L"\u2026" + std::wstring(text.substr(low));
}

void Canvas::icon(wchar_t symbol, const Rect& rect, float size, Color color, float alpha) {
    if (const auto shaped = layout({&symbol, 1}, {size, Weight::Regular, Align::Center}, iconFont(), rect.w, rect.h)) {
        // ClearType gives thin upright lines colored edges.
        target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        target_->DrawTextLayout(D2D1::Point2F(rect.x, rect.y), shaped.Get(), brush(color, alpha));
        target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_DEFAULT);
    }
}

void Canvas::pushClip(const Rect& rect) {
    target_->PushAxisAlignedClip(rectValue(snap(rect)), D2D1_ANTIALIAS_MODE_ALIASED);
}

void Canvas::popClip() {
    target_->PopAxisAlignedClip();
}

BackBuffer::~BackBuffer() {
    release();
}

void BackBuffer::release() {
    if (dc_ != nullptr) {
        ::SelectObject(dc_, previous_);
        ::DeleteObject(bitmap_);
        ::DeleteDC(dc_);
        dc_ = nullptr;
        pixels_ = nullptr;
        width_ = height_ = 0;
    }
}

HDC BackBuffer::prepare(HDC reference, int width, int height) {
    if (dc_ != nullptr && width == width_ && height == height_) {
        return dc_;
    }
    release();
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = std::max(1, width);
    info.bmiHeader.biHeight = -std::max(1, height);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    dc_ = ::CreateCompatibleDC(reference);
    bitmap_ = ::CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap_ == nullptr) {
        ::DeleteDC(dc_);
        dc_ = nullptr;
        return nullptr;
    }
    previous_ = ::SelectObject(dc_, bitmap_);
    pixels_ = static_cast<std::uint32_t*>(bits);
    width_ = width;
    height_ = height;
    return dc_;
}

}  // namespace nmf::kit
