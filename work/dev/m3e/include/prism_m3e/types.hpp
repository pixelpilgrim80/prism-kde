// SPDX-License-Identifier: GPL-3.0-or-later
// Core color and configuration types for PRISM Material 3 Expressive (C++20).
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace prism::m3e {

using Argb = std::uint32_t;
using Population = std::uint64_t;
using Populations = std::map<Argb, Population>;

struct Lab {
  double l = 0.0;
  double a = 0.0;
  double b = 0.0;
};

struct Hct {
  Argb argb = 0;
  double hue = 0.0;
  double chroma = 0.0;
  double tone = 0.0;
};

struct PaletteSpec {
  const char* family = "";
  double hue = 0.0;
  double chroma = 0.0;
};

using PaletteTargets = std::array<PaletteSpec, 6>;
using FunctionalTargets = std::array<PaletteSpec, 3>;  // positive (green), warning (yellow/amber), error (red)

// All 5 modern Material 3 Expressive variants:
//   - Neutral, TonalSpot, Expressive, Vibrant (SPEC_2025, 1 seed)
//   - Cmf (SPEC_2026, 1 or 2 seeds)
enum class Variant {
  Neutral,
  TonalSpot,
  Expressive,
  Vibrant,
  Cmf,
};

enum class SpecVersion {
  Spec2025,
  Spec2026,
};

enum class Platform {
  Phone,
  Watch,
};

struct ContrastCurve {
  double low = 1.0;     // contrast_level == -1.0
  double normal = 1.0;  // contrast_level ==  0.0
  double medium = 1.0;  // contrast_level ==  0.5
  double high = 1.0;    // contrast_level ==  1.0

  constexpr double get(double contrast_level) const noexcept {
    if (contrast_level <= -1.0) return low;
    if (contrast_level < 0.0) {
      const double t = contrast_level + 1.0;
      return (1.0 - t) * low + t * normal;
    }
    if (contrast_level < 0.5) {
      const double t = contrast_level / 0.5;
      return (1.0 - t) * normal + t * medium;
    }
    if (contrast_level < 1.0) {
      const double t = (contrast_level - 0.5) / 0.5;
      return (1.0 - t) * medium + t * high;
    }
    return high;
  }
};

struct ResolvedRole {
  std::string name;
  std::string palette;
  double tone = 0.0;
  double chroma_multiplier = 1.0;
  Argb argb = 0;
};

struct RoleSet {
  Variant variant = Variant::Expressive;
  SpecVersion spec_requested = SpecVersion::Spec2025;
  SpecVersion spec_effective = SpecVersion::Spec2025;
  Platform platform = Platform::Phone;
  bool dark = false;
  double contrast = 0.0;
  Argb seed1 = 0;
  std::optional<Argb> seed2;
  PaletteTargets palettes{};
  std::vector<ResolvedRole> ordered;
  std::map<std::string, Argb> by_name;
};

struct FunctionalRoleSet {
  Variant variant = Variant::Expressive;
  SpecVersion spec_requested = SpecVersion::Spec2025;
  SpecVersion spec_effective = SpecVersion::Spec2025;
  Platform platform = Platform::Phone;
  bool dark = false;
  double contrast = 0.0;
  Argb seed1 = 0;
  std::optional<Argb> seed2;
  FunctionalTargets palettes{};  // [0]=positive, [1]=warning, [2]=error
  std::vector<ResolvedRole> ordered;
  std::map<std::string, Argb> by_name;
};

constexpr Argb rgb(unsigned r, unsigned g, unsigned b) noexcept {
  return 0xff000000u | ((r & 255u) << 16u) | ((g & 255u) << 8u) | (b & 255u);
}
constexpr unsigned red(Argb x) noexcept { return (x >> 16u) & 255u; }
constexpr unsigned green(Argb x) noexcept { return (x >> 8u) & 255u; }
constexpr unsigned blue(Argb x) noexcept { return x & 255u; }
constexpr bool opaque(Argb x) noexcept { return (x >> 24u) == 255u; }

constexpr std::string_view variant_name(Variant v) noexcept {
  switch (v) {
    case Variant::Neutral: return "neutral";
    case Variant::TonalSpot: return "tonal_spot";
    case Variant::Expressive: return "expressive";
    case Variant::Vibrant: return "vibrant";
    case Variant::Cmf: return "cmf";
  }
  return "expressive";
}

inline Variant parse_variant(std::string_view name) {
  if (name == "neutral") return Variant::Neutral;
  if (name == "tonal_spot") return Variant::TonalSpot;
  if (name == "expressive") return Variant::Expressive;
  if (name == "vibrant") return Variant::Vibrant;
  if (name == "cmf") return Variant::Cmf;
  throw std::invalid_argument("unknown variant: " + std::string(name));
}

constexpr std::string_view spec_name(SpecVersion s) noexcept {
  return s == SpecVersion::Spec2026 ? "2026" : "2025";
}
constexpr std::string_view platform_name(Platform p) noexcept {
  return p == Platform::Watch ? "watch" : "phone";
}

// Color space & hex helpers (color_space.cpp)
double norm_degrees(double h) noexcept;
double linear_channel(unsigned u8) noexcept;
double lab_f(double t) noexcept;
double lab_inv_f(double ft) noexcept;
double y_from_lstar(double tone) noexcept;
Lab to_lab(Argb color) noexcept;
Argb from_lab(const Lab& color);
Hct hct_from_argb(Argb color);
std::string to_hex_rgb(Argb color);
std::string to_hex_argb(Argb color);
Argb parse_hex(std::string_view value);

}  // namespace prism::m3e
