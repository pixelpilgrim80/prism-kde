// SPDX-License-Identifier: GPL-3.0-or-later
// Unified 59-role dynamic resolvers for all 5 modern Material 3 Expressive variants:
//   - SPEC_2025: Neutral, TonalSpot, Expressive, Vibrant (1 seed)
//   - SPEC_2026: Cmf (1 or 2 seeds)
// Full contrastLevel [-1.0, +1.0] via ContrastCurve, Phone & Watch platforms.
// Adapted from Google Material Color Utilities (Apache-2.0) main @ e7dd2e6b54aa
// (including 1a34bd2d696a yellow tone 99 and ec7c4da3e077 Expressive dark).
#include "prism_m3e/roles.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace prism::m3e {
namespace {

enum class Polarity {
  Darker,
  Lighter,
  RelativeDarker,
  RelativeLighter,
};

enum class DeltaConstraint {
  Exact,
  Nearer,
  Farther,
};

bool prefers_light_foreground(double tone) noexcept {
  return std::llround(tone) < 60;
}

double find_best_tone_for_chroma(double hue, double chroma, double start_tone, bool decreasing) {
  double tone = start_tone;
  double answer = tone;
  double best_chroma = hct_from_argb(solve_to_argb(hue, chroma, answer)).chroma;
  while (best_chroma < chroma) {
    if (tone < 0.0 || tone > 100.0) break;
    tone += decreasing ? -1.0 : 1.0;
    const double candidate = hct_from_argb(solve_to_argb(hue, chroma, tone)).chroma;
    if (best_chroma < candidate) {
      best_chroma = candidate;
      answer = tone;
    }
  }
  return answer;
}

double t_max_c(const PaletteSpec& palette,
               double lo = 0.0,
               double hi = 100.0,
               double chroma_multiplier = 1.0) {
  return std::clamp(
      find_best_tone_for_chroma(palette.hue, palette.chroma * chroma_multiplier, 100.0, true),
      lo, hi);
}

double t_min_c(const PaletteSpec& palette, double lo = 0.0, double hi = 100.0) {
  return std::clamp(find_best_tone_for_chroma(palette.hue, palette.chroma, 0.0, false), lo, hi);
}

bool is_close_to_chroma(double observed, double target) noexcept {
  return std::abs(observed - target) < 0.4;
}

double find_desired_chroma_by_tone(double hue,
                                   double chroma,
                                   double starting_tone,
                                   double ending_tone) {
  if (ending_tone == starting_tone) return starting_tone;
  double answer = starting_tone;
  double potential = answer;
  double closest = hct_from_argb(solve_to_argb(hue, chroma, starting_tone)).chroma;
  if (closest < chroma && !is_close_to_chroma(closest, chroma)) {
    while (closest < chroma) {
      potential += (ending_tone < starting_tone) ? -1.0 : 1.0;
      if ((potential < ending_tone && ending_tone < starting_tone) ||
          (potential > ending_tone && ending_tone > starting_tone)) {
        return answer;
      }
      const double candidate = hct_from_argb(solve_to_argb(hue, chroma, potential)).chroma;
      if (is_close_to_chroma(candidate, chroma)) return potential;
      if (std::abs(candidate - chroma) < std::abs(closest - chroma)) {
        closest = candidate;
        answer = potential;
      }
    }
  }
  return answer;
}

double watch_main_tone(const PaletteSpec& palette, double max_tone) {
  return find_desired_chroma_by_tone(palette.hue, palette.chroma, max_tone,
                                     foreground_tone(25.0, 7.0));
}

double watch_dim_tone(const PaletteSpec& palette, double max_tone) {
  const double initial = std::min(watch_main_tone(palette, max_tone) - 5.0, max_tone);
  return find_desired_chroma_by_tone(palette.hue, palette.chroma, initial,
                                     foreground_tone(25.0, 4.5));
}

double watch_container_tone(const PaletteSpec& palette, double max_tone) {
  const double initial = std::min(watch_dim_tone(palette, max_tone) - 5.0, max_tone);
  return find_desired_chroma_by_tone(palette.hue, palette.chroma, initial,
                                     foreground_tone(0.0, 7.0));
}

double clamp_phone_bg(double tone) noexcept {
  return tone >= 57.0 ? std::clamp(tone, 65.0, 100.0) : std::clamp(tone, 0.0, 49.0);
}

// ColorSpec2025.getTone — Case 0 (toneDeltaPair != null).
double solve_tone_delta(double self_initial,
                        double ref_tone,
                        double delta,
                        Polarity polarity,
                        DeltaConstraint constraint,
                        bool am_role_a,
                        bool dark,
                        double contrast_level,
                        Platform platform,
                        bool is_background,
                        bool is_fixed_dim,
                        std::optional<double> bg_tone,
                        std::optional<ContrastCurve> curve) noexcept {
  const double abs_delta =
      (polarity == Polarity::Darker ||
       (polarity == Polarity::RelativeLighter && dark) ||
       (polarity == Polarity::RelativeDarker && !dark))
          ? -delta
          : delta;
  const double rel_delta = abs_delta * (am_role_a ? 1.0 : -1.0);
  double tone = self_initial;
  switch (constraint) {
    case DeltaConstraint::Exact:
      tone = std::clamp(ref_tone + rel_delta, 0.0, 100.0);
      break;
    case DeltaConstraint::Nearer:
      if (rel_delta > 0.0)
        tone = std::clamp(std::clamp(tone, ref_tone, ref_tone + rel_delta), 0.0, 100.0);
      else
        tone = std::clamp(std::clamp(tone, ref_tone + rel_delta, ref_tone), 0.0, 100.0);
      break;
    case DeltaConstraint::Farther:
      if (rel_delta > 0.0)
        tone = std::clamp(tone, std::min(ref_tone + rel_delta, 100.0), 100.0);
      else
        tone = std::clamp(tone, 0.0, std::max(0.0, ref_tone + rel_delta));
      break;
  }
  if (bg_tone && curve) {
    const double desired = curve->get(contrast_level);
    if (!(contrast_ratio_tones(*bg_tone, tone) >= desired && contrast_level >= 0.0)) {
      tone = foreground_tone(*bg_tone, desired);
    }
  }
  if (platform == Platform::Phone && is_background && !is_fixed_dim) {
    tone = clamp_phone_bg(tone);
  }
  return tone;
}

// ColorSpec2025.getTone — Case 1 (single background) & Case 2 (dual backgrounds).
double solve_tone_contrast(double initial,
                           double contrast_level,
                           Platform platform,
                           bool is_background,
                           bool is_fixed_dim,
                           std::optional<double> bg_tone,
                           std::optional<double> second_bg_tone,
                           std::optional<ContrastCurve> curve) noexcept {
  if (!bg_tone || !curve) return initial;
  const double desired = curve->get(contrast_level);
  double answer = (contrast_ratio_tones(*bg_tone, initial) >= desired && contrast_level >= 0.0)
                      ? initial
                      : foreground_tone(*bg_tone, desired);
  if (platform == Platform::Phone && is_background && !is_fixed_dim) {
    answer = clamp_phone_bg(answer);
  } else if (platform == Platform::Watch && is_background && answer >= 50.0 && answer < 60.0) {
    answer = contrast_ratio_tones(49.0, *bg_tone) >= desired ? 49.0 : 60.0;
  }
  if (!second_bg_tone) return answer;

  // Case 2: dual backgrounds (Watch fixed foregrounds).
  const double upper = std::max(*bg_tone, *second_bg_tone);
  const double lower = std::min(*bg_tone, *second_bg_tone);
  if (contrast_ratio_tones(upper, answer) >= desired &&
      contrast_ratio_tones(lower, answer) >= desired) {
    return answer;
  }
  const auto light_opt = contrast_lighter(upper, desired);
  const auto dark_opt = contrast_darker(lower, desired);
  const bool prefer_light =
      prefers_light_foreground(*bg_tone) || prefers_light_foreground(*second_bg_tone);
  if (prefer_light) return light_opt.value_or(100.0);
  if (light_opt && !dark_opt) return *light_opt;
  return dark_opt.value_or(0.0);
}

double container_from_seed(double tone, double lower) noexcept {
  return tone > 55.0 ? std::clamp(tone, 61.0, 90.0) : std::clamp(tone, lower, 49.0);
}

Argb resolve_color(const PaletteSpec& palette, double tone, double multiplier) {
  const double chroma = palette.chroma * multiplier;
  // Google commit 1a34bd2d696a: yellow hues at exact tone 99 use TonalPalette.tone(99).
  if (tone == 99.0 && is_yellow(palette.hue)) {
    return TonalPalette(palette.hue, chroma).tone(99);
  }
  return solve_to_argb(palette.hue, chroma, tone);
}

void push_role(RoleSet& out,
               std::string name,
               const PaletteSpec& palette,
               double tone,
               double multiplier = 1.0) {
  const Argb argb = resolve_color(palette, tone, multiplier);
  out.by_name[name] = argb;
  out.ordered.push_back({std::move(name), palette.family, tone, multiplier, argb});
}

void validate_contrast(double contrast_level) {
  if (!std::isfinite(contrast_level))
    throw std::invalid_argument("contrast_level must be finite");
}

}  // namespace

