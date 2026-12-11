#include "palette_engine.h"
#include "temperature.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
namespace monet {
namespace detail {
double piecewise_hue(double hue,std::span<const double> limits,std::span<const double> values) {
    const auto n=std::min(limits.empty()?0:limits.size()-1,values.size());
    for(std::size_t i=0;i<n;++i)if(hue>=limits[i]&&hue<limits[i+1])return sanitize_hue(values[i]);
    return hue;
}
double rotated_hue(double hue,std::span<const double> limits,std::span<const double> values) {
    const auto n=std::min(limits.empty()?0:limits.size()-1,values.size());
    return sanitize_hue(hue+(n==0?0:piecewise_hue(hue,limits,values)));
}
}
namespace {
double rotate(double h,std::initializer_list<double> limits,std::initializer_list<double> values){return detail::rotated_hue(h,std::span(limits.begin(),limits.size()),std::span(values.begin(),values.size()));}
double piece(double h,std::initializer_list<double> limits,std::initializer_list<double> values){return detail::piecewise_hue(h,std::span(limits.begin(),limits.size()),std::span(values.begin(),values.size()));}
using HC=std::pair<double,double>;
std::array<HC,6> recipe21(Variant v,Hct s) {
    const double h=s.hue,c=s.chroma;const HC error{25,84};
    switch(v) {
    case Variant::monochrome:return {{{h,0},{h,0},{h,0},{h,0},{h,0},error}};
    case Variant::neutral:return {{{h,12},{h,8},{h,16},{h,2},{h,2},error}};
    case Variant::tonal_spot:return {{{h,36},{h,16},{detail::sanitize_hue(h+60),24},{h,6},{h,8},error}};
    case Variant::vibrant:return {{{h,200},{rotate(h,{0,41,61,101,131,181,251,301,360},{18,15,10,12,15,18,15,12,12}),24},{rotate(h,{0,41,61,101,131,181,251,301,360},{35,30,20,25,30,35,30,25,25}),32},{h,10},{h,12},error}};
    case Variant::expressive:return {{{detail::sanitize_hue(h+240),40},{rotate(h,{0,21,51,121,151,191,271,321,360},{45,95,45,20,45,90,45,45,45}),24},{rotate(h,{0,21,51,121,151,191,271,321,360},{120,120,20,45,20,15,20,120,120}),32},{detail::sanitize_hue(h+15),8},{detail::sanitize_hue(h+15),12},error}};
    case Variant::fidelity:return {{{h,c},{h,std::max(c-32,c*.5)},{0,0},{h,c/8},{h,c/8+4},error}};
    case Variant::rainbow:return {{{h,48},{h,16},{detail::sanitize_hue(h+60),24},{h,0},{h,0},error}};
    case Variant::fruit_salad:return {{{detail::sanitize_hue(h-50),48},{detail::sanitize_hue(h-50),36},{h,36},{h,10},{h,16},error}};
    default:throw UnsupportedPaletteBranch("Content/CMF palette reconstruction unavailable");
    }
}
std::array<HC,6> recipe25(Variant v,Hct s,bool dark) {
    const double h=s.hue;
    const double error=piece(h,{0,3,13,23,33,43,153,273,360},{12,22,32,12,22,32,22,12});
    switch(v) {
    case Variant::neutral:return {{{h,detail::is_blue(h)?12:8},{h,detail::is_blue(h)?6:4},{rotate(h,{0,38,105,161,204,278,333,360},{-32,26,10,-39,24,-15,-32}),20},{h,1.4},{h,1.4*2.2},{error,50}}};
    case Variant::tonal_spot:return {{{h,dark?26:32},{h,16},{rotate(h,{0,20,71,161,333,360},{-40,48,-32,40,-32}),28},{h,5},{h,5*1.7},{error,60}}};
    case Variant::vibrant:{const double nh=rotate(h,{0,38,105,140,333,360},{-14,10,-14,10,-14});return {{{h,74},{nh,56},{rotate(h,{0,38,71,105,140,161,253,333,360},{-72,35,24,-24,62,50,62,-72}),56},{nh,28},{nh,36.120000000000005},{error,80}}};}
    case Variant::expressive:{const double nh=rotate(h,{0,71,124,253,278,300,360},{10,0,10,0,10,0});const double nc=dark?(detail::is_yellow(nh)?6:14):18;return {{{h,dark?36:48},{rotate(h,{0,105,140,204,253,278,300,333,360},{-160,155,-100,96,-96,-156,-165,-160}),dark?16:24},{rotate(h,{0,105,140,204,253,278,300,333,360},{-165,160,-105,101,-101,-160,-170,-165}),48},{nh,nc},{nh,nc*((nh<105||nh>=125)?2.3:1.6)},{error,64}}};}
    default:return recipe21(v,s);
    }
}
}
SpecVersion effective_spec(Variant v,SpecVersion requested) {
    if(v<Variant::monochrome||v>Variant::cmf)throw std::invalid_argument("unknown variant");
    if(requested<SpecVersion::spec_2021||requested>SpecVersion::spec_2026)throw std::invalid_argument("unknown spec");
    if(v==Variant::cmf)return requested;
    if(v!=Variant::neutral&&v!=Variant::tonal_spot&&v!=Variant::vibrant&&v!=Variant::expressive)return SpecVersion::spec_2021;
    return requested==SpecVersion::spec_2026?SpecVersion::spec_2025:requested;
}
PaletteSet generate_palettes(PaletteConfig input) {
    const auto spec=effective_spec(input.variant,input.requested_spec);
    if(input.platform!=Platform::phone&&input.platform!=Platform::watch)throw std::invalid_argument("unknown platform");
    if(!std::isfinite(input.contrast))throw std::invalid_argument("nonfinite contrast");
    if(input.variant==Variant::cmf)throw UnsupportedPaletteBranch("CMF requires unresolved multi-seed tertiary/error recipe");
    if(input.variant==Variant::content)throw UnsupportedPaletteBranch("Content analogous-color control flow is incomplete in recovered decompilation");
    if(input.seed_policy!=SeedPolicy::as_supplied&&input.seed_policy!=SeedPolicy::ruby_color_scheme)throw std::invalid_argument("unknown seed policy");
    auto seed=Hct::from_argb(input.seed);
    if(input.seed_policy==SeedPolicy::ruby_color_scheme&&(input.seed.value()==0||(input.variant!=Variant::content&&seed.chroma<5)))seed=Hct::from_argb(Argb(0xff1b6ef3));
    const auto hc=spec==SpecVersion::spec_2021?recipe21(input.variant,seed):recipe25(input.variant,seed,input.dark);
    const auto palette=[&](std::size_t i){return TonalPalette::from_hue_chroma(hc[i].first,hc[i].second);};
    auto tertiary=input.variant==Variant::fidelity?TonalPalette::from_hct(detail::fix_disliked(detail::temperature_complement(seed))):palette(2);
    return {input,spec,seed,palette(0),palette(1),std::move(tertiary),palette(3),palette(4),palette(5),"ruby-palette-host-reconstruction-3d-v1"};
}
}
