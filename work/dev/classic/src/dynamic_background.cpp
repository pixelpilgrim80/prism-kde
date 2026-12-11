#include "dynamic_background.h"
#include "contrast.h"
#include <cmath>
namespace monet {
DynamicBackgroundResult resolve_dynamic_background(const DynamicBackgroundInput& in) {
    if (in.has_tone_delta_pair || in.has_second_background)
        throw UnsupportedDynamicBackground("pair and second background are outside R3-B");
    if (in.spec != SpecVersion::spec_2021 && in.spec != SpecVersion::spec_2025 &&
        in.spec != SpecVersion::spec_2026)
        throw std::invalid_argument("unknown effective specification");
    for (double t : {in.foreground_tone, in.background_tone}) {
        if (!std::isfinite(t)) throw std::invalid_argument("non-finite tone");
        if (t < 0.0 || t > 100.0) throw std::out_of_range("tone outside 0..100");
    }
    const double target = in.curve.get(in.contrast);
    if (!std::isfinite(target) || target <= 0.0)
        throw std::invalid_argument("evaluated contrast ratio must be finite and positive");
    const double initial = contrast::ratio_of_tones(in.background_tone, in.foreground_tone);
    const bool insufficient = initial < target;
    const bool decreasing = in.contrast < 0.0;
    double tone = in.foreground_tone;
    if (in.spec == SpecVersion::spec_2021) {
        if (insufficient) tone = contrast::foreground_tone(in.background_tone, target);
        // Original 2021 executes this independently, including a second call.
        if (decreasing) tone = contrast::foreground_tone(in.background_tone, target);
    } else if (insufficient || decreasing) {
        tone = contrast::foreground_tone(in.background_tone, target);
    }
    DynamicBackgroundResult result{target, initial, tone, tone, std::nullopt,
                                   insufficient, decreasing, insufficient || decreasing, false, false};
    if (in.spec == SpecVersion::spec_2021) {
        if (in.is_background && 50.0 <= tone && tone < 60.0) {
            result.band_ratio = contrast::ratio_of_tones(49.0, in.background_tone);
            result.band_upper = *result.band_ratio < target;
            result.tone = result.band_upper ? 60.0 : 49.0;
            result.band_applied = true;
        }
    } else if (in.is_background && !in.name_ends_with_fixed_dim) {
        // Original clampDouble, with valid ordered limits here.
        result.band_upper = tone >= 57.0;
        const double low = result.band_upper ? 65.0 : 0.0;
        const double high = result.band_upper ? 100.0 : 49.0;
        result.tone = tone < low ? low : (tone > high ? high : tone);
        result.band_applied = true;
    }
    // dark is carried explicitly: this no-pair path does not inspect isDark.
    return result;
}
}
