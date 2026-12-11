#include "tone_delta_pair.h"
#include <bit>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
using namespace monet;
void check(bool ok) { if (!ok) throw std::runtime_error("ToneDeltaPair assertion failed"); }
template<class E, class F> void rejects(F action) {
    bool caught = false;
    try { action(); } catch (const E&) { caught = true; }
    check(caught);
}
double resolve_record(std::istream& in) {
    int spec, dark, polarity, constraint, stay, requested_a, background, fixed;
    std::uint64_t delta, a, b, other, contrast;
    if (!(in >> spec >> dark >> polarity >> constraint >> stay >> delta >> a >> b >> other
          >> contrast >> requested_a >> background >> fixed)) throw std::runtime_error("invalid pair record");
    const std::string role_a = fixed && requested_a ? "a_fixed_dim" : "a";
    const std::string role_b = fixed && !requested_a ? "b_fixed_dim" : "b";
    const ToneDeltaPair pair{role_a, role_b, std::bit_cast<double>(delta),
        static_cast<TonePolarity>(polarity), stay != 0, static_cast<DeltaConstraint>(constraint)};
    const ToneDeltaInput input{static_cast<SpecVersion>(spec), dark != 0,
        std::bit_cast<double>(contrast), std::bit_cast<double>(a), std::bit_cast<double>(b),
        std::bit_cast<double>(other), background != 0, false};
    return resolve_tone_delta(pair, requested_a ? role_a : role_b, input);
}
int main(int argc, char** argv) {
    try {
        const std::string mode = argc > 1 ? argv[1] : "";
        if (mode == "dump" || mode == "fixtures") {
            std::ifstream fixture;
            if (mode == "fixtures") {
                fixture.open(std::string(MONET_FIXTURE_DIR) + "/tone-delta-host-java.txt");
                check(fixture.good());
            }
            std::istream& input = mode == "dump" ? std::cin : fixture;
            std::string line; std::size_t count = 0;
            while (std::getline(input, line)) {
                std::istringstream record(line);
                const auto actual = std::bit_cast<std::uint64_t>(resolve_record(record));
                if (mode == "dump") std::cout << actual << '\n';
                else {
                    std::uint64_t expected; check(static_cast<bool>(record >> expected));
                    if (actual != expected) throw std::runtime_error("pair fixture mismatch at " + std::to_string(count));
                    std::string extra; check(!(record >> extra));
                }
                ++count;
            }
            check(count > 0);
        } else if (mode == "model") {
            const auto legacy = ToneDeltaPair::legacy("a", "b", TonePolarity::lighter, false);
            check(legacy.delta == 10 && !legacy.stay_together && legacy.constraint == DeltaConstraint::exact);
            const auto explicit_pair = ToneDeltaPair::constrained("a", "b", -5, TonePolarity::darker, DeltaConstraint::farther);
            check(explicit_pair.delta == -5 && explicit_pair.stay_together);
        } else if (mode == "limits") {
            auto p = ToneDeltaPair::legacy("a", "b", TonePolarity::lighter, true);
            ToneDeltaInput i{SpecVersion::spec_2021, false, 0, 50, 50, std::nullopt};
            check(resolve_tone_delta(p, "a", i) == 49);
            check(resolve_tone_delta(p, "b", i) == 39);
            i.dark = true;
            check(resolve_tone_delta(p, "b", i) == 60);
            check(resolve_tone_delta(p, "a", i) == 70);
            // 2021 LIGHTER and DARKER are equivalent here, per the recovered DEX.
            p.polarity = TonePolarity::darker;
            check(resolve_tone_delta(p, "a", i) == 70);
            i.spec = SpecVersion::spec_2025; i.other_resolved_tone = 50;
            check(resolve_tone_delta(p, "a", i) == 40);
            p.polarity = TonePolarity::lighter; i.is_background = true;
            p.delta = 7;
            check(resolve_tone_delta(p, "a", i) == 65);
            p.role_a = "a_fixed_dim";
            check(resolve_tone_delta(p, "a_fixed_dim", i) == 57);
        } else if (mode == "unsupported") {
            auto p = ToneDeltaPair::legacy("a", "b", TonePolarity::nearer, true);
            ToneDeltaInput i{SpecVersion::spec_2025, false, 0, 50, 50, std::nullopt};
            rejects<UnsupportedToneDelta>([&]{resolve_tone_delta(p, "a", i);});
            i.other_resolved_tone = 50; i.has_background = true;
            rejects<UnsupportedToneDelta>([&]{resolve_tone_delta(p, "a", i);});
            i.has_background = false;
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "x", i);});
            p.role_b = "a";
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);}); p.role_b = "b";
            p.delta = std::numeric_limits<double>::quiet_NaN();
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);}); p.delta = 10;
            i.tone_a = 101;
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);}); i.tone_a = 50;
            i.contrast = std::numeric_limits<double>::infinity();
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);}); i.contrast = 0;
            i.spec = static_cast<SpecVersion>(99);
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);}); i.spec = SpecVersion::spec_2025;
            p.polarity = static_cast<TonePolarity>(99);
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);}); p.polarity = TonePolarity::nearer;
            p.constraint = static_cast<DeltaConstraint>(99);
            rejects<std::invalid_argument>([&]{resolve_tone_delta(p, "a", i);});
        } else throw std::runtime_error("unknown pair test");
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
