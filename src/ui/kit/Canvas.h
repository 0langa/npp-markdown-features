#pragma once

#include "ui/kit/Color.h"
#include "ui/kit/Geometry.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <windows.h>

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

namespace nmf::kit {

enum class Align { Left, Center, Right };
enum class Weight { Regular, Semibold };

struct TextLook {
    float size{13.0f};
    Weight weight{Weight::Regular};
    Align align{Align::Left};
};

// Draws shapes and text smoothly into a device context. All measures are
// device-independent pixels.
class Canvas {
public:
    Canvas() = default;
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    // Starts drawing into `area` (device pixels) of `dc`. `scale` is 1 at 96 dpi.
    bool begin(HDC dc, const RECT& area, float scale);
    void end();

    // Rounds a position to whole device pixels, so that edges stay sharp.
    float snap(float value) const;
    Rect snap(const Rect& rect) const;

    void fill(const Rect& rect, Color color, float alpha = 1.0f);
    void fillRounded(const Rect& rect, float radius, Color color, float alpha = 1.0f);
    void outline(const Rect& rect, float radius, Color color, float width = 1.0f, float alpha = 1.0f);
    void fillCircle(Point center, float radius, Color color, float alpha = 1.0f);

    // One line of text, cut off with "…" where it does not fit.
    void text(std::wstring_view text, const Rect& rect, const TextLook& look, Color color, float alpha = 1.0f);
    float measure(std::wstring_view text, const TextLook& look);
    // The text, shortened at the front until it fits. The end of a path says more than its start.
    std::wstring keepEnd(std::wstring_view text, const TextLook& look, float width);
    // A symbol of the Windows icon font.
    void icon(wchar_t symbol, const Rect& rect, float size, Color color, float alpha = 1.0f);

    void pushClip(const Rect& rect);
    void popClip();

    static const std::wstring& interfaceFont();

private:
    ID2D1SolidColorBrush* brush(Color color, float alpha);
    IDWriteTextFormat* format(const TextLook& look, const std::wstring& family);
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout(std::wstring_view text, const TextLook& look, const std::wstring& family, float width, float height);

    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> target_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
    std::map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextFormat>> formats_;
    float scale_{1.0f};
};

// An off-screen bitmap to draw into without flicker.
class BackBuffer {
public:
    BackBuffer() = default;
    ~BackBuffer();
    BackBuffer(const BackBuffer&) = delete;
    BackBuffer& operator=(const BackBuffer&) = delete;

    HDC prepare(HDC reference, int width, int height);
    void release();

    const std::uint32_t* pixels() const {
        return pixels_;
    }
    int width() const {
        return width_;
    }
    int height() const {
        return height_;
    }

private:
    HDC dc_{};
    HBITMAP bitmap_{};
    HGDIOBJ previous_{};
    std::uint32_t* pixels_{};
    int width_{};
    int height_{};
};

// Symbols of "Segoe Fluent Icons" and "Segoe MDL2 Assets".
namespace symbol {
constexpr wchar_t cancel = L'\uE711';
constexpr wchar_t folder = L'\uE8B7';
constexpr wchar_t link = L'\uE8A7';
}  // namespace symbol

}  // namespace nmf::kit
