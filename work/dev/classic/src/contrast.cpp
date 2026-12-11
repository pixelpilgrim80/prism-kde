#include "contrast.h"
#include "hct.h"
#include <cmath>
#include <stdexcept>
namespace monet::contrast {
namespace {
void finite(double value) {
    if (!std::isfinite(value)) throw std::invalid_argument("non-finite contrast input");
}
void unit(double value) {
    finite(value);
    if (value < 0.0 || value > 100.0) throw std::out_of_range("contrast tone/Y outside 0..100");
}
void positive(double ratio) {
    finite(ratio);
    if (ratio <= 0.0) throw std::invalid_argument("contrast ratio must be positive");
}
}
double y_from_tone(double tone) {
    unit(tone);
    return detail::y_from_tone(tone);
}
double ratio_of_ys(double a, double b) {
    unit(a); unit(b);
    // Preserve recovered Math.max + conditional assignment order, including zeros.
    const double maximum = a == 0.0 && b == 0.0 ? (std::signbit(a) ? b : a) : (a >= b ? a : b);
    if (maximum != b) a = b;
    return (maximum + 5.0) / (a + 5.0);
}
double ratio_of_tones(double a, double b) {
    return ratio_of_ys(y_from_tone(a), y_from_tone(b));
}
double lighter(double tone, double ratio) {
    finite(tone); positive(ratio);
    if (tone < 0.0 || tone > 100.0) return -1.0;
    const double y = y_from_tone(tone);
    const double candidate = ((y + 5.0) * ratio) - 5.0;
    if (candidate < 0.0 || candidate > 100.0) return -1.0;
    const double actual = ratio_of_ys(candidate, y);
    const double difference = std::abs(actual - ratio);
    if (actual < ratio && difference > 0.04) return -1.0;
    const double result = ((detail::lab_f(candidate / 100.0) * 116.0) - 16.0) + 0.4;
    if (result < 0.0 || result > 100.0) return -1.0;
    return result;
}
double darker(double tone, double ratio) {
    finite(tone); positive(ratio);
    if (tone < 0.0 || tone > 100.0) return -1.0;
    const double y = y_from_tone(tone);
    const double candidate = ((y + 5.0) / ratio) - 5.0;
    if (candidate < 0.0 || candidate > 100.0) return -1.0;
    const double actual = ratio_of_ys(y, candidate);
    const double difference = std::abs(actual - ratio);
    if (actual < ratio && difference > 0.04) return -1.0;
    const double result = ((detail::lab_f(candidate / 100.0) * 116.0) - 16.0) - 0.4;
    if (result < 0.0 || result > 100.0) return -1.0;
    return result;
}
bool tone_prefers_light_foreground(double tone) {
    unit(tone);
    // On the declared domain, exactly equivalent to Java Math.round(tone) < 60.
    // Avoid rounding tone + 0.5, which can change a nextafter boundary.
    return tone < 59.5;
}
double foreground_tone(double tone, double ratio) {
    unit(tone); positive(ratio);
    double light = lighter(tone, ratio);
    if (light < 0.0) light = 100.0;
    const double dark_candidate = darker(tone, ratio);
    const double dark = dark_candidate > 0.0 ? dark_candidate : 0.0;
    const double light_ratio = ratio_of_tones(light, tone);
    const double dark_ratio = ratio_of_tones(dark, tone);
    if (!tone_prefers_light_foreground(tone)) {
        if (dark_ratio >= ratio || dark_ratio >= light_ratio) return dark;
        return light;
    }
    const bool negligible = std::abs(light_ratio - dark_ratio) < 0.1 &&
        light_ratio < ratio && dark_ratio < ratio;
    if (light_ratio >= ratio || light_ratio >= dark_ratio || negligible) return light;
    return dark;
}
}
