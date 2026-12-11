#ifndef MONET_SEMANTIC_CATALOG_H
#define MONET_SEMANTIC_CATALOG_H
#include "role_resolver.h"
#include <vector>
namespace monet::integration {
RolePtr catalog_role(std::string_view,SpecVersion);
std::vector<std::string_view> catalog_names(SpecVersion);
bool catalog_supported(std::string_view,const PaletteSet&);
std::uint32_t resolve_argb(const Role&,const PaletteSet&);
}
#endif
