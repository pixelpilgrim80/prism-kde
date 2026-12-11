#ifndef MONET_TEMPERATURE_H
#define MONET_TEMPERATURE_H
#include "hct.h"
namespace monet::detail {
double raw_temperature(Hct color);
Hct temperature_complement(Hct input);
Hct fix_disliked(Hct color);
}
#endif
