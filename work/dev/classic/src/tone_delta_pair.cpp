#include "tone_delta_pair.h"
#include <cmath>
#include <utility>
namespace monet {
namespace {
double clamp(double low, double high, double value) {
    // Original MathUtils: preserve order even if low > high.
    if (value < low) return low;
    return value > high ? high : value;
}
double java_max(double a, double b) {
    if (a == 0.0 && b == 0.0) return std::signbit(a) ? b : a;
    return a >= b ? a : b;
}
double java_min(double a, double b) {
    if (a == 0.0 && b == 0.0) return std::signbit(a) ? a : b;
    return a <= b ? a : b;
}
void tone(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw std::invalid_argument("tone must be finite and within 0..100");
}
}
ToneDeltaPair ToneDeltaPair::legacy(std::string a, std::string b, TonePolarity p, bool together) {
    return {std::move(a), std::move(b), 10.0, p, together, DeltaConstraint::exact};
}
ToneDeltaPair ToneDeltaPair::constrained(std::string a, std::string b, double delta,
                                        TonePolarity p, DeltaConstraint c) {
    return {std::move(a), std::move(b), delta, p, true, c};
}
double resolve_tone_delta(const ToneDeltaPair& pair, std::string_view requested,
                          const ToneDeltaInput& in) {
    if (pair.role_a.empty() || pair.role_b.empty() || pair.role_a == pair.role_b ||
        (requested != pair.role_a && requested != pair.role_b))
        throw std::invalid_argument("pair requires two distinct named roles and a member request");
    switch (pair.polarity) {
    case TonePolarity::darker: case TonePolarity::lighter:
    case TonePolarity::relative_darker: case TonePolarity::relative_lighter:
    case TonePolarity::nearer: case TonePolarity::farther: break;
    default: throw std::invalid_argument("unknown tone polarity");
    }
    switch (pair.constraint) {
    case DeltaConstraint::exact: case DeltaConstraint::nearer: case DeltaConstraint::farther: break;
    default: throw std::invalid_argument("unknown delta constraint");
    }
    if (in.spec != SpecVersion::spec_2021 && in.spec != SpecVersion::spec_2025 &&
        in.spec != SpecVersion::spec_2026) throw std::invalid_argument("unknown pair specification");
    if (!std::isfinite(pair.delta) || !std::isfinite(in.contrast))
        throw std::invalid_argument("non-finite pair input");
    tone(in.tone_a); tone(in.tone_b);
    if (in.other_resolved_tone) tone(*in.other_resolved_tone);
    if (in.has_background) throw UnsupportedToneDelta("contrast background is not implemented");
    const bool requested_a = requested == pair.role_a;
    if (in.spec == SpecVersion::spec_2021) {
        // Both !dark tests are present in the recovered DEX. Do not 'correct' them.
        const bool nearer_a = pair.polarity == TonePolarity::nearer ||
            (pair.polarity == TonePolarity::lighter && !in.dark) ||
            (pair.polarity == TonePolarity::darker && !in.dark);
        double nearer = nearer_a ? in.tone_a : in.tone_b;
        double farther = nearer_a ? in.tone_b : in.tone_a;
        const double direction = in.dark ? 1.0 : -1.0;
        if ((farther - nearer) * direction < pair.delta) {
            const double step = pair.delta * direction;
            farther = clamp(0.0, 100.0, nearer + step);
            if ((farther - nearer) * direction < pair.delta)
                nearer = clamp(0.0, 100.0, farther - step);
        }
        if (50.0 <= nearer && nearer < 60.0) {
            if (direction > 0.0) {
                nearer = 60.0;
                farther = java_max(farther, (pair.delta * direction) + 60.0);
            } else {
                nearer = 49.0;
                farther = java_min(farther, (pair.delta * direction) + 49.0);
            }
        } else if (50.0 <= farther && farther < 60.0) {
            if (pair.stay_together) {
                if (direction > 0.0) {
                    nearer = 60.0;
                    farther = java_max(farther, (pair.delta * direction) + 60.0);
                } else {
                    nearer = 49.0;
                    farther = java_min(farther, (pair.delta * direction) + 49.0);
                }
            } else farther = direction > 0.0 ? 60.0 : 49.0;
        }
        return requested_a == nearer_a ? nearer : farther;
    }
    if (!in.other_resolved_tone)
        throw UnsupportedToneDelta("2025/2026 require the other role's resolved tone");
    double delta = pair.delta;
    if (pair.polarity == TonePolarity::darker ||
        (pair.polarity == TonePolarity::relative_lighter && in.dark) ||
        (pair.polarity == TonePolarity::relative_darker && !in.dark)) delta = -delta;
    double value = requested_a ? in.tone_a : in.tone_b;
    const double other = *in.other_resolved_tone;
    const double step = delta * static_cast<double>(requested_a ? 1 : -1);
    switch (pair.constraint) {
    case DeltaConstraint::exact:
        value = clamp(0.0, 100.0, other + step); break;
    case DeltaConstraint::nearer:
        value = step > 0.0 ? clamp(0.0, 100.0, clamp(other, other + step, value))
                           : clamp(0.0, 100.0, clamp(other + step, other, value)); break;
    case DeltaConstraint::farther:
        value = step > 0.0 ? clamp(other + step, 100.0, value)
                           : clamp(0.0, other + step, value); break;
    }
    if (!in.is_background || requested.ends_with("_fixed_dim")) return value;
    return value >= 57.0 ? clamp(65.0, 100.0, value) : clamp(0.0, 49.0, value);
}
}
