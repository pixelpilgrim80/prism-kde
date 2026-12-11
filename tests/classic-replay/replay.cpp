#include <monet/engine.h>
#include <bit>
#include <iostream>

int main() {
    using namespace monet::engine;
    std::uint32_t seed;
    int variant, requested, dark;
    double contrast;
    while (std::cin >> seed >> variant >> requested >> dark >> contrast) {
        const Scheme scheme({seed, Variant(variant), dark != 0, contrast,
                             Spec(requested), Catalog::ruby});
        if (scheme.requested_spec() != Spec(requested))
            return 2;

        for (const auto info : scheme.roles()) {
            if (info.status != RoleStatus::supported ||
                scheme.role_status(info.name) != info.status ||
                !scheme.supports(info.name))
                return 3;
            const auto color = scheme.color(info.name);
            if (color.effective_spec != scheme.effective_spec())
                return 4;

            std::cout << seed << ' ' << variant << ' ' << requested << ' ' << dark << ' '
                      << std::bit_cast<std::uint64_t>(contrast) << ' ' << info.name << ' '
                      << static_cast<int>(color.effective_spec) << ' ' << color.argb << '\n';
        }
    }
    return std::cin.eof() ? 0 : 1;
}