double contrast_ratio_tones(double tone_a, double tone_b) noexcept {
  const double y1 = y_from_lstar(tone_a);
  const double y2 = y_from_lstar(tone_b);
  return (std::max(y1, y2) + 5.0) / (std::min(y1, y2) + 5.0);
}

double contrast_ratio_argb(Argb a, Argb b) noexcept {
  const auto lum = [](Argb c) {
    return (0.2126 * linear_channel(red(c)) + 0.7152 * linear_channel(green(c)) +
            0.0722 * linear_channel(blue(c))) /
           100.0;
  };
  const double l1 = lum(a);
  const double l2 = lum(b);
  return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}

std::optional<double> contrast_lighter(double tone, double ratio) noexcept {
  if (tone < 0.0 || tone > 100.0) return std::nullopt;
  const double dark_y = y_from_lstar(tone);
  const double light_y = ratio * (dark_y + 5.0) - 5.0;
  if (light_y < 0.0 || light_y > 100.0) return std::nullopt;
  const double real_contrast = (std::max(light_y, dark_y) + 5.0) / (std::min(light_y, dark_y) + 5.0);
  if (real_contrast < ratio && std::abs(real_contrast - ratio) > 0.04) return std::nullopt;
  const double ret = (116.0 * lab_f(light_y / 100.0) - 16.0) + 0.4;
  if (ret < 0.0 || ret > 100.0) return std::nullopt;
  return ret;
}

std::optional<double> contrast_darker(double tone, double ratio) noexcept {
  if (tone < 0.0 || tone > 100.0) return std::nullopt;
  const double light_y = y_from_lstar(tone);
  const double dark_y = (light_y + 5.0) / ratio - 5.0;
  if (dark_y < 0.0 || dark_y > 100.0) return std::nullopt;
  const double real_contrast = (std::max(light_y, dark_y) + 5.0) / (std::min(light_y, dark_y) + 5.0);
  if (real_contrast < ratio && std::abs(real_contrast - ratio) > 0.04) return std::nullopt;
  const double ret = (116.0 * lab_f(dark_y / 100.0) - 16.0) - 0.4;
  if (ret < 0.0 || ret > 100.0) return std::nullopt;
  return ret;
}

double foreground_tone(double bg_tone, double requested_ratio) noexcept {
  const double light = contrast_lighter(bg_tone, requested_ratio).value_or(100.0);
  const double dark = contrast_darker(bg_tone, requested_ratio).value_or(0.0);
  const double light_ratio = contrast_ratio_tones(light, bg_tone);
  const double dark_ratio = contrast_ratio_tones(dark, bg_tone);
  if (prefers_light_foreground(bg_tone)) {
    const bool negligible = std::abs(light_ratio - dark_ratio) < 0.1 &&
                            light_ratio < requested_ratio && dark_ratio < requested_ratio;
    return (light_ratio >= requested_ratio || light_ratio >= dark_ratio || negligible) ? light
                                                                                       : dark;
  }
  return (dark_ratio >= requested_ratio || dark_ratio >= light_ratio) ? dark : light;
}

double foreground_tone(double bg_tone, double requested_ratio, double initial_tone) noexcept {
  if (contrast_ratio_tones(bg_tone, initial_tone) >= requested_ratio) return initial_tone;
  return foreground_tone(bg_tone, requested_ratio);
}

