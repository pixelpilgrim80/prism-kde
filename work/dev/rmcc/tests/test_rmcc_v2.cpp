// SPDX-License-Identifier: GPL-3.0-or-later
// Comprehensive C++20 verification suite for RMCC v2 over libprism_m3e.
#include "prism_rmcc/rmcc.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << "CHECK FAILED at line " << __LINE__ << ": " #cond << '\n';  \
      std::exit(1);                                                            \
    }                                                                          \
  } while (false)

using namespace prism::m3e;
using namespace prism::rmcc;

int main() {
  // 1. Core math invariants (WCAG 2.2, sRGB alpha composite, OKLab)
  CHECK(wcag_ratio(0xff000000u, 0xffffffffu) > 20.99);
  CHECK(std::abs(wcag_ratio(0xff4285f4u, 0xff4285f4u) - 1.0) < 1e-12);
  CHECK(composite_srgb(0xffffffffu, 0xff000000u, 0.14) == rgb(36, 36, 36));
  CHECK(std::abs(delta_oklab_100(0xff4285f4u, 0xff4285f4u)) < 1e-12);
  CHECK(std::abs(delta_oklab_100(0xff4285f4u, 0xffd85028u) -
                 delta_oklab_100(0xffd85028u, 0xff4285f4u)) < 1e-12);

  // 2. Explicit UNSAT contract: impossible threshold (19:1 against mid-gray T50)
  {
    TonalPalette pal(240.0, 40.0);
    const Argb mid_bg = solve_to_argb(0.0, 0.0, 50.0);
    const Argb init_fg = pal.tone(40);
    SlotInput in{"Colors:Test", "ForegroundNormal", "primary", "primary", false,
                 SlotCategory::Text, init_fg, 40.0, {{"Test.Bg", mid_bg}}};
    Settings st;
    st.text_threshold = 19.0;
    const SlotResult r = refine_slot(in, pal, st);
    CHECK(r.status == Status::Unsat);
    CHECK(!r.refined_tone.has_value());
    CHECK(r.final_argb == init_fg);
    CHECK(!r.changed);
  }

  // 3. Conservative keep vs non-conservative RMCC v1 rule on same slot
  {
    TonalPalette pal(240.0, 40.0);
    const Argb white_bg = 0xffffffffu;
    const Argb dark_fg = pal.tone(10);  // very high contrast against white (> 15:1)
    SlotInput in{"Colors:Window", "ForegroundNormal", "primary", "primary", false,
                 SlotCategory::Text, dark_fg, 10.0, {{"Window.Bg", white_bg}}};
    Settings conservative;
    conservative.text_threshold = 4.5;
    conservative.preserve_conforming = true;
    const SlotResult r_keep = refine_slot(in, pal, conservative);
    CHECK(r_keep.status == Status::PassUnchanged);
    CHECK(!r_keep.changed);
    CHECK(r_keep.final_argb == dark_fg);

    Settings pure_rmcc = conservative;
    pure_rmcc.preserve_conforming = false;
    const SlotResult r_min = refine_slot(in, pal, pure_rmcc);
    CHECK(r_min.status == Status::PassRefined);
    CHECK(r_min.refined_tone.has_value());
    CHECK(r_min.final_worst_contrast >= 4.5);
    CHECK(r_min.final_worst_contrast < r_keep.final_worst_contrast);
  }

  // 4. Exhaustive verification across ALL 5 M3E variants x 6 seeds x Light/Dark = 60 KDE schemes
  constexpr std::array<Variant, 5> variants{
      Variant::Neutral, Variant::TonalSpot, Variant::Expressive, Variant::Vibrant, Variant::Cmf};
  constexpr std::array<Argb, 6> seeds{
      0xff4285f4u, 0xffc9b800u, 0xff00acc1u, 0xffc62828u, 0xff2e7d32u, 0xff787878u};
  const Hct cmf_s2 = hct_from_argb(0xffd85028u);

  std::size_t total_schemes = 0;
  std::size_t total_initial_insuff = 0;
  std::size_t total_refined = 0;
  std::size_t total_unsat_aa = 0;

  for (Variant v : variants) {
    const SpecVersion sp = (v == Variant::Cmf) ? SpecVersion::Spec2026 : SpecVersion::Spec2025;
    const auto s2 = (v == Variant::Cmf) ? std::optional<Hct>{cmf_s2} : std::nullopt;

    std::size_t v_insuff = 0, v_refined = 0, v_unsat = 0;
    double v_de_sum = 0.0;

    for (Argb s1_argb : seeds) {
      const Hct s1 = hct_from_argb(s1_argb);
      for (bool dark : {false, true}) {
        const RoleSet main_rs = resolve_roles(v, s1, s2, dark, Platform::Phone, sp, 0.0);
        const RoleSet opp_rs = resolve_roles(v, s1, s2, !dark, Platform::Phone, sp, 0.0);

        // Default conservative AA (text 4.5, decoration 3.0, surfaces untouched)
        Settings aa;
        const KdeSchemeReport rep = refine_kde_scheme(main_rs, opp_rs, aa);
        CHECK(rep.slots.size() == 172);
        CHECK(rep.summary.total == 172);
        // 14 groups * (8 text + 2 decoration) + 2 WM text = 142 evaluated; 30 surfaces not evaluated
        CHECK(rep.summary.evaluated == 142);
        CHECK(rep.summary.not_evaluated == 30);

        for (const auto& slot : rep.slots) {
          if (slot.status == Status::PassUnchanged) {
            CHECK(!slot.changed);
            CHECK(slot.final_argb == slot.initial_argb);
            CHECK(slot.final_worst_contrast >= slot.threshold);
          } else if (slot.status == Status::PassRefined) {
            CHECK(slot.changed);
            CHECK(slot.refined_tone.has_value());
            CHECK(*slot.refined_tone >= 0 && *slot.refined_tone <= 100);
            CHECK(slot.initial_worst_contrast < slot.threshold);
            CHECK(slot.final_worst_contrast >= slot.threshold);
            for (const auto& ctx : slot.contexts) {
              CHECK(wcag_ratio(slot.final_argb, ctx.background) >= slot.threshold);
            }
          } else if (slot.status == Status::Unsat) {
            CHECK(!slot.changed);
            CHECK(!slot.refined_tone.has_value());
            CHECK(slot.final_argb == slot.initial_argb);
          }
        }

        // Invariant: on every Active group, ForegroundNormal must have >= contrast than ForegroundInactive
        {
          std::map<std::string, double> norm_c, inac_c;
          for (const auto& sl : rep.slots) {
            if (sl.group.starts_with("Colors:") && sl.group.find("Inactive") == std::string::npos) {
              if (sl.key == "ForegroundNormal") norm_c[sl.group] = sl.final_worst_contrast;
              if (sl.key == "ForegroundInactive") inac_c[sl.group] = sl.final_worst_contrast;
            }
          }
          for (const auto& [g, nc] : norm_c) {
            CHECK(nc + 1e-9 >= inac_c.at(g));
          }
        }

        // Audit scope must NEVER mutate any color
        Settings audit_st = aa;
        audit_st.scope = Scope::Audit;
        const KdeSchemeReport audit_rep = refine_kde_scheme(main_rs, opp_rs, audit_st);
        for (const auto& slot : audit_rep.slots) {
          CHECK(!slot.changed);
          CHECK(slot.final_argb == slot.initial_argb);
        }

        // Optional surface separation mode (acyclic two-pass verification)
        Settings surf_st = aa;
        surf_st.surface_threshold = 1.5;
        const KdeSchemeReport surf_rep = refine_kde_scheme(main_rs, opp_rs, surf_st);
        CHECK(surf_rep.summary.evaluated > rep.summary.evaluated);
        // Verify Button foregrounds were evaluated against the FINAL Button.BackgroundNormal
        std::map<std::string, Argb> final_bg;
        for (const auto& sl : surf_rep.slots) {
          if (sl.key == "BackgroundNormal") final_bg[sl.group] = sl.final_argb;
        }
        for (const auto& sl : surf_rep.slots) {
          if (sl.group == "Colors:Button" && sl.category == SlotCategory::Text &&
              sl.status != Status::Unsat) {
            CHECK(wcag_ratio(sl.final_argb, final_bg.at("Colors:Button")) >= surf_st.text_threshold);
          }
        }

        v_insuff += rep.summary.initial_insufficient;
        v_refined += rep.summary.pass_refined;
        v_unsat += rep.summary.unsat;
        v_de_sum += rep.summary.avg_delta_oklab_refined * static_cast<double>(rep.summary.pass_refined);
        ++total_schemes;
      }
    }

    total_initial_insuff += v_insuff;
    total_refined += v_refined;
    total_unsat_aa += v_unsat;
    const double avg_de = v_refined ? (v_de_sum / static_cast<double>(v_refined)) : 0.0;
    std::cout << "  variant=" << std::setw(10) << variant_name(v)
              << " | 12 schemes | before_insuff=" << std::setw(3) << v_insuff
              << " -> refined=" << std::setw(3) << v_refined
              << " | unsat_after=" << v_unsat
              << " | avg_dE=" << std::fixed << std::setprecision(2) << avg_de << '\n';
  }

  // Verify Grammar 5.3.5 semantic nodes explicitly (Light & Dark)
  {
    const Hct blue = hct_from_argb(0xff4285f4u);
    const RoleSet l = resolve_roles(Variant::Expressive, blue, std::nullopt, false);
    const RoleSet d = resolve_roles(Variant::Expressive, blue, std::nullopt, true);
    const KdeSchemeReport rep_l = refine_kde_scheme(l, d);
    const KdeSchemeReport rep_d = refine_kde_scheme(d, l);
    const auto find_slot = [](const KdeSchemeReport& r, std::string_view g,
                              std::string_view k) -> const SlotResult& {
      for (const auto& s : r.slots) {
        if (s.group == g && s.key == k) return s;
      }
      std::exit(1);
    };
    // Node 1A: Tooltip uses inverse_surface / opposite.on_surface / inverse_primary (Normal > Inactive contrast)
    CHECK(find_slot(rep_l, "Colors:Tooltip", "BackgroundNormal").material_role == "inverse_surface");
    CHECK(find_slot(rep_l, "Colors:Tooltip", "ForegroundNormal").material_role == "on_surface");
    CHECK(find_slot(rep_l, "Colors:Tooltip", "ForegroundNormal").opposite_context == true);
    CHECK(find_slot(rep_l, "Colors:Tooltip", "ForegroundNormal").final_worst_contrast >
          find_slot(rep_l, "Colors:Tooltip", "ForegroundInactive").final_worst_contrast);
    CHECK(find_slot(rep_l, "Colors:Tooltip", "ForegroundLink").material_role == "inverse_primary");
    CHECK(find_slot(rep_d, "Colors:Tooltip", "BackgroundNormal").material_role == "inverse_surface");
    // Node 2A: Complementary Light is dark (inverse_surface), Dark is elevated dark (surface_container_highest)
    CHECK(find_slot(rep_l, "Colors:Complementary", "BackgroundNormal").material_role == "inverse_surface");
    CHECK(find_slot(rep_d, "Colors:Complementary", "BackgroundNormal").material_role == "surface_container_highest");
    CHECK(hct_from_argb(find_slot(rep_d, "Colors:Complementary", "BackgroundNormal").final_argb).tone < 40.0);
    // Node 3A: Header & WM Active vs Inactive differentiated
    CHECK(find_slot(rep_l, "Colors:Header", "BackgroundNormal").material_role == "surface_container_high");
    CHECK(find_slot(rep_l, "Colors:Header][Inactive", "BackgroundNormal").material_role == "surface");
    CHECK(find_slot(rep_l, "WM", "activeBackground").material_role == "surface_container_high");
    CHECK(find_slot(rep_l, "WM", "inactiveBackground").material_role == "surface");
    // Node 4A & 5A (5.3.10): Button neutral elevated; Selection full chromatic palette + primary_container inactive
    CHECK(find_slot(rep_l, "Colors:Button", "BackgroundNormal").material_role == "surface_container_high");
    CHECK(find_slot(rep_l, "Colors:Button][Inactive", "BackgroundNormal").material_role == "surface_container");
    CHECK(find_slot(rep_l, "Colors:Selection", "BackgroundNormal").material_role == "primary");
    CHECK(find_slot(rep_l, "Colors:Selection", "BackgroundAlternate").material_role == "primary_dim");
    CHECK(find_slot(rep_l, "Colors:Selection][Inactive", "BackgroundNormal").material_role == "primary_container");
    CHECK(find_slot(rep_l, "Colors:Selection", "ForegroundPositive").material_role == "positive");
    CHECK(find_slot(rep_l, "Colors:Selection", "ForegroundNeutral").material_role == "warning");
    CHECK(find_slot(rep_l, "Colors:Selection", "ForegroundNegative").material_role == "error");
    CHECK(find_slot(rep_l, "Colors:Selection", "ForegroundPositive").final_argb !=
          find_slot(rep_l, "Colors:Selection", "ForegroundNormal").final_argb);
    CHECK(find_slot(rep_d, "Colors:Selection", "ForegroundNegative").final_argb !=
          find_slot(rep_d, "Colors:Selection", "ForegroundNormal").final_argb);
    // Node 6A: Functional roles positive / warning / error everywhere (no Button on_error_container)
    CHECK(find_slot(rep_l, "Colors:Window", "ForegroundPositive").material_role == "positive");
    CHECK(find_slot(rep_l, "Colors:Window", "ForegroundNeutral").material_role == "warning");
    CHECK(find_slot(rep_l, "Colors:Window", "ForegroundNegative").material_role == "error");
    CHECK(find_slot(rep_l, "Colors:Button", "ForegroundNegative").material_role == "error");
    CHECK(find_slot(rep_d, "Colors:Complementary", "ForegroundPositive").material_role == "positive");
    CHECK(find_slot(rep_d, "Colors:Complementary", "ForegroundPositive").palette_family == "positive");
    CHECK(find_slot(rep_d, "Colors:Complementary", "ForegroundNeutral").palette_family == "warning");
  }

  // Verify zero UNSAT across all 60 AA schemes
  CHECK(total_unsat_aa == 0);

  // Verify AAA (7.0) mode produces strictly stricter results and remains 100% consistent
  {
    const Hct blue = hct_from_argb(0xff4285f4u);
    const RoleSet l = resolve_roles(Variant::Expressive, blue, std::nullopt, false);
    const RoleSet d = resolve_roles(Variant::Expressive, blue, std::nullopt, true);
    Settings aaa;
    aaa.text_threshold = 7.0;
    const KdeSchemeReport rep_aaa = refine_kde_scheme(l, d, aaa);
    for (const auto& s : rep_aaa.slots) {
      if (s.category == SlotCategory::Text && s.status != Status::Unsat) {
        CHECK(s.final_worst_contrast >= 7.0);
      }
    }
    const std::string tsv = to_tsv(rep_aaa);
    CHECK(tsv.find("group\tkey\tcategory") == 0);
  }

  std::cout << "test_rmcc_v2: PASS (" << total_schemes << " KDE schemes, initial_insuff="
            << total_initial_insuff << " -> refined=" << total_refined
            << ", unsat_AA=" << total_unsat_aa << ")\n";
  return 0;
}
