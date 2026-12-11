#ifndef MONET_DYNAMIC_BACKGROUND_H
#define MONET_DYNAMIC_BACKGROUND_H
#include "dynamic_color.h"
#include <optional>
namespace monet {
class UnsupportedDynamicBackground : public std::runtime_error {
public: using std::runtime_error::runtime_error;
};
// Numeric no-pair path. Specification is already effective; background is resolved.
struct DynamicBackgroundInput {
    SpecVersion spec;
    double foreground_tone, background_tone, contrast;
    ContrastCurve curve;
    bool dark = false;
    bool is_background = false;
    bool name_ends_with_fixed_dim = false;
    bool has_tone_delta_pair = false;
    bool has_second_background = false;
};
struct DynamicBackgroundResult {
    double target_ratio, initial_ratio, contrast_tone, tone;
    std::optional<double> band_ratio; // 2021 ratioOfTones(49, background), only if used.
    bool insufficient, decreasing_contrast, adjusted, band_applied, band_upper;
};
DynamicBackgroundResult resolve_dynamic_background(const DynamicBackgroundInput&);
}
#endif
