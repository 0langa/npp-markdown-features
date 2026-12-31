#include "ui/kit/Color.h"

#include <algorithm>
#include <cmath>

namespace nmf::kit {
namespace {

double toLinear(double channel) {
    return channel <= 0.04045 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

double luminance(Color c) {
    return 0.2126 * toLinear(c.r / 255.0) + 0.7152 * toLinear(c.g / 255.0) + 0.0722 * toLinear(c.b / 255.0);
}

}  // namespace

Color mix(Color from, Color to, double amount) {
    amount = std::clamp(amount, 0.0, 1.0);
    const auto blend = [amount](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(std::lround(a + (b - a) * amount));
    };
    return {blend(from.r, to.r), blend(from.g, to.g), blend(from.b, to.b)};
}

double contrast(Color a, Color b) {
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

bool isDark(Color color) {
    return luminance(color) < 0.216;  // a perceived lightness of 60 %
}

Color ensureContrast(Color foreground, Color background, double minimum) {
    const Color away = isDark(background) ? rgb(0xffffff) : rgb(0x000000);
    Color best = foreground;
    for (int step = 1; step <= 50 && contrast(best, background) < minimum; ++step) {
        best = mix(foreground, away, step / 50.0);
    }
    return best;
}

}  // namespace nmf::kit
