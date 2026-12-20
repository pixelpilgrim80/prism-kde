// SPDX-License-Identifier: GPL-3.0-or-later
// Material 3 Expressive (SPEC_2025) & CMF 2026 (SPEC_2026) palette targets, HCT solver,
// and TonalPalette.
// Algorithms aligned with Google Material Color Utilities (Apache-2.0) main @ e7dd2e6b54aa
// (including 1a34bd2d696a yellow tone 99 and ec7c4da3e077 Expressive dark).
#pragma once

#include "prism_m3e/types.hpp"

#include <map>
#include <optional>

namespace prism::m3e {

constexpr bool is_blue(double hue) noexcept { return hue >= 250.0 && hue < 270.0; }
constexpr bool is_yellow(double hue) noexcept { return hue >= 105.0 && hue < 125.0; }
constexpr bool is_cyan(double hue) noexcept { return hue >= 170.0 && hue < 207.0; }

SpecVersion effective_spec(Variant variant, SpecVersion requested);

// Palette target formulas (6 families: primary, secondary, tertiary, neutral, neutral_variant, error)
double cmf_error_hue(double primary_hue, double tertiary_hue) noexcept;
PaletteTargets cmf_palettes(const Hct& first, const std::optional<Hct>& second) noexcept;
PaletteTargets spec2025_palettes(Variant variant,
                                 const Hct& seed,
                                 bool dark,
                                 Platform platform = Platform::Phone);
PaletteTargets expressive_palettes(const Hct& seed,
                                   bool dark,
                                   Platform platform = Platform::Phone) noexcept;
PaletteTargets palettes_for(Variant variant,
                            const Hct& first,
                            const std::optional<Hct>& second,
                            bool dark,
                            Platform platform = Platform::Phone);

// Canonical reference hues for functional palettes (harmonized toward the wallpaper seed)
inline constexpr Argb kFunctionalGreen = 0xff34a853u;   // Positive / Success
inline constexpr Argb kFunctionalYellow = 0xfffbbc05u;  // Warning / Caution

// Google Material Color Utilities Blend.harmonize: shifts design_color hue toward
// source_color hue by up to 15 degrees while preserving chroma and tone.
Argb harmonize(Argb design_color, Argb source_color);

// Functional palette generation (3 families: positive [green], warning [yellow/amber], error [red]).
// - positive & warning: harmonized toward first seed (max 15 deg), chroma matched to variant energy.
// - error: identical to the scheme's native seed-derived error family.
FunctionalTargets functional_palettes(Variant variant,
                                      const Hct& first,
                                      const std::optional<Hct>& second = std::nullopt,
                                      bool dark = false,
                                      Platform platform = Platform::Phone);

// HCT inverse solver & TonalPalette (P07-A1 + Google 1a34bd2d696a yellow tone 99 fix)
Argb solve_to_argb(double hue, double chroma, double tone);

class TonalPalette {
 public:
  explicit TonalPalette(double hue, double chroma);

  double hue() const noexcept { return hue_; }
  double chroma() const noexcept { return chroma_; }
  const Hct& key() const noexcept { return key_; }

  // Tone shortcut for yellow hue at tone 99 applies to both tone(99) and get_hct(99.0)
  // per Google Material Color Utilities commit 1a34bd2d696a.
  Argb tone(int t);
  Hct get_hct(double tone);

 private:
  double max_chroma_at(int t, std::map<int, double>& cache) const;
  Hct compute_key_color() const;

  double hue_ = 0.0;
  double chroma_ = 0.0;
  std::map<int, Argb> cache_;
  Hct key_{};
};

}  // namespace prism::m3e
