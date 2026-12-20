// SPDX-License-Identifier: GPL-3.0-or-later
// RMCC v2 (Refined Minimum-Margin Contrast Control) for KDE Plasma 6 color schemes.
// Pure C++20, operating directly on libprism_m3e continuous TonalPalettes (T0..T100)
// across all 5 Material 3 Expressive / CMF 2026 variants.
#pragma once

#include "prism_m3e/roles.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::rmcc {

enum class SlotCategory {
  Surface,
  Text,
  Decoration,
  WmText,
};

enum class Scope {
  Audit,  // Measure and propose only; never modify colors.
  Apply,  // Apply refined colors according to RMCC rules.
};

enum class Status {
  PassUnchanged,  // Already meets >= threshold across all contexts (conservative keep).
  PassRefined,    // Refined to minimum-margin compliant tone in the same TonalPalette.
  Unsat,          // No tone in T0..T100 satisfies all contexts; original color preserved.
  NotEvaluated,   // Category not constrained by current settings (e.g., surface_threshold == 0).
};

struct Settings {
  double text_threshold = 4.5;        // WCAG 2.2 AA normal text (use 7.0 for AAA).
  double decoration_threshold = 3.0;  // WCAG 2.2 1.4.11 non-text contrast (Focus/Hover).
  double surface_threshold = 0.0;     // Optional container separation vs Window (0 = off).
  bool preserve_conforming = true;    // Conservative: keep initial color if already >= threshold.
  bool include_alternate = true;      // Evaluate against both BackgroundNormal and BackgroundAlternate.
  bool include_overlay_tile = false;  // Optional 14% white overlay tile over Window for View slots.
  Scope scope = Scope::Apply;
};

struct ContextRef {
  std::string name;
  prism::m3e::Argb background = 0;
};

struct SlotInput {
  std::string group;
  std::string key;
  std::string material_role;
  std::string palette_family;
  bool opposite_context = false;
  SlotCategory category = SlotCategory::Text;
  prism::m3e::Argb initial_argb = 0;
  double initial_tone = 0.0;
  std::vector<ContextRef> contexts;
};

struct SlotResult {
  std::string group;
  std::string key;
  std::string material_role;
  std::string palette_family;
  bool opposite_context = false;
  SlotCategory category = SlotCategory::Text;
  Status status = Status::NotEvaluated;
  double threshold = 0.0;
  prism::m3e::Argb initial_argb = 0;
  prism::m3e::Argb final_argb = 0;
  double initial_tone = 0.0;
  std::optional<int> refined_tone;
  double initial_worst_contrast = 0.0;
  double final_worst_contrast = 0.0;
  double delta_oklab_100 = 0.0;
  bool changed = false;
  std::vector<ContextRef> contexts;
};

struct Summary {
  std::size_t total = 0;
  std::size_t evaluated = 0;
  std::size_t initial_insufficient = 0;
  std::size_t pass_unchanged = 0;
  std::size_t pass_refined = 0;
  std::size_t unsat = 0;
  std::size_t not_evaluated = 0;
  double avg_delta_oklab_refined = 0.0;
  double max_delta_oklab_refined = 0.0;
};

struct KdeSchemeReport {
  prism::m3e::Variant variant = prism::m3e::Variant::Expressive;
  bool dark = false;
  double contrast_level = 0.0;
  Settings settings{};
  std::vector<SlotResult> slots;
  Summary summary{};
};

constexpr std::string_view category_name(SlotCategory c) noexcept {
  switch (c) {
    case SlotCategory::Surface: return "surface";
    case SlotCategory::Text: return "text";
    case SlotCategory::Decoration: return "decoration";
    case SlotCategory::WmText: return "wm_text";
  }
  return "text";
}

constexpr std::string_view status_name(Status s) noexcept {
  switch (s) {
    case Status::PassUnchanged: return "PASS_UNCHANGED";
    case Status::PassRefined: return "PASS_REFINED";
    case Status::Unsat: return "UNSAT";
    case Status::NotEvaluated: return "NOT_EVALUATED";
  }
  return "NOT_EVALUATED";
}

// Perceptual and WCAG 2.2 utilities
double wcag_ratio(prism::m3e::Argb fg, prism::m3e::Argb bg) noexcept;
prism::m3e::Argb composite_srgb(prism::m3e::Argb fg, prism::m3e::Argb bg, double alpha);
double delta_oklab_100(prism::m3e::Argb a, prism::m3e::Argb b) noexcept;

// Refine a single generic slot against its concrete background contexts using its TonalPalette (T0..T100).
SlotResult refine_slot(const SlotInput& input,
                       prism::m3e::TonalPalette& palette,
                       const Settings& settings = {});

// Evaluate/refine the full 172-slot KDE 5.3.5 color mapping directly on top of a libprism_m3e
// (main, opposite) RoleSet + FunctionalRoleSet pair. Two-pass acyclic order:
//   Pass 1: Backgrounds (optional surface_threshold separation vs Window)
//   Pass 2: Foregrounds (including harmonized positive/warning/error), Decorations, and WM texts
//           against final backgrounds.
KdeSchemeReport refine_kde_scheme(const prism::m3e::RoleSet& main_rs,
                                  const prism::m3e::RoleSet& opposite_rs,
                                  const prism::m3e::FunctionalRoleSet& main_func,
                                  const prism::m3e::FunctionalRoleSet& opposite_func,
                                  const Settings& settings = {});

// Convenience overload: resolves FunctionalRoleSet for main and opposite automatically.
KdeSchemeReport refine_kde_scheme(const prism::m3e::RoleSet& main_rs,
                                  const prism::m3e::RoleSet& opposite_rs,
                                  const Settings& settings = {});

// Serialize full per-slot diagnostic report as TSV.
std::string to_tsv(const KdeSchemeReport& report);

}  // namespace prism::rmcc
