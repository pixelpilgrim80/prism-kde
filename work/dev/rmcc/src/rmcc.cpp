// SPDX-License-Identifier: GPL-3.0-or-later
// RMCC v2 (Refined Minimum-Margin Contrast Control) implementation in pure C++20.
#include "prism_rmcc/rmcc.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace prism::rmcc {
namespace {

using prism::m3e::Argb;
using prism::m3e::FunctionalRoleSet;
using prism::m3e::PaletteSpec;
using prism::m3e::ResolvedRole;
using prism::m3e::RoleSet;
using prism::m3e::TonalPalette;

double srgb_to_linear_unit(unsigned u8) noexcept {
  const double s = static_cast<double>(u8) / 255.0;
  return s <= 0.04045 ? (s / 12.92) : std::pow((s + 0.055) / 1.055, 2.4);
}

double relative_luminance(Argb c) noexcept {
  return 0.2126 * srgb_to_linear_unit(prism::m3e::red(c)) +
         0.7152 * srgb_to_linear_unit(prism::m3e::green(c)) +
         0.0722 * srgb_to_linear_unit(prism::m3e::blue(c));
}

std::array<double, 3> to_oklab(Argb c) noexcept {
  const double r = srgb_to_linear_unit(prism::m3e::red(c));
  const double g = srgb_to_linear_unit(prism::m3e::green(c));
  const double b = srgb_to_linear_unit(prism::m3e::blue(c));
  const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
  const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
  const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
  return {
      0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
      1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
      0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s,
  };
}

double threshold_for(SlotCategory cat, const Settings& s) noexcept {
  switch (cat) {
    case SlotCategory::Surface: return s.surface_threshold;
    case SlotCategory::Text:
    case SlotCategory::WmText: return s.text_threshold;
    case SlotCategory::Decoration: return s.decoration_threshold;
  }
  return 0.0;
}

void validate_settings(const Settings& s) {
  for (double th : {s.text_threshold, s.decoration_threshold, s.surface_threshold}) {
    if (!std::isfinite(th) || th < 0.0 || th > 21.0)
      throw std::invalid_argument("RMCC threshold must be finite and in [0, 21]");
  }
}

double worst_ratio(Argb fg, const std::vector<ContextRef>& contexts) noexcept {
  double worst = std::numeric_limits<double>::infinity();
  for (const auto& ctx : contexts) {
    worst = std::min(worst, wcag_ratio(fg, ctx.background));
  }
  return std::isfinite(worst) ? worst : 0.0;
}

const ResolvedRole& find_role(const RoleSet& rs,
                              const FunctionalRoleSet& fs,
                              std::string_view name) {
  for (const auto& r : fs.ordered) {
    if (r.name == name) return r;
  }
  for (const auto& r : rs.ordered) {
    if (r.name == name) return r;
  }
  throw std::invalid_argument("missing Material/functional role: " + std::string(name));
}

const PaletteSpec& find_palette_spec(const RoleSet& rs,
                                     const FunctionalRoleSet& fs,
                                     std::string_view family) {
  for (const auto& p : rs.palettes) {
    if (family == p.family) return p;
  }
  for (const auto& p : fs.palettes) {
    if (family == p.family) return p;
  }
  throw std::invalid_argument("missing palette family: " + std::string(family));
}

class PalettePool {
 public:
  TonalPalette& get(bool opposite,
                    const RoleSet& rs,
                    const FunctionalRoleSet& fs,
                    const ResolvedRole& role) {
    const PaletteSpec& spec = find_palette_spec(rs, fs, role.palette);
    const double eff_chroma = spec.chroma * role.chroma_multiplier;
    const auto key = std::tuple<bool, std::string, long long>{
        opposite, role.palette, std::llround(eff_chroma * 1e6)};
    auto it = pool_.find(key);
    if (it == pool_.end()) {
      it = pool_.emplace(key, std::make_unique<TonalPalette>(spec.hue, eff_chroma)).first;
    }
    return *it->second;
  }

