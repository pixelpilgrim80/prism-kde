#include <monet/kde_colors.h>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

namespace k = monet::kde;
namespace e = monet::engine;

void check(bool good, const char* text) {
    if (!good) throw std::runtime_error(text);
}

int main() try {
    const auto requested = k::required_roles();
    const std::set<std::string_view> unique(requested.begin(), requested.end());
    check(requested.size() == 15 && unique.size() == 15, "unexpected roles requested");

    for (auto seed : {0xff4285f4u, 0xffff0000u})
    for (auto variant : {e::Variant::tonal_spot, e::Variant::fidelity})
    for (auto spec : {e::Spec::v2021, e::Spec::v2025})
    for (bool dark : {false,true}) {
        const e::Config config{seed,variant,dark,0.,spec,e::Catalog::ruby};
        const auto src = k::acquire(config);
        const auto values = k::resolve(src);
        check(values.main.size() == 15 && values.opposite.size() == 15,
              "missing resolved Google role");
        const auto document = k::map(values);
        const auto legacy = k::map(src);
        check(document.colors.size() == 172, "KDE colors incomplete");
        check(k::serialize(document) == k::serialize(legacy), "KDE colors changed");
        check(k::mapping_tsv(document) == k::mapping_tsv(legacy), "provenance changed");
        for (const auto& entry : document.colors) {
            check(unique.contains(entry.role), "unrequested role consumed");
            const auto& bundle = entry.context == k::Context::main ? values.main : values.opposite;
            check(entry.argb == bundle.at(entry.role), "role color changed");
        }
        auto incomplete = values;
        incomplete.main.erase("primary");
        bool rejected = false;
        try { (void)k::map(incomplete); }
        catch (const e::Unsupported&) { rejected = true; }
        check(rejected, "missing required role silently accepted");
    }

    // Independent producer: OUTPUT maps explicit values without asking the Engine.
    e::Config config{0xff4285f4,e::Variant::tonal_spot,false,0.,e::Spec::v2025,e::Catalog::ruby};
    k::RoleValues values{config,e::Spec::v2025,{}, {}};
    for (const auto role : requested) {
        values.main.emplace(role, 0xff102030u);
        values.opposite.emplace(role, 0xff405060u);
    }
    const auto doc = k::map(values);
    check(k::entry(doc,"Colors:Window","BackgroundNormal").argb == 0xff102030u,
          "main context source ignored");
    check(k::entry(doc,"Colors:Tooltip","BackgroundNormal").argb == 0xff405060u,
          "opposite context source ignored");
    std::cout << "PASS output role contract, no changes to 172 KDE assignments\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL " << e.what() << '\n';
    return 1;
}
