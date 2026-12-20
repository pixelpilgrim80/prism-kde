// SPDX-License-Identifier: GPL-3.0-or-later
// Material 3 Expressive (SPEC_2025: Neutral, TonalSpot, Expressive, Vibrant)
// and CMF 2026 (SPEC_2026: 1 or 2 seeds) dynamic role resolvers with full contrastLevel [-1, +1].
// Adapted from Google Material Color Utilities (Apache-2.0) main @ e7dd2e6b54aa.
#pragma once

#include "prism_m3e/engine.hpp"
#include "prism_m3e/types.hpp"

#include <optional>

namespace prism::m3e {

// Contrast helpers (WCAG 2.2 relative luminance from L* tone)
double contrast_ratio_tones(double tone_a, double tone_b) noexcept;
double contrast_ratio_argb(Argb a, Argb b) noexcept;
std::optional<double> contrast_lighter(double tone, double ratio) noexcept;
std::optional<double> contrast_darker(double tone, double ratio) noexcept;
double foreground_tone(double bg_tone, double requested_ratio) noexcept;
double foreground_tone(double bg_tone, double requested_ratio, double initial_tone) noexcept;
ContrastCurve contrast_curve_for(double default_contrast) noexcept;

// Resolve all 59 Material dynamic roles with contrast_level in [-1.0, 1.0].
// - SPEC_2025 (Neutral, TonalSpot, Expressive, Vibrant): uses seed1 only;
//   SPEC_2026 falls back to SPEC_2025 per DynamicScheme.maybeFallbackSpecVersion.
// - SPEC_2026 (Cmf): requires SPEC_2026; supports 1 seed or 2 seeds (S1, S2).
RoleSet resolve_spec2025(Variant variant,
                         const Hct& seed,
                         bool dark,
                         double contrast_level = 0.0,
                         Platform platform = Platform::Phone,
                         SpecVersion requested = SpecVersion::Spec2025);

RoleSet resolve_expressive(const Hct& seed,
                           bool dark,
                           Platform platform = Platform::Phone,
                           SpecVersion requested = SpecVersion::Spec2025,
                           double contrast_level = 0.0);

RoleSet resolve_cmf(const Hct& first,
                    const std::optional<Hct>& second,
                    bool dark,
                    Platform platform = Platform::Phone,
                    double contrast_level = 0.0);

RoleSet resolve_roles(Variant variant,
                      const Hct& first,
                      const std::optional<Hct>& second,
                      bool dark,
                      Platform platform = Platform::Phone,
                      SpecVersion requested = SpecVersion::Spec2025,
                      double contrast_level = 0.0);

// Resolve the 15 functional roles (positive, warning, error x {main, dim, on, container, on_container})
// harmonized with the wallpaper seed and contrast-solved against the same scheme surfaces.
// The 5 error* roles match resolve_roles() bit-for-bit.
FunctionalRoleSet resolve_functional_roles(Variant variant,
                                           const Hct& first,
                                           const std::optional<Hct>& second = std::nullopt,
                                           bool dark = false,
                                           Platform platform = Platform::Phone,
                                           SpecVersion requested = SpecVersion::Spec2025,
                                           double contrast_level = 0.0);

}  // namespace prism::m3e
