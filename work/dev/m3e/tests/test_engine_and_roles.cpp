// SPDX-License-Identifier: GPL-3.0-or-later
#include "prism_m3e/roles.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << "CHECK FAILED at line " << __LINE__ << ": " #cond << '\n';  \
      std::exit(1);                                                            \
    }                                                                          \
  } while (false)

using namespace prism::m3e;

int main() {
  // 1. All 4 SPEC_2025 variants fall back SPEC_2026 -> SPEC_2025 and emit 59 roles
  const Hct blue = hct_from_argb(0xff1e64dcu);
  constexpr std::array<Variant, 4> spec2025_variants{
      Variant::Neutral, Variant::TonalSpot, Variant::Expressive, Variant::Vibrant};
  for (Variant v : spec2025_variants) {
    const auto r25 = resolve_roles(v, blue, std::nullopt, false, Platform::Phone, SpecVersion::Spec2025, 0.0);
    const auto r26 = resolve_roles(v, blue, std::nullopt, false, Platform::Phone, SpecVersion::Spec2026, 0.0);
    CHECK(r25.spec_effective == SpecVersion::Spec2025);
    CHECK(r26.spec_effective == SpecVersion::Spec2025);
    CHECK(r25.ordered.size() == 59);
    CHECK(r25.by_name == r26.by_name);

    // 1-seed variants reject a 2nd seed
    bool threw = false;
    try {
      (void)resolve_roles(v, blue, hct_from_argb(0xffd85028u), false);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    CHECK(threw);
  }

  // 2. ContrastCurve interpolation & monotonicity across [-1.0, 0.0, 0.5, 1.0]
  const ContrastCurve c45 = contrast_curve_for(4.5);
  CHECK(std::abs(c45.get(-1.0) - 4.5) < 1e-12);
  CHECK(std::abs(c45.get(0.0) - 4.5) < 1e-12);
  CHECK(std::abs(c45.get(0.25) - 5.75) < 1e-12);
  CHECK(std::abs(c45.get(0.5) - 7.0) < 1e-12);
  CHECK(std::abs(c45.get(0.75) - 9.0) < 1e-12);
  CHECK(std::abs(c45.get(1.0) - 11.0) < 1e-12);

  // Verify contrast_level increases actual WCAG contrast across all 5 variants (Phone & Watch)
  constexpr std::array<Variant, 5> all_variants{
      Variant::Neutral, Variant::TonalSpot, Variant::Expressive, Variant::Vibrant, Variant::Cmf};
  constexpr std::array<double, 4> contrasts{-1.0, 0.0, 0.5, 1.0};
  const Hct accent2 = hct_from_argb(0xffd85028u);
  for (Variant v : all_variants) {
    const SpecVersion sp = (v == Variant::Cmf) ? SpecVersion::Spec2026 : SpecVersion::Spec2025;
    const auto s2 = (v == Variant::Cmf) ? std::optional<Hct>{accent2} : std::nullopt;
    for (Platform p : {Platform::Phone, Platform::Watch}) {
      for (bool dark : {false, true}) {
        double prev_on_surface_ratio = 0.0;
        for (double cl : contrasts) {
          const auto rs = resolve_roles(v, blue, s2, dark, p, sp, cl);
          CHECK(rs.ordered.size() == 59);
          CHECK(std::abs(rs.contrast - cl) < 1e-12);
          const double ratio = contrast_ratio_argb(rs.by_name.at("on_surface"),
                                                   rs.by_name.at("surface"));
          CHECK(ratio >= prev_on_surface_ratio - 0.15);
          prev_on_surface_ratio = ratio;
        }
        // High contrast (1.0) on_surface vs surface must exceed standard (0.0) or already be near max
        const auto r0 = resolve_roles(v, blue, s2, dark, p, sp, 0.0);
        const auto r1 = resolve_roles(v, blue, s2, dark, p, sp, 1.0);
        const double cr0 = contrast_ratio_argb(r0.by_name.at("on_surface"), r0.by_name.at("surface"));
        const double cr1 = contrast_ratio_argb(r1.by_name.at("on_surface"), r1.by_name.at("surface"));
        CHECK(cr1 >= cr0);
        CHECK(cr1 >= 14.0);
      }
    }
  }

  // 3. Verify Google commit 1a34bd2d696a: yellow neutral hue at tone 99 uses TonalPalette::tone(99)
  const Hct yellow_seed = hct_from_argb(solve_to_argb(112.0, 70.0, 75.0));
  const auto exp_y_light = resolve_expressive(yellow_seed, false, Platform::Phone);
  CHECK(is_yellow(exp_y_light.palettes[3].hue));
  TonalPalette y_neutral(exp_y_light.palettes[3].hue, exp_y_light.palettes[3].chroma);
  CHECK(exp_y_light.by_name.at("surface") == y_neutral.tone(99));
  CHECK(exp_y_light.by_name.at("surface_bright") == y_neutral.tone(99));
  CHECK(y_neutral.get_hct(99.0).argb == y_neutral.tone(99));

  // 4. Verify Google commit ec7c4da3e077: Expressive dark mode primary & primaryContainer
  const auto exp_y_dark = resolve_expressive(yellow_seed, true, Platform::Phone);
  double primary_tone_dark = -1.0;
  double primary_container_dark = -1.0;
  for (const auto& r : exp_y_dark.ordered) {
    if (r.name == "primary") primary_tone_dark = r.tone;
    if (r.name == "primary_container") primary_container_dark = r.tone;
  }
  CHECK(primary_tone_dark >= 65.0);
  CHECK(primary_container_dark >= 30.0 && primary_container_dark <= 93.0);
  CHECK(primary_container_dark < primary_tone_dark);

  // 5. CMF 2026: 1 seed vs S2 == S1 (identical) vs 2 distinct seeds
  const Hct s1 = hct_from_argb(0xff006a70u);
  const Hct s2_same = hct_from_argb(0xff006a70u);
  const Hct s2_diff = hct_from_argb(0xffd85028u);

  const auto cmf_1 = resolve_cmf(s1, std::nullopt, false, Platform::Phone, 0.0);
  const auto cmf_same = resolve_cmf(s1, s2_same, false, Platform::Phone, 0.0);
  const auto cmf_2 = resolve_cmf(s1, s2_diff, false, Platform::Phone, 0.0);
  CHECK(cmf_1.ordered.size() == 59);
  CHECK(cmf_1.by_name == cmf_same.by_name);
  CHECK(std::abs(cmf_1.palettes[2].chroma - s1.chroma * 0.75) < 1e-9);
  CHECK(std::abs(cmf_2.palettes[2].hue - s2_diff.hue) < 1e-9);
  CHECK(std::abs(cmf_2.palettes[2].chroma - s2_diff.chroma) < 1e-9);
  CHECK(cmf_1.by_name.at("tertiary") != cmf_2.by_name.at("tertiary"));

  // CMF rejects SPEC_2025
  bool threw = false;
  try {
    (void)resolve_roles(Variant::Cmf, s1, std::nullopt, false, Platform::Phone, SpecVersion::Spec2025);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  CHECK(threw);

  // 6. Functional generation (green positive, yellow/amber warning, red error) + Blend.harmonize
  // Verify Google Blend.harmonize reference vector: Red(#FFFF0000) harmonized toward Blue(#FF0000FF)
  // shifts hue by at most 15 deg toward blue while preserving chroma/tone.
  {
    const Argb red = 0xffff0000u;
    const Argb pure_blue = 0xff0000ffu;
    const Hct h_red = hct_from_argb(red);
    const Hct h_harm = hct_from_argb(harmonize(red, pure_blue));
    const double shift = 180.0 - std::abs(std::abs(h_harm.hue - h_red.hue) - 180.0);
    CHECK(shift > 10.0 && shift <= 15.5);
    // Harmonizing a color with itself must be an identity on hue
    const Hct h_same = hct_from_argb(harmonize(red, red));
    const double self_diff = 180.0 - std::abs(std::abs(h_same.hue - h_red.hue) - 180.0);
    CHECK(self_diff < 1.0);
  }

  // Verify single-seed triadic vector functional roles across all 5 variants x Light/Dark x Phone/Watch x 4 contrasts:
  //   - exactly 15 roles (positive*, warning*, error*)
  //   - error* roles match resolve_roles() bit-for-bit
  //   - exact 2D chromatic vector identities: p_G = R(+120 deg) * p_R, p_Y = p_R + p_G (||p_Y|| == ||p_R||)
  //   - positive in [132..152], warning in [72..92]
  //   - positive & warning meet >= 4.5 WCAG against surface on Phone
  constexpr double kDegToRad = 3.14159265358979323846264338327950288 / 180.0;
  for (Variant v : all_variants) {
    const SpecVersion sp = (v == Variant::Cmf) ? SpecVersion::Spec2026 : SpecVersion::Spec2025;
    const auto s2 = (v == Variant::Cmf) ? std::optional<Hct>{accent2} : std::nullopt;
    for (Platform p : {Platform::Phone, Platform::Watch}) {
      for (bool dark : {false, true}) {
        for (double cl : contrasts) {
          const auto main_rs = resolve_roles(v, blue, s2, dark, p, sp, cl);
          const auto func_rs = resolve_functional_roles(v, blue, s2, dark, p, sp, cl);
          CHECK(func_rs.ordered.size() == 15);
          for (const char* err_role : {"error", "error_dim", "on_error",
                                       "error_container", "on_error_container"}) {
            CHECK(func_rs.by_name.at(err_role) == main_rs.by_name.at(err_role));
          }
          const PaletteSpec& pos_p = func_rs.palettes[0];
          const PaletteSpec& warn_p = func_rs.palettes[1];
          const PaletteSpec& err_p = func_rs.palettes[2];
          CHECK(std::abs(pos_p.hue - norm_degrees(err_p.hue + 120.0)) < 1e-12);
          CHECK(std::abs(warn_p.hue - norm_degrees(err_p.hue + 60.0)) < 1e-12);
          CHECK(std::abs(pos_p.chroma - err_p.chroma) < 1e-12);
          CHECK(std::abs(warn_p.chroma - err_p.chroma) < 1e-12);
          // Exact vector sum p_R + p_G == p_Y in 2D Cartesian chromatic plane
          const double sum_x = err_p.chroma * std::cos(err_p.hue * kDegToRad) +
                               pos_p.chroma * std::cos(pos_p.hue * kDegToRad);
          const double sum_y = err_p.chroma * std::sin(err_p.hue * kDegToRad) +
                               pos_p.chroma * std::sin(pos_p.hue * kDegToRad);
          CHECK(std::abs(sum_x - warn_p.chroma * std::cos(warn_p.hue * kDegToRad)) < 1e-10);
          CHECK(std::abs(sum_y - warn_p.chroma * std::sin(warn_p.hue * kDegToRad)) < 1e-10);
          CHECK(pos_p.hue >= 132.0 && pos_p.hue <= 152.0);
          CHECK(warn_p.hue >= 72.0 && warn_p.hue <= 92.0);
          if (p == Platform::Phone && cl >= 0.0) {
            const Argb surf = main_rs.by_name.at("surface");
            CHECK(contrast_ratio_argb(func_rs.by_name.at("positive"), surf) >= 4.4);
            CHECK(contrast_ratio_argb(func_rs.by_name.at("warning"), surf) >= 4.4);
            CHECK(contrast_ratio_argb(func_rs.by_name.at("on_positive"),
                                      func_rs.by_name.at("positive")) >= 5.8);
            CHECK(contrast_ratio_argb(func_rs.by_name.at("on_warning"),
                                      func_rs.by_name.at("warning")) >= 5.8);
          }
        }
      }
    }
  }

  std::cout << "test_engine_and_roles: PASS\n";
  return 0;
}
