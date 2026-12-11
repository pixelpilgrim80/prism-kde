#include "wallpaper_colors.h"

#include <limits>
#include <stdexcept>

namespace monet {
// This checked ARGB primitive is shared by INPUT and ENGINE, without pulling
// wallpaper parsing, quantization or seed selection into the Engine archive.
Argb::Argb(std::int64_t value)
{
    if (value < 0 || value > std::numeric_limits<std::uint32_t>::max())
        throw std::out_of_range("expected unsigned 32-bit pattern");
    value_ = static_cast<std::uint32_t>(value);
}
} // namespace monet