ContrastCurve contrast_curve_for(double default_contrast) noexcept {
  if (default_contrast == 1.5) return {1.5, 1.5, 3.0, 5.5};
  if (default_contrast == 3.0) return {3.0, 3.0, 4.5, 7.0};
  if (default_contrast == 4.5) return {4.5, 4.5, 7.0, 11.0};
  if (default_contrast == 6.0) return {6.0, 6.0, 7.0, 11.0};
  if (default_contrast == 7.0) return {7.0, 7.0, 11.0, 21.0};
  if (default_contrast == 9.0) return {9.0, 9.0, 11.0, 21.0};
  if (default_contrast == 11.0) return {11.0, 11.0, 21.0, 21.0};
  if (default_contrast == 21.0) return {21.0, 21.0, 21.0, 21.0};
  return {default_contrast, default_contrast, 7.0, 21.0};
}

RoleSet resolve_spec2025(Variant variant,
                         const Hct& seed,
                         bool dark,
                         double contrast_level,
                         Platform platform,
                         SpecVersion requested) {
  validate_contrast(contrast_level);
  if (variant == Variant::Cmf)
    throw std::invalid_argument("CMF uses resolve_cmf (SPEC_2026), not resolve_spec2025");

  RoleSet out;
  out.variant = variant;
  out.spec_requested = requested;
  out.spec_effective = effective_spec(variant, requested);
  out.platform = platform;
  out.dark = dark;
  out.contrast = contrast_level;
  out.seed1 = seed.argb;
  out.palettes = spec2025_palettes(variant, seed, dark, platform);
  out.ordered.reserve(64);

  const auto& [primary, secondary, tertiary, neutral, neutral_variant, error] = out.palettes;
  const bool phone = platform == Platform::Phone;
  const bool yellow = is_yellow(neutral.hue);

  for (const auto& palette : out.palettes) {
    const auto key = TonalPalette(palette.hue, palette.chroma).key();
    push_role(out, std::string(palette.family) + "_palette_key_color", palette, key.tone);
  }

  // Surface tones & chroma multipliers (ColorSpec2025.kt)
  const auto dim_bright_mult = [&]() -> double {
    switch (variant) {
      case Variant::Neutral: return 2.5;
      case Variant::TonalSpot: return 1.7;
      case Variant::Expressive: return yellow ? 2.7 : 1.75;
      case Variant::Vibrant: return 1.36;
      case Variant::Cmf: return 1.0;
    }
    return 1.0;
  };
  const auto container_low_mult = [&]() -> double {
    if (!phone) return 1.0;
    switch (variant) {
      case Variant::Neutral: return 1.3;
      case Variant::TonalSpot: return 1.25;
      case Variant::Expressive: return yellow ? 1.3 : 1.15;
      case Variant::Vibrant: return 1.08;
      case Variant::Cmf: return 1.0;
    }
    return 1.0;
  };
  const auto container_mult = [&]() -> double {
    if (!phone) return 1.0;
    switch (variant) {
      case Variant::Neutral: return 1.6;
      case Variant::TonalSpot: return 1.4;
      case Variant::Expressive: return yellow ? 1.6 : 1.3;
      case Variant::Vibrant: return 1.15;
      case Variant::Cmf: return 1.0;
    }
    return 1.0;
  };
  const auto container_high_mult = [&]() -> double {
    if (!phone) return 1.0;
    switch (variant) {
      case Variant::Neutral: return 1.9;
      case Variant::TonalSpot: return 1.5;
      case Variant::Expressive: return yellow ? 1.95 : 1.45;
      case Variant::Vibrant: return 1.22;
      case Variant::Cmf: return 1.0;
    }
    return 1.0;
  };
  const auto container_highest_mult = [&]() -> double {
    switch (variant) {
      case Variant::Neutral: return 2.2;
      case Variant::TonalSpot: return 1.7;
      case Variant::Expressive: return yellow ? 2.3 : 1.6;
      case Variant::Vibrant: return 1.29;
      case Variant::Cmf: return 1.0;
    }
    return 1.0;
  };
  const auto fg_neutral_mult = [&]() -> double {
    if (!phone) return 1.0;
    switch (variant) {
      case Variant::Neutral: return 2.2;
      case Variant::TonalSpot: return 1.7;
      case Variant::Expressive: return yellow ? (dark ? 3.0 : 2.3) : 1.6;
      case Variant::Vibrant: return 1.0;
      case Variant::Cmf: return 1.0;
    }
    return 1.0;
  };

  const double surface = phone
                             ? (dark ? 4.0 : yellow ? 99.0 : (variant == Variant::Vibrant ? 97.0 : 98.0))
                             : 0.0;
  const double dim = (dark || !phone)
                         ? 4.0
                         : (yellow ? 90.0 : (variant == Variant::Vibrant ? 85.0 : 87.0));
  const double bright = (dark || !phone)
                            ? 18.0
                            : (yellow ? 99.0 : (variant == Variant::Vibrant ? 97.0 : 98.0));
  const double c_lowest = (dark || !phone) ? 0.0 : 100.0;
  const double c_low = phone
                           ? (dark ? 6.0 : yellow ? 98.0 : (variant == Variant::Vibrant ? 95.0 : 96.0))
                           : 15.0;
  const double c_mid = phone
                           ? (dark ? 9.0 : yellow ? 96.0 : (variant == Variant::Vibrant ? 92.0 : 94.0))
                           : 20.0;
  const double c_high = phone
                            ? (dark ? 12.0 : yellow ? 94.0 : (variant == Variant::Vibrant ? 90.0 : 92.0))
                            : 25.0;
  const double c_highest = (dark || !phone)
                               ? 15.0
                               : (yellow ? 92.0 : (variant == Variant::Vibrant ? 88.0 : 90.0));
  const double highest = phone ? (dark ? bright : dim) : c_high;
  const double inverse = (dark || !phone) ? 98.0 : 4.0;

  const ContrastCurve on_surface_curve =
      phone ? contrast_curve_for(dark ? 11.0 : 9.0) : ContrastCurve{4.5, 9.0, 11.0, 21.0};
  const double on_surface_initial =
      (phone && variant == Variant::Vibrant) ? t_max_c(neutral, 0.0, 100.0, 1.1) : highest;
  const double on_surface_tone = solve_tone_contrast(
      on_surface_initial, contrast_level, platform, false, false, highest, std::nullopt,
      on_surface_curve);
  const double on_bg_tone = solve_tone_contrast(
      phone ? on_surface_tone : 100.0, contrast_level, platform, false, false, highest,
      std::nullopt, on_surface_curve);

  const PaletteSpec& watch_nv = phone ? neutral : neutral_variant;
  const double on_surface_variant_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt,
      phone ? contrast_curve_for(dark ? 6.0 : 4.5) : ContrastCurve{3.0, 7.0, 7.0, 11.0});
  const double outline_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt,
      phone ? contrast_curve_for(3.0) : ContrastCurve{1.5, 4.5, 4.5, 7.0});
  const double outline_variant_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt,
      phone ? contrast_curve_for(1.5) : ContrastCurve{1.0, 3.0, 3.0, 4.5});
  const double inverse_on_surface_tone = solve_tone_contrast(
      inverse, contrast_level, platform, false, false, inverse, std::nullopt,
      contrast_curve_for(7.0));
  const double inverse_primary_tone = solve_tone_contrast(
      t_max_c(primary), contrast_level, platform, false, false, inverse, std::nullopt,
      contrast_curve_for(phone ? 6.0 : 7.0));

  const double fg_mult = fg_neutral_mult();
  push_role(out, "background", neutral, surface);
  push_role(out, "on_background", neutral, on_bg_tone, fg_mult);
  push_role(out, "surface", neutral, surface);
  push_role(out, "surface_dim", neutral, dim, (!dark && phone) ? dim_bright_mult() : 1.0);
  push_role(out, "surface_bright", neutral, bright, (dark || !phone) ? dim_bright_mult() : 1.0);
  push_role(out, "surface_container_lowest", neutral, c_lowest);
  push_role(out, "surface_container_low", neutral, c_low, container_low_mult());
  push_role(out, "surface_container", neutral, c_mid, container_mult());
  push_role(out, "surface_container_high", neutral, c_high, container_high_mult());
  push_role(out, "surface_container_highest", neutral, c_highest, container_highest_mult());
  push_role(out, "surface_variant", neutral, c_highest, container_highest_mult());
  push_role(out, "on_surface", neutral, on_surface_tone, fg_mult);
  push_role(out, "on_surface_variant", watch_nv, on_surface_variant_tone, fg_mult);
  push_role(out, "outline", watch_nv, outline_tone, fg_mult);
  push_role(out, "outline_variant", watch_nv, outline_variant_tone, fg_mult);
  push_role(out, "inverse_surface", neutral, inverse);
  push_role(out, "inverse_on_surface", neutral, inverse_on_surface_tone);
  push_role(out, "shadow", neutral, 0.0);
  push_role(out, "scrim", neutral, 0.0);
  push_role(out, "inverse_primary", primary, inverse_primary_tone);

  const std::optional<ContrastCurve> phone_container_curve =
      contrast_level > 0.0 ? std::optional<ContrastCurve>{contrast_curve_for(1.5)} : std::nullopt;
  const ContrastCurve watch_container_curve{1.0, 1.0, 3.0, 4.5};
  const ContrastCurve watch_dim_curve{4.5, 4.5, 4.5, 4.5};
  const ContrastCurve watch_fixed_curve{7.0, 7.0, 7.0, 7.0};

  // Emit one accent family (primary / secondary / tertiary / error)
  struct AccentInputs {
    const PaletteSpec& palette;
    double main_initial;
    double dim_initial;
    double container_initial;
    bool watch_dim_has_delta;      // true only for error on Watch
    bool watch_container_has_delta; // true for primary, secondary, error; false for tertiary
    ContrastCurve watch_main_curve;
    ContrastCurve watch_on_main_curve;
    ContrastCurve phone_on_container_curve;
    bool has_fixed;
    double phone_fixed_initial;
    double watch_fixed_initial;
    double watch_fixed_dim_initial;
  };

  const auto emit_accent = [&](const AccentInputs& a) {
    const std::string name(a.palette.family);
    double main_tone = 0.0;
    double dim_tone = 0.0;
    double container_tone = 0.0;

    if (phone) {
      container_tone = solve_tone_contrast(a.container_initial, contrast_level, platform, true,
                                           false, highest, std::nullopt, phone_container_curve);
      main_tone = solve_tone_delta(a.main_initial, container_tone, 5.0, Polarity::RelativeLighter,
                                   DeltaConstraint::Farther, false, dark, contrast_level, platform,
                                   true, false, highest, contrast_curve_for(4.5));
      dim_tone = solve_tone_delta(a.dim_initial, main_tone, 5.0, Polarity::Darker,
                                  DeltaConstraint::Farther, true, dark, contrast_level, platform,
                                  true, false, c_high, contrast_curve_for(4.5));
    } else {
      main_tone = solve_tone_contrast(a.main_initial, contrast_level, platform, true, false, c_high,
                                      std::nullopt, a.watch_main_curve);
      if (a.watch_dim_has_delta) {
        dim_tone = solve_tone_delta(a.dim_initial, main_tone, 5.0, Polarity::Darker,
                                    DeltaConstraint::Farther, true, dark, contrast_level, platform,
                                    true, false, c_high, contrast_curve_for(4.5));
      } else {
        dim_tone = solve_tone_contrast(a.dim_initial, contrast_level, platform, true, false, c_high,
                                       std::nullopt, watch_dim_curve);
      }
      if (a.watch_container_has_delta) {
        container_tone = solve_tone_delta(a.container_initial, dim_tone, 10.0, Polarity::Darker,
                                          DeltaConstraint::Farther, true, dark, contrast_level,
                                          platform, true, false, c_high, watch_container_curve);
      } else {
        container_tone = solve_tone_contrast(a.container_initial, contrast_level, platform, true,
                                             false, c_high, std::nullopt, watch_container_curve);
      }
    }

    const double on_bg = phone ? main_tone : dim_tone;
    const double on_main_tone = solve_tone_contrast(
        on_bg, contrast_level, platform, false, false, on_bg, std::nullopt,
        phone ? contrast_curve_for(6.0) : a.watch_on_main_curve);
    const double on_container_tone = solve_tone_contrast(
        container_tone, contrast_level, platform, false, false, container_tone, std::nullopt,
        phone ? a.phone_on_container_curve : ContrastCurve{3.0, 7.0, 7.0, 11.0});

    push_role(out, name, a.palette, main_tone);
    push_role(out, name + "_dim", a.palette, dim_tone);
    if (name == "primary") push_role(out, "surface_tint", a.palette, main_tone);
    push_role(out, "on_" + name, a.palette, on_main_tone);
    push_role(out, name + "_container", a.palette, container_tone);
    push_role(out, "on_" + name + "_container", a.palette, on_container_tone);

    if (!a.has_fixed) return;

    double fixed_tone = 0.0;
    double fixed_dim_tone = 0.0;
    if (phone) {
      fixed_tone = solve_tone_contrast(a.phone_fixed_initial, contrast_level, platform, true, false,
                                       highest, std::nullopt, phone_container_curve);
      fixed_dim_tone = solve_tone_delta(fixed_tone, fixed_tone, 5.0, Polarity::Darker,
                                        DeltaConstraint::Exact, true, dark, contrast_level,
                                        platform, true, true, std::nullopt, std::nullopt);
    } else {
      fixed_tone = solve_tone_contrast(a.watch_fixed_initial, contrast_level, platform, true, false,
                                       c_high, std::nullopt, watch_fixed_curve);
      fixed_dim_tone = solve_tone_contrast(a.watch_fixed_dim_initial, contrast_level, platform,
                                           true, true, c_high, std::nullopt, watch_dim_curve);
    }
    const double on_fixed_tone = solve_tone_contrast(
        fixed_dim_tone, contrast_level, platform, false, false, fixed_dim_tone,
        phone ? std::nullopt : std::optional<double>{fixed_tone},
        phone ? contrast_curve_for(7.0) : ContrastCurve{4.5, 7.0, 11.0, 21.0});
    const double on_fixed_var_tone = solve_tone_contrast(
        phone ? fixed_dim_tone : 30.0, contrast_level, platform, false, false, fixed_dim_tone,
        phone ? std::nullopt : std::optional<double>{fixed_tone},
        phone ? contrast_curve_for(4.5) : ContrastCurve{3.0, 4.5, 7.0, 11.0});

    push_role(out, name + "_fixed", a.palette, fixed_tone);
    push_role(out, name + "_fixed_dim", a.palette, fixed_dim_tone);
    push_role(out, "on_" + name + "_fixed", a.palette, on_fixed_tone);
    push_role(out, "on_" + name + "_fixed_variant", a.palette, on_fixed_var_tone);
  };

  // --- Primary ---
  const double p_watch_max = variant == Variant::TonalSpot ? 90.0 : 100.0;
  double p_main_init = 0.0, p_dim_init = 0.0, p_cont_init = 0.0, p_fixed_phone = 0.0;
  double p_fixed_watch = 0.0, p_fixed_dim_watch = 0.0;
  if (phone) {
    switch (variant) {
      case Variant::Neutral:
        p_main_init = dark ? 80.0 : 40.0;
        p_dim_init = 85.0;
        p_cont_init = dark ? 30.0 : 90.0;
        p_fixed_phone = 90.0;
        break;
      case Variant::TonalSpot:
        p_main_init = dark ? 80.0 : t_max_c(primary);
        p_dim_init = t_max_c(primary, 0.0, 90.0);
        p_cont_init = dark ? t_min_c(primary, 35.0, 93.0) : t_max_c(primary, 0.0, 90.0);
        p_fixed_phone = t_max_c(primary, 0.0, 90.0);
        break;
      case Variant::Expressive:
        // Commit ec7c4da3e077: dark primary ceiling is cyan ? 88 : 98; dark primaryContainer uses tMinC(30, 93).
        p_main_init = t_max_c(primary, 0.0,
                              dark ? (is_cyan(primary.hue) ? 88.0 : 98.0)
                                   : (is_yellow(primary.hue) ? 25.0 : 98.0));
        p_dim_init = t_max_c(primary);
        p_fixed_phone = t_max_c(primary, 78.0, is_cyan(primary.hue) ? 88.0 : 90.0);
        p_cont_init = dark ? t_min_c(primary, 30.0, 93.0) : p_fixed_phone;
        break;
      case Variant::Vibrant:
        p_main_init = t_max_c(primary, 0.0, is_cyan(primary.hue) ? 88.0 : 98.0);
        p_dim_init = t_max_c(primary);
        p_fixed_phone = t_max_c(primary, 66.0, is_cyan(primary.hue) ? 88.0 : 93.0);
        p_cont_init = dark ? t_min_c(primary, 66.0, 93.0) : p_fixed_phone;
        break;
      case Variant::Cmf:
        break;
    }
  } else {
    p_main_init = variant == Variant::Neutral ? 90.0 : watch_main_tone(primary, p_watch_max);
    p_dim_init = variant == Variant::Neutral ? 85.0 : watch_dim_tone(primary, p_watch_max);
    p_cont_init = 30.0;
    p_fixed_watch = p_main_init;
    p_fixed_dim_watch = p_dim_init;
  }
  emit_accent({primary, p_main_init, p_dim_init, p_cont_init, false, true, contrast_curve_for(7.0),
               contrast_curve_for(7.0), contrast_curve_for(6.0), true, p_fixed_phone, p_fixed_watch,
               p_fixed_dim_watch});

  // --- Secondary ---
  double s_main_init = 0.0, s_dim_init = 0.0, s_cont_init = 0.0, s_fixed_phone = 0.0;
  double s_fixed_watch = 0.0, s_fixed_dim_watch = 0.0;
  if (phone) {
    s_dim_init = variant == Variant::Neutral ? 85.0 : t_max_c(secondary, 0.0, 90.0);
    switch (variant) {
      case Variant::Neutral:
        s_main_init = dark ? t_min_c(secondary, 0.0, 98.0) : t_max_c(secondary);
        s_fixed_phone = 90.0;
        s_cont_init = dark ? 25.0 : 90.0;
        break;
      case Variant::TonalSpot:
        s_main_init = dark ? 80.0 : t_max_c(secondary);
        s_fixed_phone = 90.0;
        s_cont_init = dark ? 25.0 : 90.0;
        break;
      case Variant::Expressive:
        s_main_init = dark ? 80.0 : t_max_c(secondary);
        s_fixed_phone = t_max_c(secondary, 90.0, 95.0);
        s_cont_init = dark ? 15.0 : s_fixed_phone;
        break;
      case Variant::Vibrant:
        s_main_init = t_max_c(secondary, 0.0, dark ? 90.0 : 98.0);
        s_fixed_phone = t_max_c(secondary, 84.0, 90.0);
        s_cont_init = dark ? t_min_c(secondary, 30.0, 40.0) : s_fixed_phone;
        break;
      case Variant::Cmf:
        break;
    }
  } else {
    s_main_init = variant == Variant::Neutral ? 90.0 : watch_main_tone(secondary, 90.0);
    s_dim_init = variant == Variant::Neutral ? 85.0 : watch_dim_tone(secondary, 90.0);
    s_cont_init = 30.0;
    s_fixed_watch = s_main_init;
    s_fixed_dim_watch = s_dim_init;
  }
  emit_accent({secondary, s_main_init, s_dim_init, s_cont_init, false, true,
               contrast_curve_for(7.0), contrast_curve_for(7.0), contrast_curve_for(6.0), true,
               s_fixed_phone, s_fixed_watch, s_fixed_dim_watch});

  // --- Tertiary ---
  const double t_watch_max = variant == Variant::TonalSpot ? 90.0 : 100.0;
  double t_main_init = 0.0, t_dim_init = 0.0, t_cont_init = 0.0, t_fixed_phone = 0.0;
  double t_fixed_watch = 0.0, t_fixed_dim_watch = 0.0;
  if (phone) {
    t_dim_init = variant == Variant::TonalSpot ? t_max_c(tertiary, 0.0, 90.0) : t_max_c(tertiary);
    switch (variant) {
      case Variant::Neutral:
        t_main_init = dark ? t_max_c(tertiary, 0.0, 98.0) : t_max_c(tertiary);
        t_fixed_phone = t_max_c(tertiary, 0.0, 96.0);
        t_cont_init = dark ? t_max_c(tertiary, 0.0, 93.0) : t_fixed_phone;
        break;
      case Variant::TonalSpot:
        t_main_init = dark ? t_max_c(tertiary, 0.0, 98.0) : t_max_c(tertiary);
        t_fixed_phone = t_max_c(tertiary, 0.0, 100.0);
        t_cont_init = t_max_c(tertiary, 0.0, dark ? 93.0 : 100.0);
        break;
      case Variant::Expressive:
        t_main_init = t_max_c(tertiary, 0.0,
                              is_cyan(tertiary.hue) ? 88.0 : (dark ? 98.0 : 100.0));
        t_fixed_phone = t_max_c(tertiary, 75.0, is_cyan(tertiary.hue) ? 88.0 : 100.0);
        t_cont_init = t_max_c(tertiary, 75.0,
                              is_cyan(tertiary.hue) ? 88.0 : (dark ? 93.0 : 100.0));
        break;
      case Variant::Vibrant:
        t_main_init = t_max_c(tertiary, 0.0,
                              is_cyan(tertiary.hue) ? 88.0 : (dark ? 98.0 : 100.0));
        t_fixed_phone = t_max_c(tertiary, 72.0, 100.0);
        t_cont_init = dark ? t_max_c(tertiary, 0.0, 93.0) : t_fixed_phone;
        break;
      case Variant::Cmf:
        break;
    }
  } else {
    t_main_init = watch_main_tone(tertiary, t_watch_max);
    t_dim_init = watch_dim_tone(tertiary, t_watch_max);
    t_cont_init = watch_container_tone(tertiary, t_watch_max);
    t_fixed_watch = t_main_init;
    t_fixed_dim_watch = t_dim_init;
  }
  emit_accent({tertiary, t_main_init, t_dim_init, t_cont_init, false, false,
               contrast_curve_for(7.0), contrast_curve_for(7.0), contrast_curve_for(6.0), true,
               t_fixed_phone, t_fixed_watch, t_fixed_dim_watch});

  // --- Error ---
  const double e_main_init = phone
                                 ? (dark ? t_min_c(error, 0.0, 98.0) : t_max_c(error))
                                 : find_desired_chroma_by_tone(error.hue, error.chroma,
                                                               foreground_tone(25.0, 7.0), 100.0);
  const double e_dim_init = t_min_c(error);
  const double e_cont_init = phone
                                 ? (dark ? t_min_c(error, 30.0, 93.0) : t_max_c(error, 0.0, 90.0))
                                 : 30.0;
  emit_accent({error, e_main_init, e_dim_init, e_cont_init, true, true,
               ContrastCurve{3.0, 7.0, 7.0, 7.0}, ContrastCurve{4.5, 7.0, 11.0, 21.0},
               contrast_curve_for(4.5), false, 0.0, 0.0, 0.0});

  return out;
}

