#include "dynamic_color.h"
#include <cmath>
namespace monet {
namespace {
double lerp(double a, double b, double amount) {
    // Recovered MathUtils order; do not rewrite as a + (b-a)*amount.
    return (amount * b) + ((1.0 - amount) * a);
}
void validate(const PaletteSet& scheme) {
    if (!std::isfinite(scheme.input.contrast))
        throw std::invalid_argument("non-finite DynamicScheme contrast");
    if (scheme.effective_spec != effective_spec(scheme.input.variant, scheme.input.requested_spec))
        throw std::invalid_argument("inconsistent effective specification");
    if (scheme.input.variant == Variant::cmf || scheme.input.variant == Variant::content)
        throw UnsupportedDynamicColor("scheme branch unavailable in palette profile v1");
    if (scheme.input.platform != Platform::phone && scheme.input.platform != Platform::watch)
        throw std::invalid_argument("unknown platform");
}
}
double ContrastCurve::get(double contrast) const {
    for (double value : {low, normal, medium, high, contrast})
        if (!std::isfinite(value)) throw std::invalid_argument("non-finite contrast curve input");
    if (contrast <= -1.0) return low;
    if (contrast < 0.0) return lerp(low, normal, (contrast - (-1.0)) / 1.0);
    if (contrast < 0.5) return lerp(normal, medium, (contrast - 0.0) / 0.5);
    if (contrast >= 1.0) return high;
    return lerp(medium, high, (contrast - 0.5) / 0.5);
}
DynamicColor::DynamicColor(DynamicRole role) : role_(role) {
    if (role != DynamicRole::primary_palette_key_color)
        throw UnsupportedDynamicColor("unsupported DynamicColor role");
}
DynamicColor DynamicColor::named(std::string_view name) {
    if (name != "primary_palette_key_color")
        throw UnsupportedDynamicColor("unsupported DynamicColor name");
    return DynamicColor(DynamicRole::primary_palette_key_color);
}
std::string_view DynamicColor::name() const noexcept { return "primary_palette_key_color"; }
double DynamicColor::get_tone(const PaletteSet& scheme) const {
    validate(scheme);
    // Both 2021 and 2025 return the base tone when no pair/background exists.
    return scheme.primary.key_color().tone;
}
DynamicColorResult DynamicColor::resolve(const PaletteSet& scheme) const {
    const double tone = get_tone(scheme);
    // 2021 palette.getHct; 2025 multiplier absent => 1; 2026 inherits 2025.
    return {role_, scheme.effective_spec, tone, scheme.primary.get_hct(tone)};
}
}
