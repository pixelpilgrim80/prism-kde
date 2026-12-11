#ifndef MONET_WALLPAPER_COLORS_H
#define MONET_WALLPAPER_COLORS_H

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace monet {

// Checked integer boundaries; never discard alpha or implicitly reinterpret Java ints.
class Argb final {
public:
    explicit Argb(std::int64_t value);
    static Argb from_android_int(std::int64_t value);
    static Argb parse(std::string_view text); // Exactly #AARRGGBB, either hex case.
    std::uint32_t value() const noexcept { return value_; }
    std::string hex() const;
    bool operator==(const Argb&) const = default;
private:
    std::uint32_t value_;
};

class ColorHints final {
public:
    static constexpr std::uint32_t supports_dark_text = 1;
    static constexpr std::uint32_t supports_dark_theme = 2;
    static constexpr std::uint32_t from_bitmap = 4;
    explicit ColorHints(std::int64_t bits);
    static ColorHints from_android_int(std::int64_t value);
    std::uint32_t bits() const noexcept { return bits_; }
    bool has(std::uint32_t mask) const noexcept { return (bits_ & mask) == mask; }
    std::uint32_t unknown_bits() const noexcept { return bits_ & ~std::uint32_t{7}; }
    bool operator==(const ColorHints&) const = default;
private:
    std::uint32_t bits_;
};

// Caller order is retained; no ranking, key sorting, or population normalization.
struct ColorPopulation {
    Argb color;
    std::int64_t population; // Validated as nonnegative Java int by the factory.
    bool operator==(const ColorPopulation&) const = default;
};

struct InputMetadata {
    std::string source_id;          // Required, caller supplied, never read as a path.
    std::string profile_id;         // Required; an identifier, not a certification.
    std::string profile_revision;   // Required.
    // Ordered unique names; exact values (including unknown/absent distinctions).
    // For example input_sha256, raster dimensions, alpha policy, low_ram,
    // quantizer, max_colors, dim_amount, dark-hint thresholds and evidence source.
    std::vector<std::pair<std::string, std::string>> parameters;
    bool operator==(const InputMetadata&) const = default;
};

enum class Construction { precalculated, quantized_result };

class WallpaperColors final {
public:
    // Models the explicit-hints Android constructor, NOT its HSL-derived overload.
    static WallpaperColors from_precalculated(
        Argb primary, std::optional<Argb> secondary, std::optional<Argb> tertiary,
        ColorHints hints, InputMetadata metadata);

    // Imports an already resolved result. Does NOT implement the Android map
    // constructor, which derives mainColors using CAM. main_colors_source is required.
    static WallpaperColors from_quantized_result(
        std::vector<ColorPopulation> populations, std::vector<Argb> main_colors,
        ColorHints hints, InputMetadata metadata, std::string main_colors_source);

    Construction construction() const noexcept { return construction_; }
    const std::vector<ColorPopulation>& all_colors() const noexcept { return populations_; }
    const std::vector<Argb>& main_colors() const noexcept { return main_colors_; }
    ColorHints color_hints() const noexcept { return hints_; }
    const InputMetadata& metadata() const noexcept { return metadata_; }
    const std::string& main_colors_source() const noexcept { return main_colors_source_; }
    // nullopt means absent; a present zero is a distinct result.
    std::optional<std::int64_t> population(Argb color) const noexcept;
    std::uint64_t total_population() const noexcept { return total_population_; }
    bool has_positive_population() const noexcept { return total_population_ != 0; }
    bool total_fits_android_int() const noexcept;

    // Versioned ASCII interchange, no filesystem access. See API documentation.
    std::string serialize() const;
    static WallpaperColors deserialize(std::string_view text);

private:
    WallpaperColors(Construction construction, std::vector<ColorPopulation> populations,
                    std::vector<Argb> main_colors, ColorHints hints,
                    InputMetadata metadata, std::string main_colors_source);
    Construction construction_;
    std::vector<ColorPopulation> populations_;
    std::vector<Argb> main_colors_;
    ColorHints hints_;
    InputMetadata metadata_;
    std::string main_colors_source_;
    std::uint64_t total_population_ = 0;
};

} // namespace monet
#endif