RoleSet resolve_expressive(const Hct& seed,
                           bool dark,
                           Platform platform,
                           SpecVersion requested,
                           double contrast_level) {
  return resolve_spec2025(Variant::Expressive, seed, dark, contrast_level, platform, requested);
}

RoleSet resolve_cmf(const Hct& first,
                    const std::optional<Hct>& second,
                    bool dark,
                    Platform platform,
                    double contrast_level) {
  validate_contrast(contrast_level);
  RoleSet out;
  out.variant = Variant::Cmf;
  out.spec_requested = SpecVersion::Spec2026;
  out.spec_effective = SpecVersion::Spec2026;
  out.platform = platform;
  out.dark = dark;
  out.contrast = contrast_level;
  out.seed1 = first.argb;
  if (second) out.seed2 = second->argb;
  out.palettes = cmf_palettes(first, second);
  out.ordered.reserve(64);

  const auto& [primary, secondary, tertiary, neutral, neutral_variant, error] = out.palettes;
  const bool phone = platform == Platform::Phone;

  for (const auto& palette : out.palettes) {
    const auto key = TonalPalette(palette.hue, palette.chroma).key();
    push_role(out, std::string(palette.family) + "_palette_key_color", palette, key.tone);
  }

  const double surface = dark ? 4.0 : 98.0;
  const double bright = dark ? 18.0 : 98.0;
  const double dim = dark ? 4.0 : 87.0;
  const double highest = dark ? bright : dim;
  const double inverse = dark ? 98.0 : 4.0;

  const ContrastCurve on_surface_curve = contrast_curve_for(dark ? 11.0 : 9.0);
  const double on_surface_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt, on_surface_curve);
  const double on_bg_tone = solve_tone_contrast(
      phone ? on_surface_tone : 100.0, contrast_level, platform, false, false, highest,
      std::nullopt, on_surface_curve);
  const double on_surface_variant_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt,
      contrast_curve_for(dark ? 6.0 : 4.5));
  const double outline_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt,
      contrast_curve_for(3.0));
  const double outline_variant_tone = solve_tone_contrast(
      highest, contrast_level, platform, false, false, highest, std::nullopt,
      contrast_curve_for(1.5));
  const double inverse_on_surface_tone = solve_tone_contrast(
      inverse, contrast_level, platform, false, false, inverse, std::nullopt,
      contrast_curve_for(7.0));
  const double inverse_primary_tone = solve_tone_contrast(
      t_max_c(primary), contrast_level, platform, false, false, inverse, std::nullopt,
      contrast_curve_for(phone ? 6.0 : 7.0));

  push_role(out, "background", neutral, surface);
  push_role(out, "on_background", neutral, on_bg_tone, 1.7);
  push_role(out, "surface", neutral, surface);
  push_role(out, "surface_dim", neutral, dim, dark ? 1.0 : 1.7);
  push_role(out, "surface_bright", neutral, bright, dark ? 1.7 : 1.0);
  push_role(out, "surface_container_lowest", neutral, dark ? 0.0 : 100.0);
  push_role(out, "surface_container_low", neutral, dark ? 6.0 : 96.0, 1.25);
  push_role(out, "surface_container", neutral, dark ? 9.0 : 94.0, 1.4);
  push_role(out, "surface_container_high", neutral, dark ? 12.0 : 92.0, 1.5);
  push_role(out, "surface_container_highest", neutral, dark ? 15.0 : 90.0, 1.7);
  push_role(out, "surface_variant", neutral, dark ? 15.0 : 90.0, 1.7);
  push_role(out, "on_surface", neutral, on_surface_tone, 1.7);
  push_role(out, "on_surface_variant", neutral, on_surface_variant_tone, 1.7);
  push_role(out, "outline", neutral, outline_tone, 1.7);
  push_role(out, "outline_variant", neutral, outline_variant_tone, 1.7);
  push_role(out, "inverse_surface", neutral, inverse, 1.7);
  push_role(out, "inverse_on_surface", neutral, inverse_on_surface_tone);
  push_role(out, "shadow", neutral, 0.0);
  push_role(out, "scrim", neutral, 0.0);
  push_role(out, "inverse_primary", primary, inverse_primary_tone);

  const std::optional<ContrastCurve> container_curve =
      contrast_level > 0.0 ? std::optional<ContrastCurve>{contrast_curve_for(1.5)} : std::nullopt;

  const auto emit_accent = [&](const PaletteSpec& palette, double initial, double container_initial,
                               std::optional<double> fixed_initial) {
    const std::string name(palette.family);
    const double container_tone = solve_tone_contrast(
        container_initial, contrast_level, platform, true, false, highest, std::nullopt,
        container_curve);
    const double main_tone = phone
                                 ? solve_tone_delta(initial, container_tone, 5.0,
                                                    Polarity::RelativeLighter,
                                                    DeltaConstraint::Farther, false, dark,
                                                    contrast_level, platform, true, false, highest,
                                                    contrast_curve_for(4.5))
                                 : solve_tone_contrast(initial, contrast_level, platform, true,
                                                       false, highest, std::nullopt,
                                                       contrast_curve_for(4.5));
    const double on_main_tone = solve_tone_contrast(
        main_tone, contrast_level, platform, false, false, main_tone, std::nullopt,
        contrast_curve_for(6.0));
    const double on_container_tone = solve_tone_contrast(
        container_tone, contrast_level, platform, false, false, container_tone, std::nullopt,
        contrast_curve_for(6.0));

    push_role(out, name, palette, main_tone);
    push_role(out, name + "_dim", palette, main_tone);
    if (name == "primary") push_role(out, "surface_tint", palette, main_tone);
    push_role(out, "on_" + name, palette, on_main_tone);
    push_role(out, name + "_container", palette, container_tone);
    push_role(out, "on_" + name + "_container", palette, on_container_tone);

    if (!fixed_initial) return;
    const double fixed_tone = solve_tone_contrast(
        *fixed_initial, contrast_level, platform, true, false, highest, std::nullopt,
        container_curve);
    const double fixed_dim_tone = solve_tone_delta(
        fixed_tone, fixed_tone, 5.0, Polarity::Darker, DeltaConstraint::Exact, true, dark,
        contrast_level, platform, true, true, highest, container_curve);
    const double fixed_bg = fixed_tone > 57.0 ? fixed_dim_tone : fixed_tone;
    const double on_fixed_tone = solve_tone_contrast(
        fixed_bg, contrast_level, platform, false, false, fixed_bg, std::nullopt,
        contrast_curve_for(7.0));
    const double on_fixed_var_tone = solve_tone_contrast(
        fixed_bg, contrast_level, platform, false, false, fixed_bg, std::nullopt,
        contrast_curve_for(4.5));

    push_role(out, name + "_fixed", palette, fixed_tone);
    push_role(out, name + "_fixed_dim", palette, fixed_dim_tone);
    push_role(out, "on_" + name + "_fixed", palette, on_fixed_tone);
    push_role(out, "on_" + name + "_fixed_variant", palette, on_fixed_var_tone);
  };

  const double source_tertiary = second ? second->tone : first.tone;
  const double primary_light = first.chroma <= 12.0 ? 90.0 : container_from_seed(first.tone, 30.0);
  const double secondary_light = t_max_c(secondary, 61.0, 90.0);
  const double tertiary_fixed = container_from_seed(source_tertiary, 20.0);

  emit_accent(primary, first.chroma <= 12.0 ? (dark ? 80.0 : 40.0) : first.tone,
              dark ? container_from_seed(first.tone, 30.0) : primary_light, primary_light);
  emit_accent(secondary, dark ? t_min_c(secondary) : t_max_c(secondary),
              dark ? t_min_c(secondary, 20.0, 49.0) : secondary_light, secondary_light);
  emit_accent(tertiary, source_tertiary, tertiary_fixed, tertiary_fixed);
  emit_accent(error, t_max_c(error), dark ? t_min_c(error) : t_max_c(error), std::nullopt);

  return out;
}

