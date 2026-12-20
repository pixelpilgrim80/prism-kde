// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef MONET_KDE_COLORS_H
#define MONET_KDE_COLORS_H
#include <monet/engine.h>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>
namespace monet::kde {
enum class Category { direct, policy };
enum class Context { main, opposite };
struct Source {
    engine::Config config;
    engine::Scheme main, opposite;
};
// Contract ENGINE -> OUTPUT: only named Google roles, not Engine implementation details.
// Output requests the names listed by required_roles(). A producer resolves them
// for the main and opposite Light/Dark contexts before calling map().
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
// No Qt/KDE dependency. Source API R1; no final ABI promise.
// Exact Google roles consumed by the existing KDE mapping (ordered, stable).
std::span<const std::string_view> required_roles() noexcept;
// Compatibility bridge for current Classic callers; not part of the KDE translator.
Source acquire(engine::Config);
RoleValues resolve(const Source&);
Document map(const Source&); // legacy source API, delegates to map(RoleValues)
Document map(const RoleValues&); // pure translator: no Engine::Scheme calls
std::string serialize(const Document&);
std::string mapping_tsv(const Document&);
const Entry& entry(const Document&,std::string_view group,std::string_view key);
struct Contrast {
    std::string group, foreground, background, classification;
    double ratio, minimum; // minimum=0: no numeric requirement for this pair
    bool meets;
};
// WCAG 2.2 relative sRGB luminance; reporting never mutates source colors.
double contrast_ratio(std::uint32_t,std::uint32_t);
std::vector<Contrast> audit(const Document&);
}
#endif
