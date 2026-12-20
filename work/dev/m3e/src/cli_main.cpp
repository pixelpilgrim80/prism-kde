// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone CLI for PRISM Material 3 Expressive / CMF 2026 (C++20):
//   prism-m3e-cli roles    --variant neutral|tonal_spot|expressive|vibrant|cmf
//                          [--mode light|dark] [--platform phone|watch] [--spec 2025|2026]
//                          [--contrast -1.0..1.0] --seed1 '#RRGGBB' [--seed2 '#RRGGBB']
//   prism-m3e-cli palettes --variant neutral|tonal_spot|expressive|vibrant|cmf
//                          [--mode light|dark] [--platform phone|watch]
//                          --seed1 '#RRGGBB' [--seed2 '#RRGGBB']
#include "prism_m3e/roles.hpp"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace prism::m3e;

void usage() {
  std::cout
      << "Usage:\n"
      << "  prism-m3e-cli roles [--variant neutral|tonal_spot|expressive|vibrant|cmf]\n"
      << "                      [--mode light|dark] [--platform phone|watch]\n"
      << "                      [--spec 2025|2026] [--contrast NUM]\n"
      << "                      --seed1 '#RRGGBB' [--seed2 '#RRGGBB']\n"
      << "  prism-m3e-cli functional [--variant neutral|tonal_spot|expressive|vibrant|cmf]\n"
      << "                           [--mode light|dark] [--platform phone|watch]\n"
      << "                           [--spec 2025|2026] [--contrast NUM]\n"
      << "                           --seed1 '#RRGGBB' [--seed2 '#RRGGBB']\n"
      << "  prism-m3e-cli palettes [--variant neutral|tonal_spot|expressive|vibrant|cmf]\n"
      << "                         [--mode light|dark] [--platform phone|watch]\n"
      << "                         --seed1 '#RRGGBB' [--seed2 '#RRGGBB']\n";
}

}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 2 || std::string_view(argv[1]) == "--help") {
      usage();
      return argc < 2 ? 2 : 0;
    }
    const std::string_view cmd(argv[1]);
    Variant variant = Variant::Expressive;
    Platform platform = Platform::Phone;
    SpecVersion spec = SpecVersion::Spec2025;
    bool spec_explicit = false;
    bool dark = false;
    double contrast = 0.0;
    std::optional<Argb> seed1;
    std::optional<Argb> seed2;

    for (int i = 2; i < argc; ++i) {
      const std::string_view a(argv[i]);
      if (a == "--help") {
        usage();
        return 0;
      }
      if (i + 1 >= argc) throw std::invalid_argument("missing value for " + std::string(a));
      const std::string_view v(argv[++i]);
      if (a == "--variant") {
        variant = parse_variant(v);
      } else if (a == "--mode") {
        if (v == "light") dark = false;
        else if (v == "dark") dark = true;
        else throw std::invalid_argument("invalid mode: " + std::string(v));
      } else if (a == "--platform") {
        if (v == "phone") platform = Platform::Phone;
        else if (v == "watch") platform = Platform::Watch;
        else throw std::invalid_argument("invalid platform: " + std::string(v));
      } else if (a == "--spec") {
        spec_explicit = true;
        if (v == "2025") spec = SpecVersion::Spec2025;
        else if (v == "2026") spec = SpecVersion::Spec2026;
        else throw std::invalid_argument("invalid spec: " + std::string(v));
      } else if (a == "--contrast") {
        std::size_t pos = 0;
        const std::string sv(v);
        contrast = std::stod(sv, &pos);
        if (pos != sv.size() || !std::isfinite(contrast))
          throw std::invalid_argument("invalid contrast: " + sv);
      } else if (a == "--seed1" || a == "--seed") {
        seed1 = parse_hex(v);
      } else if (a == "--seed2") {
        seed2 = parse_hex(v);
      } else {
        throw std::invalid_argument("unknown argument: " + std::string(a));
      }
    }

    if (!seed1) throw std::invalid_argument("--seed1 is required");
    if (!spec_explicit)
      spec = variant == Variant::Cmf ? SpecVersion::Spec2026 : SpecVersion::Spec2025;

    const Hct h1 = hct_from_argb(*seed1);
    const auto h2 = seed2 ? std::optional<Hct>{hct_from_argb(*seed2)} : std::nullopt;

    if (cmd == "palettes") {
      if (variant != Variant::Cmf && h2)
        throw std::invalid_argument(std::string(variant_name(variant)) + " accepts only 1 seed");
      const auto palettes = palettes_for(variant, h1, h2, dark, platform);
      std::cout << "family,hue,chroma\n"
                << std::setprecision(std::numeric_limits<double>::max_digits10);
      for (const auto& p : palettes) {
        std::cout << p.family << ',' << p.hue << ',' << p.chroma << '\n';
      }
      return 0;
    }

    if (cmd == "roles") {
      const RoleSet roles = resolve_roles(variant, h1, h2, dark, platform, spec, contrast);
      std::cout << "role,resolved_tone,rgb_hex,argb_full,palette,nearest_tone\n"
                << std::setprecision(std::numeric_limits<double>::max_digits10);
      for (const auto& r : roles.ordered) {
        std::cout << r.name << ',' << r.tone << ',' << to_hex_rgb(r.argb) << ','
                  << to_hex_argb(r.argb) << ',' << r.palette << ',' << std::lround(r.tone) << '\n';
      }
      return 0;
    }

    if (cmd == "functional") {
      const FunctionalRoleSet roles =
          resolve_functional_roles(variant, h1, h2, dark, platform, spec, contrast);
      std::cout << "role,resolved_tone,rgb_hex,argb_full,palette,nearest_tone\n"
                << std::setprecision(std::numeric_limits<double>::max_digits10);
      for (const auto& r : roles.ordered) {
        std::cout << r.name << ',' << r.tone << ',' << to_hex_rgb(r.argb) << ','
                  << to_hex_argb(r.argb) << ',' << r.palette << ',' << std::lround(r.tone) << '\n';
      }
      return 0;
    }

    throw std::invalid_argument("unknown command: " + std::string(cmd));
  } catch (const std::exception& e) {
    std::cerr << "prism-m3e-cli error: " << e.what() << '\n';
    return 2;
  }
}