RoleSet resolve_roles(Variant variant,
                      const Hct& first,
                      const std::optional<Hct>& second,
                      bool dark,
                      Platform platform,
                      SpecVersion requested,
                      double contrast_level) {
  if (variant == Variant::Cmf) {
    (void)effective_spec(variant, requested);
    return resolve_cmf(first, second, dark, platform, contrast_level);
  }
  if (second)
    throw std::invalid_argument(std::string(variant_name(variant)) + " accepts only 1 seed");
  return resolve_spec2025(variant, first, dark, contrast_level, platform, requested);
}

FunctionalRoleSet resolve_functional_roles(Variant variant,
                                           const Hct& first,
                                           const std::optional<Hct>& second,
                                           bool dark,
                                           Platform platform,
                                           SpecVersion requested,
                                           double contrast_level) {
  const RoleSet main = resolve_roles(variant, first, second, dark, platform, requested, contrast_level);

  FunctionalRoleSet out;
  out.variant = main.variant;
  out.spec_requested = main.spec_requested;
  out.spec_effective = main.spec_effective;
  out.platform = main.platform;
  out.dark = main.dark;
  out.contrast = main.contrast;
  out.seed1 = main.seed1;
  out.seed2 = main.seed2;
  out.palettes = functional_palettes(variant, first, second, dark, platform);
  out.ordered.reserve(15);

  const auto role_tone = [&](std::string_view name) -> double {
    for (const auto& r : main.ordered) {
      if (r.name == name) return r.tone;
    }
    return dark ? 18.0 : 87.0;
  };

  const bool phone = platform == Platform::Phone;
  const bool is_cmf = (variant == Variant::Cmf);
  const double bright = role_tone("surface_bright");
  const double dim = role_tone("surface_dim");
  const double c_high = role_tone("surface_container_high");
  const double highest = is_cmf ? (dark ? bright : dim) : (phone ? (dark ? bright : dim) : c_high);

  const std::optional<ContrastCurve> phone_cont_curve =
      contrast_level > 0.0 ? std::optional<ContrastCurve>{contrast_curve_for(1.5)} : std::nullopt;
  const ContrastCurve watch_cont_curve{1.0, 1.0, 3.0, 4.5};

  const auto push_func = [&](std::string name, const PaletteSpec& pal, double tone) {
    const Argb argb = resolve_color(pal, tone, 1.0);
    out.by_name[name] = argb;
    out.ordered.push_back({std::move(name), pal.family, tone, 1.0, argb});
  };

  const auto emit_family = [&](const PaletteSpec& pal) {
    const std::string name(pal.family);
    if (is_cmf) {
      const double cont_init = dark ? t_min_c(pal) : t_max_c(pal);
      const double container_tone = solve_tone_contrast(
          cont_init, contrast_level, platform, true, false, highest, std::nullopt, phone_cont_curve);
      const double main_init = t_max_c(pal);
      const double main_tone = phone
                                   ? solve_tone_delta(main_init, container_tone, 5.0,
                                                      Polarity::RelativeLighter,
                                                      DeltaConstraint::Farther, false, dark,
                                                      contrast_level, platform, true, false,
                                                      highest, contrast_curve_for(4.5))
                                   : solve_tone_contrast(main_init, contrast_level, platform, true,
                                                         false, highest, std::nullopt,
                                                         contrast_curve_for(4.5));
      const double on_main_tone = solve_tone_contrast(
          main_tone, contrast_level, platform, false, false, main_tone, std::nullopt,
          contrast_curve_for(6.0));
      const double on_cont_tone = solve_tone_contrast(
          container_tone, contrast_level, platform, false, false, container_tone, std::nullopt,
          contrast_curve_for(6.0));
      push_func(name, pal, main_tone);
      push_func(name + "_dim", pal, main_tone);
      push_func("on_" + name, pal, on_main_tone);
      push_func(name + "_container", pal, container_tone);
      push_func("on_" + name + "_container", pal, on_cont_tone);
      return;
    }

    // SPEC_2025 error-style semantics for functional families
    const double main_init = phone
                                 ? (dark ? t_min_c(pal, 0.0, 98.0) : t_max_c(pal))
                                 : find_desired_chroma_by_tone(pal.hue, pal.chroma,
                                                               foreground_tone(25.0, 7.0), 100.0);
    const double dim_init = t_min_c(pal);
    const double cont_init = phone
                                 ? (dark ? t_min_c(pal, 30.0, 93.0) : t_max_c(pal, 0.0, 90.0))
                                 : 30.0;
    double main_tone = 0.0;
    double dim_tone = 0.0;
    double container_tone = 0.0;
    if (phone) {
      container_tone = solve_tone_contrast(cont_init, contrast_level, platform, true, false,
                                           highest, std::nullopt, phone_cont_curve);
      main_tone = solve_tone_delta(main_init, container_tone, 5.0, Polarity::RelativeLighter,
                                   DeltaConstraint::Farther, false, dark, contrast_level, platform,
                                   true, false, highest, contrast_curve_for(4.5));
      dim_tone = solve_tone_delta(dim_init, main_tone, 5.0, Polarity::Darker,
                                  DeltaConstraint::Farther, true, dark, contrast_level, platform,
                                  true, false, c_high, contrast_curve_for(4.5));
    } else {
      main_tone = solve_tone_contrast(main_init, contrast_level, platform, true, false, c_high,
                                      std::nullopt, ContrastCurve{3.0, 7.0, 7.0, 7.0});
      dim_tone = solve_tone_delta(dim_init, main_tone, 5.0, Polarity::Darker,
                                  DeltaConstraint::Farther, true, dark, contrast_level, platform,
                                  true, false, c_high, contrast_curve_for(4.5));
      container_tone = solve_tone_delta(cont_init, dim_tone, 10.0, Polarity::Darker,
                                        DeltaConstraint::Farther, true, dark, contrast_level,
                                        platform, true, false, c_high, watch_cont_curve);
    }
    const double on_bg = phone ? main_tone : dim_tone;
    const double on_main_tone = solve_tone_contrast(
        on_bg, contrast_level, platform, false, false, on_bg, std::nullopt,
        phone ? contrast_curve_for(6.0) : ContrastCurve{4.5, 7.0, 11.0, 21.0});
    const double on_cont_tone = solve_tone_contrast(
        container_tone, contrast_level, platform, false, false, container_tone, std::nullopt,
        phone ? contrast_curve_for(4.5) : ContrastCurve{3.0, 7.0, 7.0, 11.0});

    push_func(name, pal, main_tone);
    push_func(name + "_dim", pal, dim_tone);
    push_func("on_" + name, pal, on_main_tone);
    push_func(name + "_container", pal, container_tone);
    push_func("on_" + name + "_container", pal, on_cont_tone);
  };

  // [0]=positive (green), [1]=warning (yellow/amber), [2]=error (red, exact parity with resolve_roles)
  emit_family(out.palettes[0]);
  emit_family(out.palettes[1]);
  emit_family(out.palettes[2]);
  return out;
}

}  // namespace prism::m3e
