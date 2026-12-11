#ifndef MONET_PALETTE_ENGINE_H
#define MONET_PALETTE_ENGINE_H
#include "tonal_palette.h"
#include <span>
#include <stdexcept>
#include <string>
namespace monet {
enum class Variant {monochrome,neutral,tonal_spot,vibrant,expressive,fidelity,content,rainbow,fruit_salad,cmf};
enum class SpecVersion {spec_2021,spec_2025,spec_2026};
enum class Platform {phone,watch};
class UnsupportedPaletteBranch : public std::runtime_error {public:using std::runtime_error::runtime_error;};
enum class SeedPolicy { as_supplied, ruby_color_scheme };
struct PaletteConfig {
    Argb seed;
    Variant variant;
    SpecVersion requested_spec;
    Platform platform;
    bool dark;
    double contrast;
    SeedPolicy seed_policy;
};
struct PaletteSet {
    PaletteConfig input;
    SpecVersion effective_spec;
    Hct source;
    TonalPalette primary,secondary,tertiary,neutral,neutral_variant,error;
    std::string reconstruction_revision;
};
SpecVersion effective_spec(Variant variant,SpecVersion requested);
PaletteSet generate_palettes(PaletteConfig config);
namespace detail {
double piecewise_hue(double hue,std::span<const double> limits,std::span<const double> values);
double rotated_hue(double hue,std::span<const double> limits,std::span<const double> rotations);
}
}
#endif
