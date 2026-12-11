#include "monet/engine.h"
#include "role_resolver.h"
#include <bit>
#include <iostream>
#include <limits>
#include <vector>
using namespace monet;
using namespace monet::integration;
void check(bool x) {if(!x) throw std::runtime_error("integration assertion failed");}
PaletteSet scheme(SpecVersion spec=SpecVersion::spec_2021) {
    return generate_palettes({Argb(0xff4285f4),Variant::tonal_spot,spec,Platform::phone,false,0,SeedPolicy::as_supplied});
}
std::shared_ptr<Role> leaf(std::string n,double t) {
    auto r=std::make_shared<Role>();r->name=std::move(n);r->base=[t](const auto&){return t;};return r;
}
int main(int argc,char** argv) try {
    const std::string op=argc>1?argv[1]:"";
    if(op=="probe") {
        int version,dark,kind;double level;
        while(std::cin>>version>>dark>>level>>kind) {
            auto s=scheme();s.effective_spec=static_cast<SpecVersion>(version);s.input.dark=dark!=0;s.input.contrast=level;
            std::string calls;
            auto tracked=[&](std::string n,double t) {
                auto q=leaf(n,t);q->base=[&,n,t](const auto&){calls+=n+",";return t;};return q;
            };
            auto r=tracked("r",20),b=tracked("b",90),c=tracked("c",80);
            r->pair=[&](const auto&)->std::optional<Pair>{calls+="pair,";return std::nullopt;};
            if(kind>0 && kind<4) {
                r->background=[&](const auto&){calls+="bg,";return b;};
                r->curve=[&](const auto&)->std::optional<ContrastCurve>{calls+="curve,";if(kind==3)return std::nullopt;return ContrastCurve{1,1,1,1};};
                if(kind==2)r->second=[&](const auto&){calls+="second,";return c;};
            }
            if(kind==4) {
                auto a=tracked("a",30);b=tracked("b",70);r->name="a";
                b->background=[&](const auto&){calls+="peerBG,";return c;};
                b->curve=[&](const auto&)->std::optional<ContrastCurve>{calls+="peerCurve,";return ContrastCurve{7,7,7,7};};
                r->pair=[&,a](const auto&)->std::optional<Pair>{calls+="pair,";return Pair{a,b,10,TonePolarity::lighter,true,DeltaConstraint::exact};};
                r->second=[](const auto&)->RolePtr{throw std::runtime_error("unexpected second");};
            }
            const double tone=resolve_tone(*r,s);
            std::cout<<std::bit_cast<std::uint64_t>(tone)<<" "<<calls<<"\n";
        }
        return 0;
    }
    if(op=="dump") {
        unsigned seed;int variant,spec,dark;double contrast;
        while(std::cin>>seed>>variant>>spec>>dark>>contrast) {
            auto s=generate_palettes({Argb(seed),static_cast<Variant>(variant),static_cast<SpecVersion>(spec),Platform::phone,dark!=0,contrast,SeedPolicy::as_supplied});
            for(auto name:{"primary_palette_key_color","surface","surface_dim","surface_bright","on_surface","primary_fixed","primary_fixed_dim","on_primary_fixed"}) {
                if(!supported(name,s.effective_spec)) continue;
                auto r=catalog(name,s.effective_spec);double tone=resolve_tone(*r,s);auto& p=r->palette(s);
                engine::Scheme public_scheme({seed,static_cast<engine::Variant>(variant),dark!=0,contrast,static_cast<engine::Spec>(spec)});
                check(public_scheme.color(name).argb==p.get_hct(tone).argb.value());
                std::cout<<seed<<' '<<variant<<' '<<spec<<' '<<dark<<' '<<std::bit_cast<std::uint64_t>(contrast)<<' '<<name<<' '
                    <<static_cast<int>(s.effective_spec)<<' '<<std::bit_cast<std::uint64_t>(tone)<<' '
                    <<std::bit_cast<std::uint64_t>(p.hue())<<' '<<std::bit_cast<std::uint64_t>(p.chroma())<<' '
                    <<std::bit_cast<std::uint64_t>(s.primary.key_color().tone)<<' '<<p.get_hct(tone).argb.value()<<'\n';
            }
        }return 0;
    }
    if(op=="pipeline" || op=="repeated") {
        for(auto v:{engine::Variant::monochrome,engine::Variant::neutral,engine::Variant::tonal_spot,engine::Variant::vibrant,engine::Variant::expressive,engine::Variant::fidelity,engine::Variant::rainbow,engine::Variant::fruit_salad})
        for(bool dark:{false,true}) for(double c:{-1.,-.5,0.,.5,1.}) {
            engine::Scheme s({0xff4285f4,v,dark,c,engine::Spec::v2021});
            for(auto name:{"surface","on_surface","primary_fixed","primary_fixed_dim","on_primary_fixed"}) {
                auto a=s.color(name),b=s.color(name);check(a.argb==b.argb && (a.argb>>24)==255);
            }
        }
    } else if(op=="versions") {
        for(auto version:{engine::Spec::v2021,engine::Spec::v2025,engine::Spec::v2026}) {
            engine::Scheme s({0xff4285f4,engine::Variant::tonal_spot,true,0,version});
            check(s.effective_spec()==(version==engine::Spec::v2026?engine::Spec::v2025:version));
            check(s.supports("surface"));check(s.color("surface").argb!=0);
            if(version!=engine::Spec::v2021) {check(!s.supports("on_surface"));try{(void)s.color("on_surface");check(false);}catch(const engine::Unsupported&) {}}
        }
        try {engine::Scheme s({0xff4285f4,engine::Variant::cmf,false,0,engine::Spec::v2026});check(false);}catch(const engine::Unsupported&) {}
        try {engine::Scheme s({0,engine::Variant::tonal_spot,false,std::numeric_limits<double>::infinity()});check(false);}catch(const std::invalid_argument&) {}
        try {engine::Scheme s({0,static_cast<engine::Variant>(99)});check(false);}catch(const std::invalid_argument&) {}
    } else if(op=="conditional") {
        for(auto spec:{SpecVersion::spec_2021,SpecVersion::spec_2025,SpecVersion::spec_2026}) {
            auto s=scheme();s.effective_spec=spec;std::vector<std::string> calls;
            auto b=leaf("b",90),c=leaf("c",80),r=leaf("r",20);
            b->base=[&](const auto&){calls.push_back("B");return 90.;};
            c->base=[&](const auto&){calls.push_back("C");return 80.;};
            r->background=[&](const auto&){calls.push_back("bg");return b;};
            r->second=[&](const auto&){calls.push_back("second");return c;};
            r->curve=[&](const auto&)->std::optional<ContrastCurve>{calls.push_back("curve");return std::nullopt;};
            check(resolve_tone(*r,s)==20);check(calls==std::vector<std::string>{"bg","curve"});calls.clear();
            r->background=[&](const auto&)->RolePtr {calls.push_back("nullBG");return {};};
            check(resolve_tone(*r,s)==20);check(calls==std::vector<std::string>{"nullBG"});calls.clear();
            r->background=[&](const auto&){calls.push_back("bg");return b;};
            r->curve=[&](const auto&)->std::optional<ContrastCurve>{calls.push_back("curve");return ContrastCurve{1,1,1,1};};
            check(resolve_tone(*r,s)==20);
            check(calls==std::vector<std::string>{"bg","curve","bg","B","curve","second","bg","B","second","C"});
            const auto first_calls=calls;calls.clear();check(resolve_tone(*r,s)==20);check(calls==first_calls);
        }
    } else if(op=="pair") {
        for(auto spec:{SpecVersion::spec_2021,SpecVersion::spec_2025,SpecVersion::spec_2026}) {
            auto s=scheme();s.effective_spec=spec;
            std::vector<std::string> calls;auto a=leaf("a",30),b=leaf("b",70),r=leaf("a",0);
            a->base=[&](const auto&){calls.push_back("baseA");return 30.;};
            b->base=[&](const auto&){calls.push_back("baseB");return 70.;};
            r->pair=[&](const auto&)->std::optional<Pair>{return Pair{a,b,10,TonePolarity::lighter,true,DeltaConstraint::exact};};
            r->second=[](const auto&)->RolePtr{throw std::runtime_error("pair must skip second");};
            double t=resolve_tone(*r,s);
            check(t==(spec==SpecVersion::spec_2021?30.:80.));
            check(calls==std::vector<std::string>{"baseA","baseB"});
            if(spec!=SpecVersion::spec_2021) {
                b->background=[&](const auto&){calls.push_back("peerBG");return leaf("bg",0);};
                b->curve=[](const auto&)->std::optional<ContrastCurve>{return ContrastCurve{21,21,21,21};};
                calls.clear();check(resolve_tone(*r,s)==100.);check(calls.size()==4);
            }
        }
    } else return 2;
    std::cout<<"PASS "<<op<<'\n';return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
