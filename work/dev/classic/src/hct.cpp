#include "hct.h"
#include "cam16_internal.h"
#include <cmath>
namespace monet {
namespace detail {
double sanitize_hue(double h) {h=std::fmod(h,360.0);return h<0?h+360.0:h;}
bool is_yellow(double h) {return h>=105.0&&h<125.0;}
bool is_blue(double h) {return h>=250.0&&h<270.0;}
double linearized(unsigned c) {return seed_linearized(c);}
double lab_f(double x) {return x>.008856451679035631?std::pow(x,1.0/3.0):(x*903.2962962962963+16.0)/116.0;}
double y_from_tone(double t) {const double f=(t+16.0)/116.0;double y=f*f*f;if(y<=.008856451679035631)y=(f*116.0-16.0)/903.2962962962963;return y*100.0;}
}
Hct Hct::from_argb(Argb color) {
    const auto cam=seed_cam16(color);const auto c=color.value();
    // Same matrixMultiply ordering as recovered libmonet ColorUtils.
    const double y=.0722*detail::linearized(c&255)+.7152*detail::linearized((c>>8)&255)+.2126*detail::linearized((c>>16)&255);
    return {color,cam.hue,cam.chroma,detail::lab_f(y/100.0)*116.0-16.0};
}
Hct Hct::from(double hue,double chroma,double tone) {return from_argb(detail::solve_hct(hue,chroma,tone));}
}
