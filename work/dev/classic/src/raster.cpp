#include "raster.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
namespace monet {
namespace {
std::int64_t area(RasterSize s) {
    if (s.width <= 0 || s.height <= 0) throw std::invalid_argument("nonpositive raster dimension");
    const auto n = std::int64_t{s.width} * s.height;
    if (n > std::numeric_limits<std::int32_t>::max())
        throw std::out_of_range("raster exceeds nonoverflowing Java area domain");
    return n;
}
RasterSize scaled(RasterSize s, bool ceil) {
    const auto n = area(s);
    if (n <= extraction_area) return s;
    const double scale = std::sqrt(12544.0 / static_cast<double>(n));
    const auto dimension = [=](int d) {
        const double value = d * scale;
        return std::max(1, static_cast<int>(ceil ? std::ceil(value) : value));
    };
    return {dimension(s.width), dimension(s.height)};
}
}
Raster::Raster(int w, int h, std::vector<Argb> pixels) : size_{w,h}, pixels_(std::move(pixels)) {
    if (static_cast<std::uint64_t>(area(size_)) != pixels_.size())
        throw std::invalid_argument("pixel count differs from width * height");
}
RasterSize wallpaper_size(RasterSize s) { return scaled(s, false); }
RasterSize palette_size(RasterSize s) { return scaled(s, true); }
Raster sample_nearest(const Raster& source, RasterSize d) {
    const auto n = area(d);
    const auto s = source.size();
    std::vector<Argb> out;
    out.reserve(static_cast<std::size_t>(n));
    // Integer evaluation of floor((destinationCoordinate + 1/2)*source/destination).
    // Avoids a platform-dependent floating-point tie or integer overflow.
    for (int y=0; y<d.height; ++y) {
        const auto sy = std::min<std::int64_t>(s.height-1, ((2LL*y+1)*s.height)/(2LL*d.height));
        for (int x=0; x<d.width; ++x) {
            const auto sx = std::min<std::int64_t>(s.width-1, ((2LL*x+1)*s.width)/(2LL*d.width));
            out.push_back(source.pixels()[static_cast<std::size_t>(sy*s.width+sx)]);
        }
    }
    return Raster(d.width,d.height,std::move(out));
}
PreparedRaster prepare_raster(const Raster& source, RasterSampling sampling) {
    if(sampling != RasterSampling::host_pixel_center_nearest)
        throw std::invalid_argument("unsupported raster sampling profile");
    const auto original_area = area(source.size());
    const auto first = wallpaper_size(source.size());
    auto raster = sample_nearest(source, first);
    const auto second = palette_size(first);
    if (second != first) raster = sample_nearest(raster, second);
    return {std::move(raster), first, static_cast<int>(std::max<std::int64_t>(5, std::min<std::int64_t>(128,original_area/16)))};
}
}
