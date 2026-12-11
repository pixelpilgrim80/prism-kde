#ifndef MONET_DYNAMIC_COLOR_H
#define MONET_DYNAMIC_COLOR_H
#include "palette_engine.h"
#include <string_view>
namespace monet {
// Independent numeric primitive. The caller supplies finite values.
struct ContrastCurve {
    double low, normal, medium, high;
    double get(double contrast) const;
};
class UnsupportedDynamicColor : public std::runtime_error {
public: using std::runtime_error::runtime_error;
};
enum class DynamicRole { primary_palette_key_color };
struct DynamicColorResult {
    DynamicRole role;
    SpecVersion effective_spec;
    double tone; // Requested semantic tone, before gamut sampling.
    Hct sampled;
};
class DynamicColor final {
public:
    static DynamicColor named(std::string_view name);
    explicit DynamicColor(DynamicRole role);
    std::string_view name() const noexcept;
    double get_tone(const PaletteSet& scheme) const;
    DynamicColorResult resolve(const PaletteSet& scheme) const;
private:
    DynamicRole role_;
};
}
#endif
