#pragma once
#include "monet_kde/hct.hpp"
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace monet_kde {
enum class Mode { light, dark };
enum class Scope { audit, missing, all };
struct Settings {
    double text_threshold{4.5};
    bool normal_and_alternate{true};
    bool overlay_tile{true};
    Scope scope{Scope::all};
    bool baseline_autofill{true};
};
struct Assignment {std::string family;int tone{};Rgb color;};
struct Context {std::string name; Rgb background;};
struct Candidate {
    int tone{};Rgb color;double worst_contrast{},minimum_margin{};bool compliant{};
    std::vector<double> contrasts;
    double effective_chroma{},effective_tone{},delta_ok_seed{},delta_tone_seed{};
    std::optional<double> delta_ok_other;
};
struct Role {
    std::string section,slot,category,status;
    std::optional<Assignment> initial,final;
    std::vector<Context> contexts;
    std::vector<Candidate> candidates;
    std::optional<int> proposed_tone;
    bool changed{};
};
struct Scheme {
    Rgb seed; Mode mode; Hct seed_hct;
    std::vector<TonalPalette> palettes;
    std::map<std::string,TonalPalette> auxiliary_primary;
    std::vector<Role> roles;
};
[[nodiscard]] double wcag_ratio(Rgb foreground,Rgb background);
[[nodiscard]] double relative_luminance(Rgb rgb);
[[nodiscard]] Rgb composite_srgb(Rgb foreground,Rgb background,double alpha);
[[nodiscard]] double delta_oklab_100(Rgb a,Rgb b);
[[nodiscard]] Scheme generate_scheme(Rgb seed,Mode mode,const Settings& settings={});
[[nodiscard]] std::vector<std::string> known_auxiliary_keys();
}
