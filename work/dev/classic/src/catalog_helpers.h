#ifndef MONET_CATALOG_HELPERS_H
#define MONET_CATALOG_HELPERS_H
#include "semantic_catalog.h"
#include "monet/engine.h"
#include "contrast.h"
#include "temperature.h"
#include <algorithm>
#include <cmath>
namespace monet::integration::catalog_helpers {
inline bool is_mono(const PaletteSet& s){return s.input.variant==Variant::monochrome;}
inline bool is_fidelity(const PaletteSet& s){return s.input.variant==Variant::fidelity || s.input.variant==Variant::content;}
inline bool is_cyan(double h){return h>=170 && h<207;}
inline double lerp(double a,double b,double t){return t*b+(1-t)*a;}
inline Hct hct_at(double h,double c,double t) {
    // Original HctSolver returns grayscale at either end, including helper probes
    // at -1/101. The public core Hct entry keeps its stricter finite domain.
    return Hct::from(h,c,std::clamp(t,0.,100.));
}
inline double base_tone(std::string_view n,const PaletteSet& s){return catalog_role(n,s.effective_spec)->base(s);}
inline double resolved(std::string_view n,const PaletteSet& s){return resolve_tone(*catalog_role(n,s.effective_spec),s);}
inline RolePtr highest(const PaletteSet& s){return catalog_role(s.input.dark?"surface_bright":"surface_dim",s.effective_spec);}
inline PaletteSet from_scheme(const PaletteSet& s){auto copy=s;copy.input.dark=false;copy.input.contrast=0.;copy.input.requested_spec=copy.effective_spec;return copy;}
double t_max_c(const TonalPalette&,double low=0,double high=100,double multiplier=1);
double t_min_c(const TonalPalette&,double low,double high);
ContrastCurve curve25(double);
}
#endif
