#include "dynamic_two_background.h"
#include "contrast.h"
#include <cmath>
namespace monet {
DynamicTwoBackgroundResult resolve_dynamic_two_background(const DynamicTwoBackgroundInput& in) {
    if (in.has_tone_delta_pair)
        throw UnsupportedDynamicBackground("ToneDeltaPair is outside R3-C");
    if (!std::isfinite(in.second_background_tone))
        throw std::invalid_argument("non-finite second background tone");
    if (in.second_background_tone < 0.0 || in.second_background_tone > 100.0)
        throw std::out_of_range("second background tone outside 0..100");
    // Only the original prefix is delegated to R3-B; the second stage follows below.
    const auto first = resolve_dynamic_background({in.spec, in.foreground_tone,
        in.first_background_tone, in.contrast, in.curve, in.dark, in.is_background,
        in.name_ends_with_fixed_dim, false, false});
    return resolve_dynamic_two_background_suffix(in.spec, first,
        in.first_background_tone, in.second_background_tone);
}
DynamicTwoBackgroundResult resolve_dynamic_two_background_suffix(SpecVersion spec,
    const DynamicBackgroundResult& first, double a, double b) {
    // Java Math.max/min signed-zero rules on the finite declared domain.
    const bool zeros = a == 0.0 && b == 0.0;
    const double maximum = zeros ? (std::signbit(a) ? b : a) : (a >= b ? a : b);
    const double minimum = zeros ? (std::signbit(a) ? a : b) : (a <= b ? a : b);
    const double upper_ratio = contrast::ratio_of_tones(maximum, first.tone);
    DynamicTwoBackgroundResult r{first, maximum, minimum, upper_ratio,
        std::nullopt, std::nullopt, std::nullopt, first.tone};
    bool insufficient = upper_ratio < first.target_ratio;
    if (!insufficient) {
        r.minimum_ratio = contrast::ratio_of_tones(minimum, first.tone);
        insufficient = *r.minimum_ratio < first.target_ratio;
    }
    if (!insufficient) return r;
    r.corrected = true;
    r.lighter_candidate = contrast::lighter(maximum, first.target_ratio);
    r.darker_candidate = contrast::darker(minimum, first.target_ratio);
    const double light = *r.lighter_candidate, dark = *r.darker_candidate;
    r.lighter_valid = light != -1.0;
    r.darker_valid = dark != -1.0;
    r.first_prefers_light = contrast::tone_prefers_light_foreground(a);
    if (!r.first_prefers_light) {
        r.second_preference_checked = true;
        r.second_prefers_light = contrast::tone_prefers_light_foreground(b);
    }
    if (r.first_prefers_light || r.second_prefers_light) {
        const bool unavailable = spec == SpecVersion::spec_2021 ? light == -1.0 : light < 0.0;
        r.tone = unavailable ? 100.0 : light;
        r.choice = unavailable ? TwoBackgroundChoice::fallback_light : TwoBackgroundChoice::preferred_light;
    } else if (r.lighter_valid != r.darker_valid) {
        r.tone = r.lighter_valid ? light : dark;
        r.choice = r.lighter_valid ? TwoBackgroundChoice::sole_light : TwoBackgroundChoice::sole_dark;
    } else {
        const bool unavailable = spec == SpecVersion::spec_2021 ? dark == -1.0 : dark < 0.0;
        r.tone = unavailable ? 0.0 : dark;
        r.choice = unavailable ? TwoBackgroundChoice::fallback_dark : TwoBackgroundChoice::dark;
    }
    return r;
}
}
