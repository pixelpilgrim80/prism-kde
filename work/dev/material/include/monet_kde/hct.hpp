#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace monet_kde {
struct Rgb {
    int r{}, g{}, b{};
    [[nodiscard]] std::string hex() const;
    friend bool operator==(const Rgb&, const Rgb&) = default;
};
[[nodiscard]] Rgb from_hex(std::string_view hex);
struct Hct { double hue{}, chroma{}, tone{}; };
struct TonalPalette { std::string id; double hue{}, chroma{}; };
inline constexpr std::array<int,14> kTones{0,10,20,30,40,50,60,70,80,90,95,98,99,100};
[[nodiscard]] Hct rgb_to_hct(Rgb color);
[[nodiscard]] Rgb hct_to_rgb(double hue, double chroma, double tone);
[[nodiscard]] Rgb tonal_color(const TonalPalette& palette, int tone);
// Adattamento sperimentale del comportamento osservato nella v0.9: TONAL_SPOT / SPEC_2025 / PHONE.
[[nodiscard]] std::vector<TonalPalette> tonal_spot_2025(double seed_hue, bool dark);
}
