#ifndef MONET_HCT_H
#define MONET_HCT_H
#include "cam16.h"
namespace monet {
struct Hct {
    Argb argb;
    double hue;
    double chroma;
    double tone;
    static Hct from_argb(Argb argb);
    // Finite hue, chroma 0..200, tone 0..100. Opaque sRGB result.
    static Hct from(double hue,double chroma,double tone);
};
namespace detail {
double sanitize_hue(double hue);
bool is_yellow(double hue);
bool is_blue(double hue);
double linearized(unsigned channel);
double lab_f(double value);
double y_from_tone(double tone);
Argb solve_hct(double hue,double chroma,double tone);
}
}
#endif
