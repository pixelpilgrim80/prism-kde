// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone C++20 CLI to audit/refine KDE schemes using libprism_rmcc on top of libprism_m3e.
#include "prism_rmcc/rmcc.hpp"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace prism::m3e;
using namespace prism::rmcc;

void usage() {
  std::cout
      << "Usage:\n"
      << "  prism-rmcc-cli [--variant neutral|tonal_spot|expressive|vibrant|cmf]\n"
      << "                 [--mode light|dark] [--contrast NUM]\n"
      << "                 --seed1 '#RRGGBB' [--seed2 '#RRGGBB']\n"
      << "                 [--text-threshold NUM] [--decoration-threshold NUM]\n"
      << "                 [--surface-threshold NUM] [--audit] [--non-conservative]\n"
      << "                 [--overlay-tile] [--tsv]\n";
}

double parse_double(std::string_view sv, const char* name) {
  std::size_t pos = 0;
  const std::string s(sv);
  const double v = std::stod(s, &pos);
  if (pos != s.size() || !std::isfinite(v))
    throw std::invalid_argument(std::string("invalid ") + name + ": " + s);
  return v;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    Variant variant = Variant::Expressive;
    bool dark = false;
    double contrast = 0.0;
    std::optional<Argb> seed1;
    std::optional<Argb> seed2;
    Settings settings;
    bool print_tsv = false;

    for (int i = 1; i < argc; ++i) {
      const std::string_view a(argv[i]);
      if (a == "--help" || a == "-h") {
        usage();
        return 0;
      } else if (a == "--audit") {
        settings.scope = Scope::Audit;
      } else if (a == "--non-conservative") {
        settings.preserve_conforming = false;
      } else if (a == "--overlay-tile") {
        settings.include_overlay_tile = true;
      } else if (a == "--no-alternate") {
        settings.include_alternate = false;
      } else if (a == "--tsv") {
        print_tsv = true;
      } else {
        if (i + 1 >= argc) throw std::invalid_argument("missing value for " + std::string(a));
        const std::string_view v(argv[++i]);
        if (a == "--variant") variant = parse_variant(v);
        else if (a == "--mode") {
          if (v == "light") dark = false;
          else if (v == "dark") dark = true;
          else throw std::invalid_argument("invalid mode: " + std::string(v));
        } else if (a == "--contrast") contrast = parse_double(v, "contrast");
        else if (a == "--seed1" || a == "--seed") seed1 = parse_hex(v);
        else if (a == "--seed2") seed2 = parse_hex(v);
        else if (a == "--text-threshold") settings.text_threshold = parse_double(v, "text-threshold");
        else if (a == "--decoration-threshold")
          settings.decoration_threshold = parse_double(v, "decoration-threshold");
        else if (a == "--surface-threshold")
          settings.surface_threshold = parse_double(v, "surface-threshold");
        else throw std::invalid_argument("unknown option: " + std::string(a));
      }
    }

    if (!seed1) {
      usage();
      return 2;
    }

    const SpecVersion spec =
        (variant == Variant::Cmf) ? SpecVersion::Spec2026 : SpecVersion::Spec2025;
    const Hct h1 = hct_from_argb(*seed1);
    const auto h2 = seed2 ? std::optional<Hct>{hct_from_argb(*seed2)} : std::nullopt;
    const RoleSet main_rs = resolve_roles(variant, h1, h2, dark, Platform::Phone, spec, contrast);
    const RoleSet opp_rs = resolve_roles(variant, h1, h2, !dark, Platform::Phone, spec, contrast);
    const KdeSchemeReport report = refine_kde_scheme(main_rs, opp_rs, settings);

    if (print_tsv) {
      std::cout << to_tsv(report);
    } else {
      const auto& sm = report.summary;
      std::cout << std::fixed << std::setprecision(2)
                << "variant=" << variant_name(variant) << " mode=" << (dark ? "dark" : "light")
                << " total=" << sm.total << " evaluated=" << sm.evaluated
                << " initial_insufficient=" << sm.initial_insufficient
                << " pass_unchanged=" << sm.pass_unchanged
                << " pass_refined=" << sm.pass_refined << " unsat=" << sm.unsat
                << " not_evaluated=" << sm.not_evaluated
                << " avg_dE=" << sm.avg_delta_oklab_refined
                << " max_dE=" << sm.max_delta_oklab_refined << '\n';
    }
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "prism-rmcc-cli error: " << e.what() << '\n';
    return 2;
  }
}
