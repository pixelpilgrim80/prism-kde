#ifndef MONET_DYNAMIC_TWO_BACKGROUND_H
#define MONET_DYNAMIC_TWO_BACKGROUND_H
#include "dynamic_background.h"
namespace monet {
struct DynamicTwoBackgroundInput {
    SpecVersion spec;
    double foreground_tone, first_background_tone, second_background_tone, contrast;
    ContrastCurve curve;
    bool dark = false;
    bool is_background = false;
    bool name_ends_with_fixed_dim = false;
    bool has_tone_delta_pair = false;
};
enum class TwoBackgroundChoice {
    unchanged, preferred_light, fallback_light, sole_light, sole_dark, dark, fallback_dark
};
struct DynamicTwoBackgroundResult {
    DynamicBackgroundResult first_stage;
    double maximum_background, minimum_background, maximum_ratio;
    std::optional<double> minimum_ratio, lighter_candidate, darker_candidate;
    double tone;
    bool corrected = false;
    bool lighter_valid = false, darker_valid = false;
    bool first_prefers_light = false, second_preference_checked = false, second_prefers_light = false;
    TwoBackgroundChoice choice = TwoBackgroundChoice::unchanged;
};
// Internal integration continuation: prefix already evaluated, original repeated
// background request values supplied separately. Same finite domain as R3-C.
DynamicTwoBackgroundResult resolve_dynamic_two_background_suffix(SpecVersion,
    const DynamicBackgroundResult&, double first, double second);
DynamicTwoBackgroundResult resolve_dynamic_two_background(const DynamicTwoBackgroundInput&);
}
#endif
