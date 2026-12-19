#include "monet/engine.h"
#include "semantic_catalog.h"
#include <algorithm>
namespace monet::engine {
// Keep the public-to-internal enum conversions checked at compile time.
static_assert(static_cast<int>(Variant::monochrome) == static_cast<int>(monet::Variant::monochrome));
static_assert(static_cast<int>(Variant::neutral) == static_cast<int>(monet::Variant::neutral));
static_assert(static_cast<int>(Variant::tonal_spot) == static_cast<int>(monet::Variant::tonal_spot));
static_assert(static_cast<int>(Variant::vibrant) == static_cast<int>(monet::Variant::vibrant));
static_assert(static_cast<int>(Variant::expressive) == static_cast<int>(monet::Variant::expressive));
static_assert(static_cast<int>(Variant::fidelity) == static_cast<int>(monet::Variant::fidelity));
static_assert(static_cast<int>(Variant::content) == static_cast<int>(monet::Variant::content));
static_assert(static_cast<int>(Variant::rainbow) == static_cast<int>(monet::Variant::rainbow));
static_assert(static_cast<int>(Variant::fruit_salad) == static_cast<int>(monet::Variant::fruit_salad));
static_assert(static_cast<int>(Variant::cmf) == static_cast<int>(monet::Variant::cmf));
static_assert(static_cast<int>(Spec::v2021) == static_cast<int>(SpecVersion::spec_2021));
static_assert(static_cast<int>(Spec::v2025) == static_cast<int>(SpecVersion::spec_2025));
static_assert(static_cast<int>(Spec::v2026) == static_cast<int>(SpecVersion::spec_2026));
struct Scheme::Data { PaletteSet palettes; Catalog catalog; };
Scheme::Scheme(Config c) {
    if(c.catalog!=Catalog::integration_r1 && c.catalog!=Catalog::ruby)throw std::invalid_argument("unknown catalog profile");
    try {
        auto palettes=generate_palettes({Argb(c.seed_argb),static_cast<monet::Variant>(c.variant),
            static_cast<SpecVersion>(c.spec),Platform::phone,c.dark,c.contrast,SeedPolicy::as_supplied});
        data_=std::make_shared<const Data>(Data{std::move(palettes),c.catalog});
    } catch (const UnsupportedPaletteBranch& e) { throw Unsupported(e.what()); }
}
Spec Scheme::effective_spec() const noexcept { return static_cast<Spec>(data_->palettes.effective_spec); }

Spec Scheme::requested_spec() const noexcept {return static_cast<Spec>(data_->palettes.input.requested_spec);}
RoleStatus Scheme::role_status(std::string_view n) const {
    const auto names=integration::catalog_names(data_->palettes.effective_spec);
    if(std::find(names.begin(),names.end(),n)==names.end())return RoleStatus::absent;
    if(data_->catalog==Catalog::integration_r1)
        return integration::supported(n,data_->palettes.effective_spec)?RoleStatus::supported:RoleStatus::unsupported;
    return integration::catalog_supported(n,data_->palettes)?RoleStatus::supported:RoleStatus::unsupported;
}
std::vector<RoleInfo> Scheme::roles() const {
    std::vector<RoleInfo> out;
    for(auto n:integration::catalog_names(data_->palettes.effective_spec))out.push_back({n,role_status(n)});
    return out;
}
bool Scheme::supports(std::string_view name) const noexcept {
    // Preserve noexcept R1 without allocation in the legacy profile.
    if(data_->catalog==Catalog::integration_r1)return integration::supported(name,data_->palettes.effective_spec);
    try {return role_status(name)==RoleStatus::supported;} catch(...) {return false;}
}
Color Scheme::color(std::string_view name) const {
    const auto status=role_status(name);
    if(status==RoleStatus::absent)throw AbsentRole("role absent from effective Ruby catalog");
    if(status==RoleStatus::unsupported)throw Unsupported("role unsupported for this scheme/catalog profile");
    const auto r=integration::catalog_role(name,data_->palettes.effective_spec);
    return {integration::resolve_argb(*r,data_->palettes),effective_spec()};
}

std::vector<TonalColors> Scheme::tonal_palettes() const {
    const auto& palettes=data_->palettes;
    const std::array<std::pair<std::string_view,const monet::TonalPalette*>,6> families{{
        {"primary", &palettes.primary},
        {"secondary", &palettes.secondary},
        {"tertiary", &palettes.tertiary},
        {"neutral", &palettes.neutral},
        {"neutral_variant", &palettes.neutral_variant},
        {"error", &palettes.error},
    }};
    std::vector<TonalColors> result;
    result.reserve(families.size());
    for (const auto& [name, palette] : families) {
        TonalColors colors{name, palette->hue(), palette->chroma(),
                           palette->key_color().argb.value(), {}};
        for (int tone=0; tone<=100; ++tone)
            colors.argb_by_tone[static_cast<std::size_t>(tone)] = palette->tone(tone).value();
        result.push_back(std::move(colors));
    }
    return result;
}

GeneratedRoles generate_from_seed(std::uint32_t seed_argb) {
    GeneratedRoles output{seed_argb, Spec::v2025, {}, {}, {}, {}};
    for (bool dark : {false, true}) {
        const Scheme scheme(Config{seed_argb, Variant::tonal_spot, dark, 0.0,
                                   Spec::v2025, Catalog::ruby});
        if (!dark) output.effective_spec = scheme.effective_spec();
        else if (output.effective_spec != scheme.effective_spec())
            throw std::logic_error("Light/Dark effective specifications differ");
        auto& destination = dark ? output.dark : output.light;
        auto& tonal = dark ? output.dark_palettes : output.light_palettes;
        tonal = scheme.tonal_palettes();
        for (const RoleInfo& role : scheme.roles()) {
            if (role.status != RoleStatus::supported)
                throw Unsupported("unresolved Google role in complete snapshot");
            destination.push_back({role.name, scheme.color(role.name).argb});
        }
    }
    return output;
}
}
