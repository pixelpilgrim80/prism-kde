#ifndef MONET_QUANTIZER_H
#define MONET_QUANTIZER_H
#include "raster.h"
#include <array>
#include <stdexcept>
namespace monet {
class ReconstructionBlocked : public std::runtime_error { public: using std::runtime_error::runtime_error; };
// Models integer-key libcore/OpenJDK HashMap.merge iteration, including tree bins.
class QuantizerMap final {
public:
    static std::vector<ColorPopulation> quantize(std::span<const Argb> pixels);
};
struct WuResult {
    std::vector<Argb> clusters; // seeds with zero population, NOT population estimates
    std::vector<ColorPopulation> input;
};
class WuQuantizer final {
public:
    static WuResult quantize(std::span<const Argb> pixels, int maximum_colors);
};
class JavaRandom final {
public:
    explicit JavaRandom(std::uint64_t seed) : state_((seed ^ 0x5deece66dULL) & ((1ULL<<48)-1)) {}
    int next_int(int bound);
private:
    std::uint32_t next(unsigned bits);
    std::uint64_t state_;
};
using LabPoint = std::array<float,3>;
class LabPointProvider final {
public:
    static LabPoint from_argb(Argb color);
    static Argb to_argb(LabPoint point);
    static float distance(const LabPoint& a, const LabPoint& b);
};
struct WSMeansResult {
    std::vector<ColorPopulation> swatches; // cluster order; duplicate ARGB and zeros possible
    int recalculations = 0;
};
class WSMeansQuantizer final {
public:
    // Ordered, unique, positive histogram, total <= INT32_MAX. Empty seeds blocked:
    // recovered Java initialization has invalid casts/arraycopy, no invented repair.
    static WSMeansResult quantize(const std::vector<ColorPopulation>& input,
                                 std::span<const Argb> seeds, int maximum_colors);
};
class CelebiQuantizer final {
public:
    static WSMeansResult quantize(std::span<const Argb> pixels, int maximum_colors);
};
class PendingWallpaperColors final {
public:
    explicit PendingWallpaperColors(const WSMeansResult& result);
    const std::vector<ColorPopulation>& populations() const noexcept { return populations_; }
    // No mainColors/hints inferred. Call only after the future ranking stage resolves them.
    WallpaperColors complete(std::vector<Argb> main_colors, ColorHints hints,
                             InputMetadata metadata, std::string main_source) const;
private:
    std::vector<ColorPopulation> populations_;
};
}
#endif
