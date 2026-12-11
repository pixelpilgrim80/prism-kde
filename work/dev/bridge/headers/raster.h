#ifndef MONET_RASTER_H
#define MONET_RASTER_H
#include "wallpaper_colors.h"
#include <span>
namespace monet {
struct RasterSize {
    int width;
    int height;
    bool operator==(const RasterSize&) const = default;
};
// Owned, top-left origin, row-major, straight (unassociated) ARGB32 sRGB.
// No decoding, premultiplication, compositing, or color-space conversion.
class Raster final {
public:
    Raster(int width, int height, std::vector<Argb> pixels);
    RasterSize size() const noexcept { return size_; }
    std::span<const Argb> pixels() const noexcept { return pixels_; }
private:
    RasterSize size_;
    std::vector<Argb> pixels_;
};
inline constexpr int extraction_area = 12544;
RasterSize wallpaper_size(RasterSize source); // truncation + minimum 1
RasterSize palette_size(RasterSize source);   // ceil, a separate second pass
// Explicit host pixel-center nearest-neighbor model. Native Skia parity OPEN.
Raster sample_nearest(const Raster& source, RasterSize destination);
struct PreparedRaster {
    Raster raster;
    RasterSize wallpaper_dimensions;
    int maximum_colors; // derived from ORIGINAL area, before either resize
};
enum class RasterSampling { host_pixel_center_nearest };
PreparedRaster prepare_raster(const Raster& source, RasterSampling sampling);
}
#endif
