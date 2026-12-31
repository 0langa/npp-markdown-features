#pragma once

#include <algorithm>

namespace nmf::kit {

struct Size {
    float w{};
    float h{};
};

struct Point {
    float x{};
    float y{};
};

// A rectangle in device-independent pixels.
struct Rect {
    float x{};
    float y{};
    float w{};
    float h{};

    constexpr float right() const {
        return x + w;
    }
    constexpr float bottom() const {
        return y + h;
    }
    constexpr Point center() const {
        return {x + w / 2, y + h / 2};
    }
    constexpr bool contains(Point p) const {
        return p.x >= x && p.x < right() && p.y >= y && p.y < bottom();
    }
    constexpr bool overlaps(const Rect& other) const {
        return x < other.right() && other.x < right() && y < other.bottom() && other.y < bottom();
    }
    // The part of it inside another one, without a size if there is none.
    constexpr Rect clippedTo(const Rect& other) const {
        const float left = std::max(x, other.x);
        const float top = std::max(y, other.y);
        return {left, top, std::max(0.0f, std::min(right(), other.right()) - left), std::max(0.0f, std::min(bottom(), other.bottom()) - top)};
    }
    constexpr Rect inset(float dx, float dy) const {
        return {x + dx, y + dy, w - 2 * dx, h - 2 * dy};
    }
    constexpr Rect inset(float d) const {
        return inset(d, d);
    }
    constexpr Rect leftPart(float width) const {
        return {x, y, std::min(width, w), h};
    }
    constexpr Rect rightPart(float width) const {
        return {right() - std::min(width, w), y, std::min(width, w), h};
    }
    // A rectangle of the given size in the middle.
    constexpr Rect centered(float width, float height) const {
        return {x + (w - width) / 2, y + (h - height) / 2, width, height};
    }
};

}  // namespace nmf::kit
