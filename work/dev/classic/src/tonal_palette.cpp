#include "tonal_palette.h"
#include <cmath>
#include <map>
#include <stdexcept>
namespace monet {
TonalPalette TonalPalette::from_hct(Hct key) {return TonalPalette(key.hue,key.chroma,key);}
TonalPalette TonalPalette::from_hue_chroma(double h,double c) {
    // Validate before the key-color search, including NaN.
    (void)Hct::from(h,c,50);
    std::map<int,double> cache;
    const auto max_chroma=[&](int t) {auto it=cache.find(t);if(it==cache.end())it=cache.emplace(t,Hct::from(h,200,t).chroma).first;return it->second;};
    int lo=0,hi=100;
    while(lo<hi) {
        const int mid=(lo+hi)/2;
        const bool ascending=max_chroma(mid)<max_chroma(mid+1);
        if(max_chroma(mid)>=c-.01) {
            if(std::abs(lo-50)<std::abs(hi-50))hi=mid;
            else {if(lo==mid)break;lo=mid;}
        } else if(ascending)lo=mid+1;else hi=mid;
    }
    return TonalPalette(h,c,Hct::from(h,c,lo));
}
Argb TonalPalette::tone(int t) const {
    if(t<0||t>100)throw std::out_of_range("palette tone outside 0..100");
    if(t==99&&detail::is_yellow(hue_)) {
        const auto a=tone(98).value(),b=tone(100).value();
        const auto avg=[&](unsigned shift){return ((((a>>shift)&255)+((b>>shift)&255)+1)/2)<<shift;};
        return Argb(0xff000000U|avg(16)|avg(8)|avg(0));
    }
    return Hct::from(hue_,chroma_,t).argb;
}
Hct TonalPalette::get_hct(double t) const {
    if(t==99&&detail::is_yellow(hue_))return Hct::from_argb(tone(99));
    return Hct::from(hue_,chroma_,t);
}
std::array<std::pair<int,Argb>,13> TonalPalette::ruby_shades() const {
    return {{{0,tone(100)},{10,tone(99)},{50,tone(95)},{100,tone(90)},{200,tone(80)},{300,tone(70)},{400,tone(60)},{500,tone(50)},{600,tone(40)},{700,tone(30)},{800,tone(20)},{900,tone(10)},{1000,tone(0)}}};
}
}
