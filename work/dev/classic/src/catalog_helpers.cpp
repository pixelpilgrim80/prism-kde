#include "catalog_helpers.h"
namespace monet::integration::catalog_helpers {
namespace {
double best(double h,double c,double t,bool decreasing) {
    auto color=hct_at(h,c,t);double best_t=t;
    while(color.chroma<c && t>=0 && t<=100) {
        t+=decreasing?-1.:1.;const auto next=hct_at(h,c,t);
        if(color.chroma<next.chroma){best_t=t;color=next;}
    }
    return best_t;
}
}
double t_max_c(const TonalPalette& p,double low,double high,double multiplier) {
    const double value=best(p.hue(),p.chroma()*multiplier,100,true);
    return value<low?low:(value>high?high:value);
}
double t_min_c(const TonalPalette& p,double low,double high) {
    const double value=best(p.hue(),p.chroma(),0,false);
    return value<low?low:(value>high?high:value);
}
ContrastCurve curve25(double d) {
    if(d==1.5)return {1.5,1.5,3,5.5};
    if(d==3)return {3,3,4.5,7};
    if(d==4.5)return {4.5,4.5,7,11};
    if(d==6)return {6,6,7,11};
    if(d==7)return {7,7,11,21};
    if(d==9)return {9,9,11,21};
    if(d==11)return {11,11,21,21};
    if(d==21)return {21,21,21,21};
    return {d,d,7,21};
}
}
namespace monet::integration {
bool catalog_supported(std::string_view n,const PaletteSet& s) {
    if(s.effective_spec==SpecVersion::spec_2026)return false;
    const auto names=catalog_names(s.effective_spec);
    return std::find(names.begin(),names.end(),n)!=names.end();
}
std::uint32_t resolve_argb(const Role& r,const PaletteSet& s) {
    const auto& p=r.palette(s);const double tone=resolve_tone(r,s);
    const double m=s.effective_spec==SpecVersion::spec_2021 || !r.chroma_multiplier?1:r.chroma_multiplier(s);
    auto color=m==1?p.get_hct(tone):
        (tone==99 && detail::is_yellow(p.hue())?TonalPalette::from_hue_chroma(p.hue(),p.chroma()*m).get_hct(tone):Hct::from(p.hue(),p.chroma()*m,tone));
    auto argb=color.argb.value();
    if(r.opacity && r.opacity(s)) {
        const auto alpha=r.opacity(s);
        if(!alpha)throw engine::Unsupported("null repeated opacity");
        const double rounded=std::floor(*alpha*255.+.5);
        const auto a=static_cast<std::uint32_t>(std::clamp(rounded,0.,255.));
        argb=(argb&0xffffffu)|(a<<24);
    }
    return argb;
}
}
