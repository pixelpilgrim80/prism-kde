#ifndef MONET_TONE_DELTA_PAIR_H
#define MONET_TONE_DELTA_PAIR_H
#include "palette_engine.h"
#include <optional>
#include <string>
#include <string_view>
namespace monet {
// Ordinals recovered from Ruby, not imported from another implementation.
enum class TonePolarity { darker, lighter, relative_darker, relative_lighter, nearer, farther };
enum class DeltaConstraint { exact, nearer, farther };
struct ToneDeltaPair {
    std::string role_a, role_b;
    double delta;
    TonePolarity polarity;
    bool stay_together;
    DeltaConstraint constraint;
    static ToneDeltaPair legacy(std::string a, std::string b, TonePolarity polarity, bool stay_together);
    static ToneDeltaPair constrained(std::string a, std::string b, double delta,
                                     TonePolarity polarity, DeltaConstraint constraint);
};
struct ToneDeltaInput {
    SpecVersion spec;
    bool dark;
    double contrast;
    double tone_a, tone_b; // Base tones, before pair adjustment.
    // 2025/2026 need the other role's already resolved tone. No recursive graph here.
    std::optional<double> other_resolved_tone;
    bool is_background = false;
    bool has_background = false; // Unsupported in this increment; never silently ignored.
};
class UnsupportedToneDelta : public std::runtime_error {
public: using std::runtime_error::runtime_error;
};
// Resolves ONE requested member, with no contrast background. No ARGB or role catalog.
double resolve_tone_delta(const ToneDeltaPair& pair, std::string_view requested_role,
                          const ToneDeltaInput& input);
}
#endif
