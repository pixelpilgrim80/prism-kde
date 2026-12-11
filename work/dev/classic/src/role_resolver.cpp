#include "role_resolver.h"
#include "semantic_catalog.h"
#include "dynamic_two_background.h"
#include "monet/engine.h"
namespace monet::integration {
double resolve_tone(const Role& r, const PaletteSet& s) {
    const auto pair = r.pair ? r.pair(s) : std::nullopt;
    if (pair) {
        const auto& p = *pair;
        const bool a = r.name == p.a->name;
        ToneDeltaPair numeric{p.a->name,p.b->name,p.delta,p.polarity,p.stay,p.constraint};
        DynamicToneDeltaInput in{};
        in.spec=s.effective_spec; in.dark=s.input.dark; in.contrast=s.input.contrast;
        if (s.effective_spec == SpecVersion::spec_2021) {
            const bool nearer_a=p.polarity==TonePolarity::nearer ||
                (p.polarity==TonePolarity::lighter && !s.input.dark) ||
                (p.polarity==TonePolarity::darker && !s.input.dark);
            if (nearer_a) { in.base_a=p.a->base(s); in.base_b=p.b->base(s); }
            else { in.base_b=p.b->base(s); in.base_a=p.a->base(s); }
            if (r.background && p.a->curve && p.b->curve) {
                const auto bg=r.background(s);
                if (nearer_a) { in.curve_a=p.a->curve(s); in.curve_b=p.b->curve(s); }
                else { in.curve_b=p.b->curve(s); in.curve_a=p.a->curve(s); }
                if (bg && in.curve_a && in.curve_b) {
                    // Java evaluates both ratios before requesting the background.
                    (void)(nearer_a?in.curve_a:in.curve_b)->get(s.input.contrast);
                    (void)(nearer_a?in.curve_b:in.curve_a)->get(s.input.contrast);
                    const double tone=resolve_tone(*bg,s);
                    if (a) in.background_a=tone; else in.background_b=tone;
                }
            }
        } else {
            // Requested base, then resolved peer; never replace peer with its base.
            if (a) { in.base_a=p.a->base(s); in.resolved_b=resolve_tone(*p.b,s); }
            else { in.base_b=p.b->base(s); in.resolved_a=resolve_tone(*p.a,s); }
            if (r.background && r.curve) {
                const auto bg=r.background(s); const auto curve=r.curve(s);
                if (bg && curve) {
                    const double tone=resolve_tone(*bg,s);
                    if (a) { in.background_a=tone; in.curve_a=curve; }
                    else { in.background_b=tone; in.curve_b=curve; }
                }
            }
            in.is_background_a=a && r.is_background;
            in.is_background_b=!a && r.is_background;
        }
        return resolve_dynamic_tone_delta_request(numeric,in,a);
    }
    const double base=r.base(s);
    // Preserve repeated apply calls and short circuits. No declared-edge walk.
    if (!r.background || !r.background(s) || !r.curve || !r.curve(s)) return base;
    const auto bg=r.background(s);
    if (!bg) throw engine::Unsupported("null background on repeated evaluation");
    const double tone=resolve_tone(*bg,s);
    const auto curve=r.curve(s);
    if (!curve) throw engine::Unsupported("null curve on repeated evaluation");
    const auto first=resolve_dynamic_background({s.effective_spec,base,tone,s.input.contrast,
        *curve,s.input.dark,r.is_background,r.name.ends_with("_fixed_dim")});
    if (r.second && r.second(s)) {
        const auto b1=r.background(s);
        if (!b1) throw engine::Unsupported("null first background in second stage");
        const double t1=resolve_tone(*b1,s);
        const auto b2=r.second(s);
        if (!b2) throw engine::Unsupported("null second background on repeated evaluation");
        const double t2=resolve_tone(*b2,s);
        return resolve_dynamic_two_background_suffix(s.effective_spec,first,t1,t2).tone;
    }
    return first.tone;
}
// R1 compatibility boundary. New callers select Catalog::ruby in the public API.
bool supported(std::string_view n, SpecVersion s) noexcept {
    if (n=="primary_palette_key_color" || n=="surface") return s==SpecVersion::spec_2021 || s==SpecVersion::spec_2025;
    return s==SpecVersion::spec_2021 && (n=="surface_dim" || n=="surface_bright" || n=="on_surface" ||
        n=="primary_fixed" || n=="primary_fixed_dim" || n=="on_primary_fixed");
}
RolePtr catalog(std::string_view n, SpecVersion s) {
    if(!supported(n,s))throw engine::Unsupported("role unavailable in R1 catalog profile");
    return catalog_role(n,s);
}
}
