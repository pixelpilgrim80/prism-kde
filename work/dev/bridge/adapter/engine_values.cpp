#include <monet/kde_colors.h>
#include <array>
#include <stdexcept>

namespace monet::kde {
namespace {
constexpr std::array<std::string_view,15> needed{
    "error", "on_error_container", "on_primary", "on_secondary_container",
    "on_surface", "on_surface_variant", "primary", "secondary",
    "secondary_container", "surface", "surface_container", "surface_container_high",
    "surface_container_low", "surface_container_lowest", "tertiary"
};
}

std::span<const std::string_view> required_roles() noexcept { return needed; }

Source acquire(engine::Config c) {
    if(c.catalog!=engine::Catalog::ruby)throw engine::Unsupported("KDE adapter requires Catalog::ruby");
    if(c.spec!=engine::Spec::v2021 && c.spec!=engine::Spec::v2025)
        throw engine::Unsupported("KDE adapter R1 accepts requested 2021/2025 only; no 2026 fallback");
    engine::Scheme main(c);auto opposite=c;opposite.dark=!c.dark;
    return {c,std::move(main),engine::Scheme(opposite)};
}

RoleValues resolve(const Source& s) {
    if(s.main.effective_spec()!=s.opposite.effective_spec())
        throw std::invalid_argument("inconsistent opposite specification");
    RoleValues values{s.config,s.main.effective_spec(),{}, {}};
    for(auto role:required_roles()) {
        // Both contexts are explicit: Tooltip/Complementary use opposite.
        for(auto pair: {std::pair{&s.main,&values.main},
                        std::pair{&s.opposite,&values.opposite}}) {
            if(!pair.first->supports(role))
                throw engine::Unsupported("KDE mapping requires Ruby role: "+std::string(role));
            pair.second->emplace(std::string(role),pair.first->color(role).argb);
        }
    }
    return values;
}

Document map(const Source& s) { return map(resolve(s)); }
}
