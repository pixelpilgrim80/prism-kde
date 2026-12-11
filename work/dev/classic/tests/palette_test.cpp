#include "palette_engine.h"
#include "temperature.h"
#include <bit>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace monet;
namespace {
constexpr std::array<int,15> tones{0,1,10,20,30,40,50,60,70,80,90,95,98,99,100};
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class E=std::exception,class F>void rejects(F f){bool caught=false;try{f();}catch(const E&){caught=true;}check(caught,"expected error");}
PaletteConfig config(Variant v=Variant::tonal_spot,SpecVersion spec=SpecVersion::spec_2026) {return {Argb(0xffff0000),v,spec,Platform::phone,false,0,SeedPolicy::as_supplied};}
void print(const TonalPalette& p,std::ostream& out){out<<' '<<std::bit_cast<std::uint64_t>(p.hue())<<' '<<std::bit_cast<std::uint64_t>(p.chroma())<<' '<<p.key_color().argb.value();for(int t:tones)out<<' '<<p.tone(t).value();}
void dump(std::ostream& out=std::cout) {
    std::ifstream in(std::string(MONET_FIXTURE_DIR)+"/palettes-input.txt");check(in.good(),"missing palette corpus");
    std::string kind;int id;
    while(in>>kind>>id) {
        if(kind=="H") {
            double h,c,t;in>>h>>c>>t;const auto value=Hct::from(h,c,t);
            out<<"H "<<id<<' '<<value.argb.value()<<' '<<std::bit_cast<std::uint64_t>(value.hue)<<' '<<std::bit_cast<std::uint64_t>(value.chroma)<<' '<<std::bit_cast<std::uint64_t>(value.tone)<<'\n';
        } else if(kind=="T") {
            double h,c;in>>h>>c;out<<"T "<<id;print(TonalPalette::from_hue_chroma(h,c),out);out<<'\n';
        } else {
            std::uint32_t argb;int v,spec,platform,dark,policy;double contrast;in>>argb>>v>>spec>>platform>>dark>>contrast>>policy;
            auto value=generate_palettes({Argb(argb),static_cast<Variant>(v),static_cast<SpecVersion>(spec),static_cast<Platform>(platform),dark!=0,contrast,static_cast<SeedPolicy>(policy)});
            out<<"P "<<id<<' '<<static_cast<int>(value.effective_spec)<<' '<<value.source.argb.value();
            for(const auto* p:{&value.primary,&value.secondary,&value.tertiary,&value.neutral,&value.neutral_variant,&value.error})print(*p,out);
            out<<'\n';
        }
    }
    check(in.eof(),"malformed palette corpus");
}
void hct_test() {
    check(Hct::from(0,100,0).argb==Argb(0xff000000)&&Hct::from(0,100,100).argb==Argb(0xffffffff),"tone endpoints");
    check(Hct::from(-30,50,50).argb==Hct::from(330,50,50).argb,"hue wrapping");
    check(Hct::from(720,50,50).argb==Hct::from(0,50,50).argb,"hue multiple rotations");
    std::uint32_t state=1234;
    for(int i=0;i<512;++i) {
        state=state*1664525U+1013904223U;const auto color=Argb(0xff000000U|(state&0xffffff));const auto h=Hct::from_argb(color);
        check(Hct::from(h.hue,h.chroma,h.tone).argb==color,"exact RGB HCT roundtrip");
    }
    const auto high=Hct::from(27,200,90);check(high.chroma<200&&high.tone>80,"gamut maps high chroma");
    const auto alpha=Hct::from_argb(Argb(0x00123456));check(alpha.argb==Argb(0x00123456),"forward preserves alpha pattern");
    check((Hct::from(alpha.hue,alpha.chroma,alpha.tone).argb.value()>>24)==255,"inverse opaque");
    rejects([&]{Hct::from(0,201,50);});rejects([&]{Hct::from(0,1,-1);});rejects([&]{Hct::from(std::numeric_limits<double>::quiet_NaN(),1,50);});
}
void tonal_test() {
    const auto p=TonalPalette::from_hue_chroma(110,84);
    const auto a=p.tone(98).value(),b=p.tone(100).value();std::uint32_t expected=0xff000000;
    for(unsigned s:{0U,8U,16U})expected|=(((((a>>s)&255)+((b>>s)&255)+1)/2)<<s);
    check(p.tone(99)==Argb(expected),"yellow T99 channel midpoint");
    check(p.get_hct(99).argb==p.tone(99),"getHct yellow uses special tone");
    check(p.tone(99)!=Hct::from(110,84,99).argb,"yellow exception distinguishes direct solver");
    const auto plain=TonalPalette::from_hue_chroma(125,84);check(plain.tone(99)==Hct::from(125,84,99).argb,"upper yellow boundary excluded");
    const auto shades=p.ruby_shades();check(shades[2].first==50&&shades[2].second==p.tone(95)&&shades[7].second==p.tone(50),"Ruby shades separate from tone");
    check(p.key_color().chroma>0&&p.key_color().tone>0&&p.key_color().tone<100,"key color found in gamut");
    const auto key=Hct::from(120,40,30);check(TonalPalette::from_hct(key).key_color().argb==key.argb,"explicit key is not searched again");
    rejects([&]{p.tone(101);});
}
void spec_test() {
    for(int v=0;v<=9;++v) {
        const auto variant=static_cast<Variant>(v);const auto actual=effective_spec(variant,SpecVersion::spec_2026);
        const auto expected=v==9?SpecVersion::spec_2026:(v>=1&&v<=4?SpecVersion::spec_2025:SpecVersion::spec_2021);
        check(actual==expected,"requested/effective spec table");
    }
    for(int i=0;i<3;++i)for(auto v:{Variant::content,Variant::cmf})rejects<UnsupportedPaletteBranch>([&]{generate_palettes(config(v,static_cast<SpecVersion>(i)));});
    rejects([&]{effective_spec(static_cast<Variant>(-1),SpecVersion::spec_2026);});
}
void recipe_test() {
    auto c=config();const auto light=generate_palettes(c);c.dark=true;const auto dark=generate_palettes(c);
    check(light.primary.chroma()==32&&dark.primary.chroma()==26,"2025 Tonal Spot light/dark chroma");
    check(light.error.chroma()==60&&light.effective_spec==SpecVersion::spec_2025,"2025 error and effective spec");
    c.requested_spec=SpecVersion::spec_2021;const auto old=generate_palettes(c);check(old.primary.chroma()==36&&old.error.hue()==25&&old.error.chroma()==84,"2021 recipes preserved");
    c=config(Variant::expressive);const auto ex=generate_palettes(c);check(ex.primary.chroma()==48,"2025 expressive source primary hue");
    c=config();c.seed=Argb(0xff777777);c.seed_policy=SeedPolicy::ruby_color_scheme;const auto sanitized=generate_palettes(c);check(sanitized.source.argb==Argb(0xff1b6ef3)&&sanitized.input.seed==c.seed,"explicit Ruby seed sanitization");
    c.seed_policy=SeedPolicy::as_supplied;check(generate_palettes(c).source.argb==c.seed,"direct source preserves neutral");
    const std::array<double,3> limits{0,105,360};const std::array<double,2> rotations{10,-10};
    check(detail::rotated_hue(105,limits,rotations)==95,"piecewise lower inclusive boundary");
    check(detail::rotated_hue(std::nextafter(105.0,0.0),limits,rotations)>105,"immediately below boundary");
    check(detail::rotated_hue(12,{}, {})==12,"empty rotations identity");
    const auto baseline=generate_palettes(config());auto other=config();other.platform=Platform::watch;other.contrast=2.5;const auto changed=generate_palettes(other);
    check(changed.input.platform==Platform::watch&&changed.input.contrast==2.5&&baseline.primary.tone(50)==changed.primary.tone(50),"platform/contrast metadata without role effects");
}
void temperature_test() {
    const auto seed=Hct::from_argb(Argb(0xffff0000));const auto complement=detail::temperature_complement(seed);
    check(complement.argb!=seed.argb&&std::isfinite(detail::raw_temperature(complement)),"thermal complement");
    const auto p=generate_palettes(config(Variant::fidelity));check(p.tertiary.key_color().argb==detail::fix_disliked(complement).argb,"Fidelity uses corrected complement as key");
}
void fixtures() {
    std::ifstream expected(std::string(MONET_FIXTURE_DIR)+"/palettes-host-java.txt");check(expected.good(),"missing Java expected");
    std::ostringstream actual;dump(actual);std::istringstream got(actual.str());std::string e,a;
    while(std::getline(expected,e)) {
        check(static_cast<bool>(std::getline(got,a)),"missing record");std::istringstream ee(e),aa(a);std::vector<std::string> x,y;std::string s;
        while(ee>>s)y.push_back(s);while(aa>>s)x.push_back(s);check(x.size()==y.size(),"record shape");
        if(x[0]=="H")check(x[2]==y[2],"HCT ARGB mismatch");
        else {
            const std::size_t start=x[0]=="T"?2:4;
            if(start==4)check(x[2]==y[2]&&x[3]==y[3],"effective spec/seed mismatch");
            for(std::size_t i=start;i<x.size();i+=18)for(std::size_t j=i+2;j<i+18;++j)check(x[j]==y[j],"palette key or sample ARGB mismatch");
        }
    }
    check(!std::getline(got,a),"unexpected extra record");
}
void repeat(){std::ostringstream first;dump(first);for(int i=0;i<2;++i){std::ostringstream next;dump(next);check(first.str()==next.str(),"reproducibility including double bits");}}
}
int main(int argc,char** argv){try{const std::string s=argc==2?argv[1]:"";if(s=="--dump")dump();else if(s=="hct")hct_test();else if(s=="tonal")tonal_test();else if(s=="spec")spec_test();else if(s=="recipes")recipe_test();else if(s=="temperature")temperature_test();else if(s=="fixtures")fixtures();else if(s=="repeat")repeat();else throw std::runtime_error("unknown case");}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
