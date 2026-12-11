#ifndef MONET_TONAL_PALETTE_H
#define MONET_TONAL_PALETTE_H
#include "hct.h"
#include <array>
#include <utility>
namespace monet {
class TonalPalette final {
public:
    static TonalPalette from_hue_chroma(double hue,double chroma);
    static TonalPalette from_hct(Hct key);
    double hue() const noexcept {return hue_;}
    double chroma() const noexcept {return chroma_;}
    const Hct& key_color() const noexcept {return key_;}
    Argb tone(int tone) const;
    Hct get_hct(double tone) const;
    // Android shade keys are distinct from HCT tone, including shade 50 -> T95.
    std::array<std::pair<int,Argb>,13> ruby_shades() const;
private:
    TonalPalette(double h,double c,Hct key):hue_(h),chroma_(c),key_(key){}
    double hue_,chroma_;
    Hct key_;
};
}
#endif
