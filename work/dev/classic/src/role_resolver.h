#ifndef MONET_ROLE_RESOLVER_H
#define MONET_ROLE_RESOLVER_H
#include "dynamic_tone_delta.h"
#include <functional>
#include <memory>
namespace monet::integration {
struct Role;
using RolePtr = std::shared_ptr<const Role>;
struct Pair { RolePtr a, b; double delta; TonePolarity polarity; bool stay; DeltaConstraint constraint; };
// Private executable definitions. Pointer identity is instance identity; factories
// construct new instances. No registry, graph, tone cache or diagnostic protocol.
struct Role {
    std::string name;
    bool is_background = false;
    std::function<double(const PaletteSet&)> base;
    std::function<const TonalPalette&(const PaletteSet&)> palette;
    std::function<RolePtr(const PaletteSet&)> background, second;
    std::function<std::optional<ContrastCurve>(const PaletteSet&)> curve;
    std::function<std::optional<Pair>(const PaletteSet&)> pair;
    std::function<double(const PaletteSet&)> chroma_multiplier;
    std::function<std::optional<double>(const PaletteSet&)> opacity;
};
double resolve_tone(const Role&, const PaletteSet&);
RolePtr catalog(std::string_view, SpecVersion);
bool supported(std::string_view, SpecVersion) noexcept;
}
#endif
