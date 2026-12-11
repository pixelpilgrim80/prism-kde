#include "contrast.h"
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
using namespace monet;
void check(bool ok) { if (!ok) throw std::runtime_error("contrast assertion failed"); }
template<class E, class F> void rejects(F action) {
    bool caught = false; try { action(); } catch (const E&) { caught = true; } check(caught);
}
double primitive(std::istream& input) {
    int op; std::uint64_t a, b;
    if (!(input >> op >> a >> b)) throw std::runtime_error("invalid primitive record");
    const double x = std::bit_cast<double>(a), y = std::bit_cast<double>(b);
    switch (op) {
    case 0: return contrast::y_from_tone(x);
    case 1: return contrast::ratio_of_ys(x, y);
    case 2: return contrast::ratio_of_tones(x, y);
    case 3: return contrast::lighter(x, y);
    case 4: return contrast::darker(x, y);
    case 5: return contrast::foreground_tone(x, y);
    case 6: return contrast::tone_prefers_light_foreground(x) ? 1.0 : 0.0;
    default: throw std::runtime_error("unknown primitive");
    }
}
int main(int argc, char** argv) {
    try {
        const std::string mode = argc > 1 ? argv[1] : "";
        if (mode == "primitive_dump" || mode == "primitives") {
            std::ifstream fixture;
            if (mode == "primitives") {
                fixture.open(std::string(MONET_FIXTURE_DIR) + "/dynamic-contrast-primitives-java.txt");
                check(fixture.good());
            }
            std::istream& input = mode == "primitive_dump" ? std::cin : fixture;
            std::string line; std::size_t count = 0;
            while (std::getline(input, line)) {
                std::istringstream row(line);
                const auto actual = std::bit_cast<std::uint64_t>(primitive(row));
                if (mode == "primitive_dump") std::cout << actual << '\n';
                else {
                    std::uint64_t expected; check(static_cast<bool>(row >> expected));
                    if (actual != expected) throw std::runtime_error("primitive mismatch record " + std::to_string(count) +
                        " C++=" + std::to_string(actual) + " Java=" + std::to_string(expected));
                    std::string extra; check(!(row >> extra));
                }
                ++count;
            }
            check(count > 0);
        } else if (mode == "limits") {
            check(contrast::y_from_tone(0) == 0 && contrast::y_from_tone(100) == 100);
            check(contrast::ratio_of_tones(0, 100) == 21);
            check(contrast::lighter(100, 1) == -1 && contrast::darker(0, 1) == -1);
            check(contrast::foreground_tone(0, 1000) == 100);
            check(contrast::foreground_tone(100, 1000) == 0);
            check(contrast::tone_prefers_light_foreground(std::nextafter(59.5, 0.0)));
            check(!contrast::tone_prefers_light_foreground(59.5));
            check(contrast::lighter(-1, 4.5) == -1 && contrast::darker(101, 4.5) == -1);
        } else if (mode == "unsupported") {
            rejects<std::invalid_argument>([]{contrast::lighter(50, 0);});
            rejects<std::invalid_argument>([]{contrast::darker(50, -1);});
            rejects<std::invalid_argument>([]{contrast::foreground_tone(50, std::numeric_limits<double>::infinity());});
            rejects<std::invalid_argument>([]{contrast::ratio_of_tones(50, std::numeric_limits<double>::quiet_NaN());});
            rejects<std::out_of_range>([]{contrast::y_from_tone(101);});
            rejects<std::out_of_range>([]{contrast::ratio_of_ys(-1, 100);});
        } else throw std::runtime_error("unknown contrast test");
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
