#include <monet/engine.h>
#include "semantic_catalog.h"
#include <bit>
#include <iostream>
#include <set>
using namespace monet;
namespace e=monet::engine;
void check(bool condition,const char* what){if(!condition)throw std::runtime_error(what);}
int main(int argc,char**argv)try{
    std::string op=argc>1?argv[1]:"api";
    if(op=="argb_probe") {
        for(int version=0;version<3;++version)for(int kind=0;kind<3;++kind){
            auto p=generate_palettes({Argb(0xffb8ff00),Variant::tonal_spot,SpecVersion::spec_2021,Platform::phone,false,0,SeedPolicy::as_supplied});
            p.effective_spec=static_cast<SpecVersion>(version);std::string calls;
            integration::Role r;r.name="probe";
            r.palette=[&](const auto& s)->const TonalPalette&{calls+="palette,";return s.neutral;};
            r.pair=[&](const auto&)->std::optional<integration::Pair>{calls+="pair,";return std::nullopt;};
            r.base=[&](const auto&){calls+="base,";return 99.;};
            r.chroma_multiplier=[&](const auto&){calls+="multiplier,";return kind==1?1.:1.5;};
            r.opacity=[&](const auto&)->std::optional<double>{calls+="opacity,";return kind==2?std::nullopt:std::optional<double>(.2);};
            auto value=integration::resolve_argb(r,p);
            std::cout<<version<<' '<<kind<<' '<<value<<' '<<calls<<'\n';
        }return 0;
    }
    if(op=="dump"){
        unsigned seed;int v,spec,dark;double level;
        while(std::cin>>seed>>v>>spec>>dark>>level){
            auto p=generate_palettes({Argb(seed),static_cast<Variant>(v),static_cast<SpecVersion>(spec),Platform::phone,dark!=0,level,SeedPolicy::as_supplied});
            e::Scheme s({seed,static_cast<e::Variant>(v),dark!=0,level,static_cast<e::Spec>(spec),e::Catalog::ruby});
            for(const auto& info:s.roles()){
                if(info.status!=e::RoleStatus::supported)continue;
                auto r=integration::catalog_role(info.name,p.effective_spec);
                auto tone=integration::resolve_tone(*r,p);
                auto argb=s.color(info.name).argb;
                check(argb==integration::resolve_argb(*r,p),"public/private ARGB");
                std::cout<<seed<<' '<<v<<' '<<spec<<' '<<dark<<' '<<std::bit_cast<std::uint64_t>(level)<<' '<<info.name<<' '<<static_cast<int>(s.effective_spec())<<' '<<std::bit_cast<std::uint64_t>(tone)<<' '<<argb<<'\n';
            }
        }return 0;
    }
    if(op=="single_seed"){
        for(auto seed:{0xff4285f4u,0xff21c0cbu,0xfff1ef8au}){
            const auto generated=e::generate_from_seed(seed);
            check(generated.seed_argb==seed,"seed not preserved");
            check(generated.effective_spec==e::Spec::v2025,"effective spec differs");
            check(generated.light.size()==67 && generated.dark.size()==67,"catalog incomplete");
            for(bool dark:{false,true}){
                e::Scheme reference({seed,e::Variant::tonal_spot,dark,0,e::Spec::v2025,e::Catalog::ruby});
                const auto& palettes=dark?generated.dark_palettes:generated.light_palettes;
                const auto internal=generate_palettes({Argb(seed),Variant::tonal_spot,
                    SpecVersion::spec_2025,Platform::phone,dark,0,SeedPolicy::as_supplied});
                const std::array<std::pair<std::string_view,const TonalPalette*>,6> expected{{
                    {"primary",&internal.primary},{"secondary",&internal.secondary},
                    {"tertiary",&internal.tertiary},{"neutral",&internal.neutral},
                    {"neutral_variant",&internal.neutral_variant},{"error",&internal.error}
                }};
                check(palettes.size()==expected.size(),"all Google tonal families required");
                for(std::size_t f=0;f<expected.size();++f){
                    const auto& actual=palettes[f];
                    const auto& source=*expected[f].second;
                    check(actual.family==expected[f].first,"tonal family order/name differs");
                    check(actual.hue==source.hue() && actual.chroma==source.chroma(),"tonal HCT metadata differs");
                    check(actual.key_argb==source.key_color().argb.value(),"key color differs");
                    for(int tone=0;tone<=100;++tone)
                        check(actual.argb_by_tone[static_cast<std::size_t>(tone)]==source.tone(tone).value(),"tonal ARGB differs");
                }
                const auto roles=reference.roles();
                const auto& actual=dark?generated.dark:generated.light;
                check(actual.size()==roles.size(),"role count differs from reference");
                for(std::size_t i=0;i<actual.size();++i){
                    check(roles[i].status==e::RoleStatus::supported,"reference role unsupported");
                    check(actual[i].name==roles[i].name,"role order/name changed");
                    check(actual[i].argb==reference.color(roles[i].name).argb,"role ARGB changed");
                }
            }
            check(generated.light_palettes[0].chroma!=generated.dark_palettes[0].chroma,
                  "tonal spot 2025 light/dark palette recipes incorrectly merged");
            const auto repeated=e::generate_from_seed(seed);
            for(bool dark:{false,true}){
                const auto& a=dark?generated.dark_palettes:generated.light_palettes;
                const auto& b=dark?repeated.dark_palettes:repeated.light_palettes;
                check(a.size()==b.size(),"repeat palette count differs");
                for(std::size_t i=0;i<a.size();++i)
                    check(a[i].argb_by_tone==b[i].argb_by_tone,"palette tones not deterministic");
            }
            for(std::size_t i=0;i<generated.light.size();++i)
                check(generated.light[i].argb==repeated.light[i].argb,"light not deterministic");
            for(std::size_t i=0;i<generated.dark.size();++i)
                check(generated.dark[i].argb==repeated.dark[i].argb,"dark not deterministic");
        }
    }else if(op=="api"){
        for(auto spec:{e::Spec::v2021,e::Spec::v2025,e::Spec::v2026}){
            e::Scheme s({0xff4285f4,e::Variant::tonal_spot,false,0,spec,e::Catalog::ruby});
            auto roles=s.roles();check(roles.size()==(spec==e::Spec::v2021?63:67),"catalog count");
            std::set<std::string_view> unique;
            for(auto info:roles){check(unique.insert(info.name).second,"duplicate role");check(info.status==e::RoleStatus::supported,"unsupported reachable role");}
            check(s.requested_spec()==spec,"requested version");check(s.supports("primary"),"primary support");
            check(s.role_status("missing")==e::RoleStatus::absent,"absent status");
            check(s.role_status("primary_dim")== (spec==e::Spec::v2021?e::RoleStatus::absent:e::RoleStatus::supported),"version-specific dim");
            try{(void)s.color("missing");check(false,"unknown accepted");}catch(const e::AbsentRole&){}
        }
        e::Scheme old({0xff4285f4});check(!old.supports("primary"),"R1 compatibility");
        check(old.role_status("primary")==e::RoleStatus::unsupported,"known unsupported distinction");
        try{(void)old.color("primary");check(false,"legacy accepted");}catch(const e::Unsupported&){}
        try{e::Scheme cmf({0xff123456,e::Variant::cmf,false,0,e::Spec::v2026,e::Catalog::ruby});check(false,"CMF accepted");}catch(const e::Unsupported&){}
    }else if(op=="surfaces" || op=="accents" || op=="extras"){
        for(auto v:{e::Variant::monochrome,e::Variant::neutral,e::Variant::tonal_spot,e::Variant::vibrant,e::Variant::expressive,e::Variant::fidelity,e::Variant::rainbow,e::Variant::fruit_salad})
        for(auto version:{e::Spec::v2021,e::Spec::v2025,e::Spec::v2026})
        for(bool dark:{false,true})for(double level:{-1.,-.5,0.,.5,1.}){
            e::Scheme s({0xff4285f4,v,dark,level,version,e::Catalog::ruby});
            for(auto info:s.roles()){
                bool surface=info.name.find("surface")!=std::string_view::npos || info.name.find("background")!=std::string_view::npos || info.name.find("outline")!=std::string_view::npos;
                bool accent=info.name.find("primary")!=std::string_view::npos || info.name.find("secondary")!=std::string_view::npos || info.name.find("tertiary")!=std::string_view::npos || info.name.find("error")!=std::string_view::npos;
                if(op=="surfaces"?!surface:(op=="accents"?!accent:surface||accent))continue;
                check(info.status==e::RoleStatus::supported,"unexpected exclusion");
                auto a=s.color(info.name),b=s.color(info.name);
                check(a.argb==b.argb,"repeat differs");
                if(info.name=="control_highlight")check((a.argb>>24)==(dark?51:31),"opacity");
                else check((a.argb>>24)==255,"opaque role");
                check(a.effective_spec==s.effective_spec(),"effective spec");
            }
        }
    }else return 2;
    std::cout<<"PASS "<<op<<'\n';return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
