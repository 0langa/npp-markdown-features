#pragma once

#include <cstdint>

namespace nmf::kit {

struct Color {
    std::uint8_t r{};
    std::uint8_t g{};
    std::uint8_t b{};

    friend constexpr bool operator==(const Color& a, const Color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }
    friend constexpr bool operator!=(const Color& a, const Color& b) {
        return !(a == b);
    }
};

constexpr Color rgb(std::uint32_t value) {
    return {static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};
}

// Windows stores colors as 0x00BBGGRR.
constexpr std::uint32_t toColorRef(Color c) {
    return static_cast<std::uint32_t>(c.r) | (static_cast<std::uint32_t>(c.g) << 8) | (static_cast<std::uint32_t>(c.b) << 16);
}

constexpr Color fromColorRef(std::uint32_t value) {
    return {static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value >> 16)};
}

// `amount` 0 gives `from`, 1 gives `to`.
Color mix(Color from, Color to, double amount);

// WCAG 2 contrast ratio, 1 to 21.
double contrast(Color a, Color b);

bool isDark(Color color);

// Moves `foreground` away from `background` until the contrast ratio reaches
// `minimum`, or as close as it gets.
Color ensureContrast(Color foreground, Color background, double minimum);

}  // namespace nmf::kit
