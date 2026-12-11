#ifndef MONET_CAM16_INTERNAL_H
#define MONET_CAM16_INTERNAL_H
namespace monet::detail {
struct SeedViewingConditions { double n,aw,nbb,c,fl,z; };
SeedViewingConditions seed_viewing_conditions();
double seed_linearized(unsigned channel);
}
#endif
