#include <monet/engine.h>
#include <iostream>
#include <limits>
using namespace monet::engine;

bool probe(const Config& cfg, std::string_view role) {
    try {
        const Scheme scheme(cfg);
        std::cout << int(scheme.requested_spec()) << ':' << int(scheme.effective_spec())
                  << ':' << int(scheme.role_status(role)) << ':' << scheme.supports(role) << ' ';
        const auto color = scheme.color(role);
        std::cout << color.argb << ':' << int(color.effective_spec) << '\n';
        return true;
    } catch (const AbsentRole& error) {
        std::cout << "AbsentRole " << error.what() << '\n';
    } catch (const Unsupported& error) {
        std::cout << "Unsupported " << error.what() << '\n';
    } catch (const std::invalid_argument& error) {
        std::cout << "invalid_argument " << error.what() << '\n';
    }
    return false;
}

int main() {
    const Config defaults{0xff6750a4};
    const Config explicit_defaults{0xff6750a4, Variant::tonal_spot, false, 0,
                                   Spec::v2021, Catalog::integration_r1};
    if (defaults.variant != explicit_defaults.variant || defaults.dark ||
        defaults.contrast != 0 || defaults.spec != Spec::v2021 ||
        defaults.catalog != Catalog::integration_r1) return 1;
    const auto roles = Scheme(defaults).roles();
    std::string_view supported;
    for (const auto entry : roles) {
        if (entry.status == RoleStatus::supported) {
            supported = entry.name;
            break;
        }
    }
    if (supported.empty() || !probe(defaults, supported) ||
        !probe(explicit_defaults, supported)) return 2;
    if (probe(defaults, "__missing_role__")) return 3;
    for (const auto entry : roles) {
        if (entry.status == RoleStatus::unsupported) {
            if (probe(defaults, entry.name)) return 4;
            break;
        }
    }
    for (int variant = 0; variant < 10; ++variant) {
        for (int spec = 0; spec < 3; ++spec) {
            auto cfg = Config{0xff6750a4, Variant(variant), false, 0, Spec(spec), Catalog::ruby};
            if (probe(cfg, "primary") != (variant != 6 && variant != 9)) return 5;
        }
    }
    for (const int invalid : {-1, 99}) {
        auto cfg = defaults;
        cfg.variant = Variant(invalid);
        if (probe(cfg, "primary")) return 6;
        cfg = defaults;
        cfg.spec = Spec(invalid);
        if (probe(cfg, "primary")) return 7;
        cfg = defaults;
        cfg.catalog = Catalog(invalid);
        if (probe(cfg, "primary")) return 8;
    }
    for (const double nonfinite : {std::numeric_limits<double>::quiet_NaN(),
                                   std::numeric_limits<double>::infinity(),
                                   -std::numeric_limits<double>::infinity()}) {
        auto cfg = defaults;
        cfg.contrast = nonfinite;
        if (probe(cfg, "primary")) return 9;
    }
}
