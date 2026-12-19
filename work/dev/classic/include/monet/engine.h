#ifndef MONET_ENGINE_H
#define MONET_ENGINE_H
#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>
namespace monet::engine {
// R1/R2 source API; no final ABI stability promise.
enum class Variant { monochrome, neutral, tonal_spot, vibrant, expressive, fidelity,
                     content, rainbow, fruit_salad, cmf };
enum class Spec { v2021, v2025, v2026 };
enum class Catalog { integration_r1, ruby };
enum class RoleStatus { supported, unsupported, absent };
struct RoleInfo { std::string_view name; RoleStatus status; };
// One snapshot per Google tonal family. Index t is its actual HCT tone,
// 0 <= t <= 100; these ARGB values are calculated by the Engine only.
struct TonalColors {
    std::string_view family;
    double hue;
    double chroma;
    std::uint32_t key_argb;
    std::array<std::uint32_t, 101> argb_by_tone;
};
struct Config {
    std::uint32_t seed_argb;
    Variant variant = Variant::tonal_spot;
    bool dark = false;
    double contrast = 0;
    Spec spec = Spec::v2021;
    // Keep R1 consumers and exclusion contracts unchanged. Select ruby for R2.
    Catalog catalog = Catalog::integration_r1;
};
class Unsupported : public std::runtime_error { public: using std::runtime_error::runtime_error; };
class AbsentRole : public Unsupported { public: using Unsupported::Unsupported; };
struct Color { std::uint32_t argb; Spec effective_spec; };
class Scheme {
public:
    explicit Scheme(Config);
    Spec effective_spec() const noexcept;
    Spec requested_spec() const noexcept;
    // Names have static lifetime. Entries include explicit unsupported status.
    std::vector<RoleInfo> roles() const;
    RoleStatus role_status(std::string_view role) const;
    bool supports(std::string_view role) const noexcept;
    Color color(std::string_view role) const;
    // Exposes the six original palettes from this same resolved Scheme.
    std::vector<TonalColors> tonal_palettes() const;
private:
    struct Data;
    std::shared_ptr<const Data> data_;
};

// A KDE-independent snapshot for both display modes. Role names have static
// lifetime; ARGB values are produced by Scheme without remapping or tuning.
struct ResolvedRole { std::string_view name; std::uint32_t argb; };
struct GeneratedRoles {
    std::uint32_t seed_argb;
    Spec effective_spec;
    std::vector<ResolvedRole> light;
    std::vector<ResolvedRole> dark;
    // The full integer-tone palettes for each mode (six families x T0..T100).
    // They are not reconstructed by a downstream KDE translator.
    std::vector<TonalColors> light_palettes;
    std::vector<TonalColors> dark_palettes;
};

// One chromatic input: the seed. Fixed v5 policy: PHONE, Tonal Spot,
// Ruby catalog, 2025 (effective), contrast 0; Light + Dark returned together.
// This does not change the existing Scheme(Config) API or its defaults.
GeneratedRoles generate_from_seed(std::uint32_t seed_argb);
}
#endif
