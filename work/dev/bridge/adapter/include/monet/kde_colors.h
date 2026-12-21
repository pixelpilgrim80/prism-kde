// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef MONET_KDE_COLORS_H
#define MONET_KDE_COLORS_H
#include <cstdint>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace monet::engine {
enum class Variant { monochrome, neutral, tonal_spot, vibrant, expressive, fidelity,
                     content, rainbow, fruit_salad, cmf };
enum class Spec { v2021, v2025, v2026 };
enum class Catalog { integration_r1, ruby };
struct Config {
    std::uint32_t seed_argb;
    Variant variant = Variant::expressive;
    bool dark = false;
    double contrast = 0.0;
    Spec spec = Spec::v2025;
    Catalog catalog = Catalog::ruby;
};
class Unsupported : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};
}  // namespace monet::engine

namespace monet::kde {
enum class Category { direct, policy };
enum class Context { main, opposite };
// Contract ENGINE -> OUTPUT: only named Material/functional roles.
struct RoleValues {
    engine::Config config;
    engine::Spec effective_spec;
    std::map<std::string, std::uint32_t> main, opposite;
};
struct Entry {
    std::string group, key, role;
    Context context;
    Category category;
    std::uint32_t argb;
};
struct Setting { std::string group, key, value; };
struct Document {
    engine::Config config;
    engine::Spec effective_spec;
    std::vector<Entry> colors;
    std::vector<Setting> settings;
};
// Exact roles consumed by the KDE 5.3.10 semantic mapping (ordered, stable).
std::span<const std::string_view> required_roles() noexcept;
Document map(const RoleValues&);
std::string serialize(const Document&);
std::string mapping_tsv(const Document&);
const Entry& entry(const Document&, std::string_view group, std::string_view key);
struct Contrast {
    std::string group, foreground, background, classification;
    double ratio, minimum;
    bool meets;
};
double contrast_ratio(std::uint32_t, std::uint32_t);
std::vector<Contrast> audit(const Document&);
}  // namespace monet::kde
#endif
