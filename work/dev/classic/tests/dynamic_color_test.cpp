#include "dynamic_color.h"
#include <bit>
#include <cmath>
#include <iostream>
#include <fstream>
#include <limits>
#include <string>
using namespace monet;
void check(bool b) { if (!b) throw std::runtime_error("DynamicColor assertion failed"); }
template<class E, class F> void rejects(F f) { bool caught=false; try { f(); } catch(const E&) {caught=true;} check(caught); }
int main(int argc, char** argv) {
 try {
    const std::string mode = argc>1 ? argv[1] : "";
    if (mode == "curve_dump") {
        std::uint64_t a,b,c,d,x;
        while(std::cin>>a>>b>>c>>d>>x) {
            const ContrastCurve curve{std::bit_cast<double>(a),std::bit_cast<double>(b),std::bit_cast<double>(c),std::bit_cast<double>(d)};
            std::cout<<std::bit_cast<std::uint64_t>(curve.get(std::bit_cast<double>(x)))<<'\n';
        }
    } else if (mode == "curve") {
        const ContrastCurve c{1,3,7,21};
        for (auto [level,expected] : {std::pair{-2.,1.}, {-1.,1.}, {-.5,2.}, {0.,3.}, {.25,5.}, {.5,7.}, {.75,14.}, {1.,21.}, {2.5,21.}})
            check(c.get(level)==expected);
        rejects<std::invalid_argument>([&]{c.get(std::numeric_limits<double>::quiet_NaN());});
        rejects<std::invalid_argument>([]{ContrastCurve{1,2,3,std::numeric_limits<double>::infinity()}.get(0);});
    } else if (mode == "role" || mode == "dump") {
        const auto role=DynamicColor::named("primary_palette_key_color");
        std::ifstream expected;
        if(mode=="role") {
            expected.open(std::string(MONET_FIXTURE_DIR)+"/dynamic-color-host-java.txt");
            check(expected.good());
        }
        int id=0;
        for (int v=0;v<9;++v) {if(v==6)continue;
            for(int spec=0;spec<3;++spec) for(bool dark:{false,true}) for(double contrast:{-2.,-1.,-.5,0.,.5,1.,2.5}) for(auto platform:{Platform::phone,Platform::watch}) {
                const auto p=generate_palettes({Argb(0xff1b6ef3),static_cast<Variant>(v),static_cast<SpecVersion>(spec),platform,dark,contrast,SeedPolicy::as_supplied});
                const auto r=role.resolve(p);
                check(r.tone==p.primary.key_color().tone);
                check(r.sampled.argb==p.primary.get_hct(r.tone).argb);
                check(r.effective_spec==p.effective_spec && role.name()=="primary_palette_key_color");
                if(mode=="role") {
                    int expected_id; std::uint32_t expected_argb;
                    check(static_cast<bool>(expected>>expected_id>>expected_argb));
                    check(expected_id==id && expected_argb==r.sampled.argb.value());
                }
                if(mode=="dump") {
                    // Supply identical palette parameters/key tone to isolate DynamicColor
                    // from already documented HCT/libm differences of phase 3D.
                    std::cout<<id<<' '<<static_cast<int>(p.effective_spec)<<' '<<dark<<' '<<std::bit_cast<std::uint64_t>(contrast)<<' '<<std::bit_cast<std::uint64_t>(p.primary.hue())<<' '<<std::bit_cast<std::uint64_t>(p.primary.chroma())<<' '<<std::bit_cast<std::uint64_t>(r.tone)<<' '<<r.sampled.argb.value()<<'\n';
                }
                ++id;
            }
        }
        if(mode=="role") {std::string extra;check(!(expected>>extra));}
    } else if(mode=="unsupported") {
        rejects<UnsupportedDynamicColor>([]{DynamicColor::named("primary");});
        rejects<UnsupportedDynamicColor>([]{DynamicColor(static_cast<DynamicRole>(99));});
        auto p=generate_palettes({Argb(0xff1b6ef3),Variant::tonal_spot,SpecVersion::spec_2026,Platform::phone,false,0,SeedPolicy::as_supplied});
        const auto role=DynamicColor::named("primary_palette_key_color");
        p.input.contrast=std::numeric_limits<double>::infinity();
        rejects<std::invalid_argument>([&]{role.resolve(p);});
        p.input.contrast=0;
        p.input.platform=static_cast<Platform>(99);
        rejects<std::invalid_argument>([&]{role.resolve(p);});
        p.input.platform=Platform::phone;
        for(auto variant:{Variant::content,Variant::cmf}) {
            p.input.variant=variant;
            p.effective_spec=effective_spec(variant,p.input.requested_spec);
            rejects<UnsupportedDynamicColor>([&]{role.resolve(p);});
        }
        p.input.variant=Variant::tonal_spot;
        p.effective_spec=SpecVersion::spec_2026;
        rejects<std::invalid_argument>([&]{DynamicColor::named("primary_palette_key_color").resolve(p);});
    } else throw std::runtime_error("unknown case");
    return 0;
 } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
