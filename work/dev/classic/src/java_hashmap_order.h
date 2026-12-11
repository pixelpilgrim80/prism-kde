#ifndef MONET_JAVA_HASHMAP_ORDER_H
#define MONET_JAVA_HASHMAP_ORDER_H
#include "raster.h"
namespace monet::detail {
// Iteration order of a default integer-key HashMap populated with put/putIfAbsent.
std::vector<Argb> java_hashmap_put_order(std::span<const Argb> insertion_order);
}
#endif
