#ifndef MONET_DYNAMIC_TONE_DELTA_H
#define MONET_DYNAMIC_TONE_DELTA_H
#include "tone_delta_pair.h"
#include "dynamic_color.h"
namespace monet {
struct DynamicToneDeltaInput {
    SpecVersion spec;
    bool dark;
    double contrast, base_a, base_b;
    std::optional<double> resolved_a, resolved_b;
    std::optional<double> background_a, background_b;
    std::optional<ContrastCurve> curve_a, curve_b;
    bool is_background_a = false, is_background_b = false;
};
struct DynamicToneDeltaTrace {
    double step, pair_a, pair_b, contrast_a, contrast_b, final_a, final_b, tone;
    std::optional<double> target_a, target_b, ratio_a, ratio_b;
    bool nearer_a = false, contrast_applied = false;
    bool insufficient_a = false, insufficient_b = false, forced = false;
    bool adjusted_a = false, adjusted_b = false;
    bool separated_farther = false, separated_nearer = false;
    int band = 0; // 2021: 1 nearer, 2 together, 3 farther only; 2025: 4 low, 5 high.
    int constraint_branch = -1; // 2025: 0 exact, 1/2 nearer +/-step, 3/4 farther +/-step.
};
struct DynamicToneDeltaResult {
    DynamicToneDeltaTrace request_a, request_b;
    double tone_a, tone_b; // Two independent requests; never a simultaneous fixed-point solution.
};
// Private integration boundary; validated finite catalog inputs, selected request only.
double resolve_dynamic_tone_delta_request(const ToneDeltaPair&, const DynamicToneDeltaInput&, bool request_a);
DynamicToneDeltaResult resolve_dynamic_tone_delta(const ToneDeltaPair&, const DynamicToneDeltaInput&);
}
#endif