 private:
  std::map<std::tuple<bool, std::string, long long>, std::unique_ptr<TonalPalette>> pool_;
};

}  // namespace

double wcag_ratio(Argb fg, Argb bg) noexcept {
  const double a = relative_luminance(fg);
  const double b = relative_luminance(bg);
  return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

Argb composite_srgb(Argb fg, Argb bg, double alpha) {
  if (!std::isfinite(alpha) || alpha < 0.0 || alpha > 1.0)
    throw std::invalid_argument("alpha must be in [0, 1]");
  const auto mix = [alpha](unsigned f, unsigned b) -> unsigned {
    const double v = alpha * static_cast<double>(f) + (1.0 - alpha) * static_cast<double>(b);
    return static_cast<unsigned>(std::clamp(static_cast<int>(std::floor(v + 0.5)), 0, 255));
  };
  return prism::m3e::rgb(mix(prism::m3e::red(fg), prism::m3e::red(bg)),
                         mix(prism::m3e::green(fg), prism::m3e::green(bg)),
                         mix(prism::m3e::blue(fg), prism::m3e::blue(bg)));
}

double delta_oklab_100(Argb a, Argb b) noexcept {
  const auto oa = to_oklab(a);
  const auto ob = to_oklab(b);
  return 100.0 * std::hypot(oa[0] - ob[0], oa[1] - ob[1], oa[2] - ob[2]);
}

SlotResult refine_slot(const SlotInput& input, TonalPalette& palette, const Settings& settings) {
  validate_settings(settings);

  SlotResult res;
  res.group = input.group;
  res.key = input.key;
  res.material_role = input.material_role;
  res.palette_family = input.palette_family;
  res.opposite_context = input.opposite_context;
  res.category = input.category;
  res.threshold = threshold_for(input.category, settings);
  res.initial_argb = input.initial_argb;
  res.final_argb = input.initial_argb;
  res.initial_tone = input.initial_tone;
  res.contexts = input.contexts;

  if (res.threshold <= 0.0 || input.contexts.empty()) {
    res.status = Status::NotEvaluated;
    res.initial_worst_contrast = input.contexts.empty() ? 0.0 : worst_ratio(input.initial_argb, input.contexts);
    res.final_worst_contrast = res.initial_worst_contrast;
    return res;
  }

  res.initial_worst_contrast = worst_ratio(input.initial_argb, input.contexts);
  res.final_worst_contrast = res.initial_worst_contrast;

  // Conservative rule: preserve Material 3 Expressive color verbatim when already >= threshold.
  if (settings.preserve_conforming && res.initial_worst_contrast >= res.threshold) {
    res.status = Status::PassUnchanged;
    return res;
  }

  // Search continuous TonalPalette T0..T100 for the RMCC optimal tone:
  //   1) compliant across ALL contexts (worst_contrast >= threshold)
  //   2) minimum positive margin (worst_contrast - threshold)
  //   3) tie-break: smallest distance to initial Material tone
  //   4) tie-break: lower tone (deterministic)
  bool found = false;
  int best_tone = 0;
  Argb best_argb = 0;
  double best_worst = 0.0;
  double best_margin = std::numeric_limits<double>::infinity();
  double best_dist = std::numeric_limits<double>::infinity();

  for (int t = 0; t <= 100; ++t) {
    const Argb cand = palette.tone(t);
    const double w = worst_ratio(cand, input.contexts);
    if (w < res.threshold) continue;
    const double margin = w - res.threshold;
    const double dist = std::abs(static_cast<double>(t) - input.initial_tone);
    bool better = false;
    if (!found) {
      better = true;
    } else if (std::abs(margin - best_margin) > 1e-12) {
      better = margin < best_margin;
    } else if (std::abs(dist - best_dist) > 1e-12) {
      better = dist < best_dist;
    } else {
      better = t < best_tone;
    }
    if (better) {
      found = true;
      best_tone = t;
      best_argb = cand;
      best_worst = w;
      best_margin = margin;
      best_dist = dist;
    }
  }

  if (!found) {
    res.status = Status::Unsat;
    return res;
  }

  res.refined_tone = best_tone;
  if (settings.scope == Scope::Audit) {
    res.status = (res.initial_worst_contrast >= res.threshold) ? Status::PassUnchanged
                                                             : Status::PassRefined;
    res.delta_oklab_100 = delta_oklab_100(res.initial_argb, best_argb);
    res.changed = false;
    return res;
  }

  res.final_argb = best_argb;
  res.final_worst_contrast = best_worst;
  res.changed = (best_argb != res.initial_argb);
  res.delta_oklab_100 = res.changed ? delta_oklab_100(res.initial_argb, res.final_argb) : 0.0;
  res.status = res.changed ? Status::PassRefined : Status::PassUnchanged;
  return res;
}

KdeSchemeReport refine_kde_scheme(const RoleSet& main_rs,
                                  const RoleSet& opposite_rs,
                                  const FunctionalRoleSet& main_func,
                                  const FunctionalRoleSet& opposite_func,
                                  const Settings& settings) {
  validate_settings(settings);

  constexpr std::array<std::string_view, 7> sets{
      "Window", "View", "Button", "Selection", "Tooltip", "Complementary", "Header"};
  constexpr std::array<std::string_view, 9> extra_keys{
      "ForegroundInactive", "ForegroundActive", "ForegroundLink",
      "ForegroundVisited",  "ForegroundNegative", "ForegroundNeutral",
      "ForegroundPositive", "DecorationFocus",  "DecorationHover"};

  PalettePool pool;
  KdeSchemeReport report;
  report.variant = main_rs.variant;
  report.dark = main_rs.dark;
  report.contrast_level = main_rs.contrast;
  report.settings = settings;
  report.slots.reserve(172);

  struct RoleRef {
    std::string name;
    bool opposite = false;
  };
  const auto resolve_ref = [&](const RoleRef& ref) -> const ResolvedRole& {
    return ref.opposite ? find_role(opposite_rs, opposite_func, ref.name)
                        : find_role(main_rs, main_func, ref.name);
  };
  const auto pool_for = [&](const RoleRef& ref, const ResolvedRole& r) -> TonalPalette& {
    return ref.opposite ? pool.get(true, opposite_rs, opposite_func, r)
                        : pool.get(false, main_rs, main_func, r);
  };

  struct GroupBg {
    Argb normal = 0;
    Argb alternate = 0;
  };
  std::map<std::string, GroupBg> resolved_bg;

  // Determine Window.BackgroundNormal anchor first (in main context).
  const ResolvedRole& window_bg_role = find_role(main_rs, main_func, "surface");
  const Argb window_bg_argb = window_bg_role.argb;

  // Pass 1: Backgrounds for all 14 KDE color groups (Active + Inactive) — Grammar 5.3.5
  std::vector<SlotResult> bg_results;
  bg_results.reserve(28);
  for (std::string_view set_name : sets) {
    for (bool inactive : {false, true}) {
      const std::string group =
          "Colors:" + std::string(set_name) + (inactive ? "][Inactive" : "");
      const bool selection = (set_name == "Selection");
      const bool button = (set_name == "Button");
      const bool tooltip = (set_name == "Tooltip");
      const bool complementary = (set_name == "Complementary");
      const bool header = (set_name == "Header");
      const bool inverse_surface_group = tooltip || (complementary && !main_rs.dark);

      RoleRef bg_ref{"surface", false};
      RoleRef alt_ref{"surface_container_low", false};
      if (selection) {
        bg_ref = {inactive ? "primary_container" : "primary", false};
        alt_ref = {inactive ? "primary_container" : "primary_dim", false};
      } else if (button) {
        bg_ref = {inactive ? "surface_container" : "surface_container_high", false};
        alt_ref = bg_ref;
      } else if (set_name == "View") {
        bg_ref = {"surface_container_lowest", false};
        alt_ref = {"surface_container_low", false};
      } else if (header) {
        bg_ref = {inactive ? "surface" : "surface_container_high", false};
        alt_ref = {inactive ? "surface_container_low" : "surface_container", false};
      } else if (tooltip) {
        bg_ref = {"inverse_surface", false};
        alt_ref = {"inverse_surface", false};
      } else if (complementary) {
        if (!main_rs.dark) {
          bg_ref = {"inverse_surface", false};
          alt_ref = {"surface_container_high", true};
        } else {
          bg_ref = {"surface_container_highest", false};
          alt_ref = {"surface_container_high", false};
        }
      }

      const ResolvedRole& bg_role = resolve_ref(bg_ref);
      const ResolvedRole& alt_role = resolve_ref(alt_ref);

      SlotInput bg_in{group, "BackgroundNormal", bg_ref.name, bg_role.palette, bg_ref.opposite,
                      SlotCategory::Surface, bg_role.argb, bg_role.tone, {}};
      // Optional container separation against Window.BackgroundNormal
      if (settings.surface_threshold > 0.0 && !inverse_surface_group &&
          (button || selection || (header && !inactive) || (complementary && main_rs.dark))) {
        bg_in.contexts.push_back({"Colors:Window.BackgroundNormal", window_bg_argb});
      }
      SlotResult bg_res = refine_slot(bg_in, pool_for(bg_ref, bg_role), settings);

      SlotInput alt_in{group, "BackgroundAlternate", alt_ref.name, alt_role.palette,
                       alt_ref.opposite, SlotCategory::Surface, alt_role.argb, alt_role.tone, {}};
      SlotResult alt_res = refine_slot(alt_in, pool_for(alt_ref, alt_role), settings);
      // Selection[Inactive], Button and Tooltip keep BackgroundAlternate identical to BackgroundNormal.
      if ((selection && inactive) || button || tooltip) {
        alt_res.final_argb = bg_res.final_argb;
        alt_res.changed = bg_res.changed;
        alt_res.refined_tone = bg_res.refined_tone;
        alt_res.status = bg_res.status;
      }

      resolved_bg[group] = {bg_res.final_argb, alt_res.final_argb};
      bg_results.push_back(std::move(bg_res));
      bg_results.push_back(std::move(alt_res));
    }
  }

  // Pass 2: Foregrounds and Decorations against finalized backgrounds (acyclic)
  std::size_t bg_cursor = 0;
  for (std::string_view set_name : sets) {
    for (bool inactive : {false, true}) {
      const std::string group =
          "Colors:" + std::string(set_name) + (inactive ? "][Inactive" : "");
      const bool selection = (set_name == "Selection");
      const bool tooltip = (set_name == "Tooltip");
      const bool complementary = (set_name == "Complementary");
      const bool inverse_surface_group = tooltip || (complementary && !main_rs.dark);

      // Emit the 2 background slots first for deterministic group ordering
      report.slots.push_back(bg_results[bg_cursor++]);
      report.slots.push_back(bg_results[bg_cursor++]);

      const GroupBg& gbg = resolved_bg.at(group);
      std::vector<ContextRef> contexts;
      contexts.push_back({group + ".BackgroundNormal", gbg.normal});
      if (settings.include_alternate && gbg.alternate != gbg.normal) {
        contexts.push_back({group + ".BackgroundAlternate", gbg.alternate});
      }
      if (settings.include_overlay_tile && set_name == "View" && !inactive) {
        contexts.push_back(
            {"View.OverlayTile14", composite_srgb(0xffffffffu, window_bg_argb, 0.14)});
      }

      RoleRef fg_ref{"on_surface", false};
      if (selection) {
        fg_ref = {inactive ? "on_primary_container" : "on_primary", false};
      } else if (inverse_surface_group) {
        fg_ref = inactive ? RoleRef{"on_surface_variant", true}
                          : RoleRef{"inverse_on_surface", false};
      } else {
        fg_ref = {inactive ? "on_surface_variant" : "on_surface", false};
      }
      const ResolvedRole& fg_role = resolve_ref(fg_ref);
      SlotInput fg_in{group, "ForegroundNormal", fg_ref.name, fg_role.palette, fg_ref.opposite,
                      SlotCategory::Text, fg_role.argb, fg_role.tone, contexts};
      report.slots.push_back(refine_slot(fg_in, pool_for(fg_ref, fg_role), settings));

      // For Selection, choose initial foreground context matching the actual polarity of bg
      // (dark bg -> light foregrounds from dark=true set; light bg -> dark foregrounds from dark=false set).
      const bool sel_opp = selection && ((relative_luminance(gbg.normal) < 0.18) != main_rs.dark);

      for (std::string_view key : extra_keys) {
        RoleRef rref;
        if (selection) {
          if (key == "DecorationFocus") rref = fg_ref;
          else if (key == "ForegroundInactive") rref = {"on_surface_variant", sel_opp};
          else if (key == "ForegroundActive" || key == "DecorationHover") rref = {"tertiary", sel_opp};
          else if (key == "ForegroundLink") rref = {"primary", sel_opp};
          else if (key == "ForegroundVisited") rref = {"secondary", sel_opp};
          else if (key == "ForegroundPositive") rref = {"positive", sel_opp};
          else if (key == "ForegroundNeutral") rref = {"warning", sel_opp};
          else rref = {"error", sel_opp};  // ForegroundNegative
        } else if (inverse_surface_group) {
          if (key == "ForegroundInactive") rref = {"on_surface_variant", true};
          else if (key == "ForegroundActive" || key == "ForegroundLink" ||
                   key == "DecorationFocus")
            rref = {"inverse_primary", false};
          else if (key == "ForegroundVisited") rref = {"tertiary", true};
          else if (key == "ForegroundNegative") rref = {"error", true};
          else if (key == "ForegroundNeutral") rref = {"warning", true};
          else if (key == "ForegroundPositive") rref = {"positive", true};
          else rref = {"secondary", true};  // DecorationHover
        } else {
          if (key == "ForegroundInactive") rref = {"on_surface_variant", false};
          else if (key == "ForegroundNegative") rref = {"error", false};
          else if (key == "ForegroundNeutral") rref = {"warning", false};
          else if (key == "ForegroundPositive") rref = {"positive", false};
          else if (key == "ForegroundVisited") rref = {"tertiary", false};
          else if (key == "DecorationHover") rref = {"secondary", false};
          else rref = {"primary", false};  // ForegroundActive, ForegroundLink, DecorationFocus
        }
        const ResolvedRole& r = resolve_ref(rref);
        const SlotCategory cat =
            key.starts_with("Decoration") ? SlotCategory::Decoration : SlotCategory::Text;
        SlotInput in{group, std::string(key), rref.name, r.palette, rref.opposite, cat,
                     r.argb, r.tone, contexts};
        report.slots.push_back(refine_slot(in, pool_for(rref, r), settings));
      }
    }
  }

  // WM group (4 slots) — Grammar 5.3.5 (Node 3A: Active surface_container_high vs Inactive surface)
  for (bool inactive : {false, true}) {
    const std::string bg_name = inactive ? "surface" : "surface_container_high";
    const std::string fg_name = inactive ? "on_surface_variant" : "on_surface";
    const ResolvedRole& wm_bg_role = find_role(main_rs, main_func, bg_name);
    const ResolvedRole& wm_fg_role = find_role(main_rs, main_func, fg_name);
    const std::string bg_key = inactive ? "inactiveBackground" : "activeBackground";
    const std::string fg_key = inactive ? "inactiveForeground" : "activeForeground";

    SlotInput bg_in{"WM", bg_key, bg_name, wm_bg_role.palette, false,
                    SlotCategory::Surface, wm_bg_role.argb, wm_bg_role.tone, {}};
    SlotResult bg_res =
        refine_slot(bg_in, pool.get(false, main_rs, main_func, wm_bg_role), settings);
    SlotInput fg_in{"WM", fg_key, fg_name, wm_fg_role.palette, false, SlotCategory::WmText,
                    wm_fg_role.argb, wm_fg_role.tone, {{"WM." + bg_key, bg_res.final_argb}}};
    SlotResult fg_res =
        refine_slot(fg_in, pool.get(false, main_rs, main_func, wm_fg_role), settings);

    report.slots.push_back(std::move(bg_res));
    report.slots.push_back(std::move(fg_res));
  }

  // Aggregate summary
  double sum_delta = 0.0;
  std::size_t refined_delta_count = 0;
  for (const auto& s : report.slots) {
    ++report.summary.total;
    switch (s.status) {
      case Status::NotEvaluated:
        ++report.summary.not_evaluated;
        break;
      case Status::PassUnchanged:
        ++report.summary.evaluated;
        ++report.summary.pass_unchanged;
        break;
      case Status::PassRefined:
        ++report.summary.evaluated;
        ++report.summary.pass_refined;
        if (s.initial_worst_contrast < s.threshold) ++report.summary.initial_insufficient;
        sum_delta += s.delta_oklab_100;
        ++refined_delta_count;
        report.summary.max_delta_oklab_refined =
            std::max(report.summary.max_delta_oklab_refined, s.delta_oklab_100);
        break;
      case Status::Unsat:
        ++report.summary.evaluated;
        ++report.summary.unsat;
        if (s.initial_worst_contrast < s.threshold) ++report.summary.initial_insufficient;
        break;
    }
  }
  if (refined_delta_count > 0) {
    report.summary.avg_delta_oklab_refined = sum_delta / static_cast<double>(refined_delta_count);
  }
  return report;
}

KdeSchemeReport refine_kde_scheme(const RoleSet& main_rs,
                                  const RoleSet& opposite_rs,
                                  const Settings& settings) {
  const auto to_opt_hct = [](std::optional<Argb> v) -> std::optional<prism::m3e::Hct> {
    return v ? std::optional<prism::m3e::Hct>{prism::m3e::hct_from_argb(*v)} : std::nullopt;
  };
  const FunctionalRoleSet main_func = prism::m3e::resolve_functional_roles(
      main_rs.variant, prism::m3e::hct_from_argb(main_rs.seed1), to_opt_hct(main_rs.seed2),
      main_rs.dark, main_rs.platform, main_rs.spec_requested, main_rs.contrast);
  const FunctionalRoleSet opp_func = prism::m3e::resolve_functional_roles(
      opposite_rs.variant, prism::m3e::hct_from_argb(opposite_rs.seed1),
      to_opt_hct(opposite_rs.seed2), opposite_rs.dark, opposite_rs.platform,
      opposite_rs.spec_requested, opposite_rs.contrast);
  return refine_kde_scheme(main_rs, opposite_rs, main_func, opp_func, settings);
}

std::string to_tsv(const KdeSchemeReport& report) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(3);
  out << "group\tkey\tcategory\tmaterial_role\tpalette\tstatus\tthreshold\t"
         "initial_hex\tfinal_hex\tinitial_tone\trefined_tone\t"
         "initial_worst_ratio\tfinal_worst_ratio\tdelta_oklab_100\tchanged\n";
  for (const auto& s : report.slots) {
    out << s.group << '\t' << s.key << '\t' << category_name(s.category) << '\t'
        << s.material_role << '\t' << s.palette_family << '\t' << status_name(s.status) << '\t'
        << s.threshold << '\t' << prism::m3e::to_hex_rgb(s.initial_argb) << '\t'
        << prism::m3e::to_hex_rgb(s.final_argb) << '\t' << s.initial_tone << '\t'
        << (s.refined_tone ? std::to_string(*s.refined_tone) : "-") << '\t'
        << s.initial_worst_contrast << '\t' << s.final_worst_contrast << '\t'
        << s.delta_oklab_100 << '\t' << (s.changed ? "true" : "false") << '\n';
  }
  return out.str();
}

}  // namespace prism::rmcc
