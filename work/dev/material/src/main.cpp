#include "monet_kde/refiner.hpp"
#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>

using namespace monet_kde;
namespace {
void usage(){
    std::cout << "PRISM Material 5.1 RC\nUsage: monet-kde-lab SEED [--mode light|dark|both] [--threshold 4.5|7]"
                 " [--scope all|missing|audit] [--surfaces both|normal] [--tile overlay|opaque]"
                 " [--format roles|tones|palettes] [--no-autofill]\\n";
}
}
int main(int argc,char** argv){
    try{
        if(argc<2){usage();return 2;}
        const Rgb seed=from_hex(argv[1]);
        std::string mode="both",scope="all",surfaces="both",tile="overlay",format="roles";
        Settings settings;
        for(int i=2;i<argc;++i){
            const std::string arg=argv[i];
            if(arg=="--no-autofill"){settings.baseline_autofill=false;continue;}
            if(i+1>=argc)throw std::invalid_argument("Missing value for "+arg);
            const std::string v=argv[++i];
            if(arg=="--mode")mode=v;
            else if(arg=="--threshold")settings.text_threshold=std::stod(v);
            else if(arg=="--scope")scope=v;
            else if(arg=="--surfaces")surfaces=v;
            else if(arg=="--tile")tile=v;
            else if(arg=="--format")format=v;
            else throw std::invalid_argument("Unknown option: "+arg);
        }
        if(mode!="light"&&mode!="dark"&&mode!="both")throw std::invalid_argument("Invalid mode");
        if(scope!="all"&&scope!="missing"&&scope!="audit")throw std::invalid_argument("Invalid scope");
        if(surfaces!="normal"&&surfaces!="both")throw std::invalid_argument("Invalid surfaces");
        if(tile!="overlay"&&tile!="opaque")throw std::invalid_argument("Invalid tile");
        if(format!="roles"&&format!="tones"&&format!="palettes")throw std::invalid_argument("Invalid format");
        settings.normal_and_alternate=surfaces=="both";
        settings.overlay_tile=tile=="overlay";
        settings.scope=scope=="all"?Scope::all:scope=="missing"?Scope::missing:Scope::audit;
        std::cout<<std::fixed<<std::setprecision(5);
        if(format=="roles")std::cout<<"seed\tmode\tsection\trole\tcategory\tfamily\tbaseline_tone\tbaseline_hex\tchosen_tone\tchosen_hex\tstatus\tproposed_tone\tworst_ratio\tmargin\tcontext_count\n";
        if(format=="tones")std::cout<<"seed\tmode\tsection\trole\tfamily\ttone\thex\tcompliant\tworst_ratio\tmargin\thct_chroma\thct_tone\tdelta_ok_seed_x100\tdelta_tone_seed\tdelta_ok_other_x100\n";
        if(format=="palettes")std::cout<<"seed\tmode\tfamily\ttone\thex\n";
        for(const auto m:{Mode::light,Mode::dark}){
            if(mode=="light"&&m==Mode::dark)continue;
            if(mode=="dark"&&m==Mode::light)continue;
            const std::string label=m==Mode::light?"Light":"Dark";
            const Scheme scheme=generate_scheme(seed,m,settings);
            if(format=="palettes"){
                for(const auto& p:scheme.palettes)for(int t:kTones)
                    std::cout<<seed.hex()<<'\t'<<label<<'\t'<<p.id<<'\t'<<t<<'\t'<<tonal_color(p,t).hex()<<'\n';
                for(const auto& [id,p]:scheme.auxiliary_primary)for(int t:kTones)
                    std::cout<<seed.hex()<<'\t'<<label<<'\t'<<id<<'\t'<<t<<'\t'<<tonal_color(p,t).hex()<<'\n';
            }else for(const auto& r:scheme.roles){
                if(format=="roles"){
                    double minratio=0;
                    if(r.final&&!r.contexts.empty()){
                        minratio=100;
                        for(const auto& ctx:r.contexts)minratio=std::min(minratio,wcag_ratio(r.final->color,ctx.background));
                    }
                    std::cout<<seed.hex()<<'\t'<<label<<'\t'<<r.section<<'\t'<<r.slot<<'\t'<<r.category<<'\t'
                        <<(r.final?r.final->family:r.initial?r.initial->family:std::string("-"))<<'\t'
                        <<(r.initial?std::to_string(r.initial->tone):"-")<<'\t'<<(r.initial?r.initial->color.hex():"-")<<'\t'
                        <<(r.final?std::to_string(r.final->tone):"-")<<'\t'<<(r.final?r.final->color.hex():"-")<<'\t'
                        <<r.status<<'\t'<<(r.proposed_tone?std::to_string(*r.proposed_tone):"-")<<'\t'
                        <<minratio<<'\t'<<(minratio?minratio-settings.text_threshold:0)<<'\t'<<r.contexts.size()<<'\n';
                }else for(const auto& c:r.candidates){
                    std::cout<<seed.hex()<<'\t'<<label<<'\t'<<r.section<<'\t'<<r.slot<<'\t'
                        <<(r.final?r.final->family:r.initial?r.initial->family:std::string("-"))<<'\t'
                        <<c.tone<<'\t'<<c.color.hex()<<'\t'<<(c.compliant?"PASS":"FAIL")<<'\t'
                        <<c.worst_contrast<<'\t'<<c.minimum_margin<<'\t'<<c.effective_chroma<<'\t'
                        <<c.effective_tone<<'\t'<<c.delta_ok_seed<<'\t'<<c.delta_tone_seed<<'\t';
                    if(c.delta_ok_other)std::cout<<*c.delta_ok_other;else std::cout<<'-';
                    std::cout<<'\n';
                }
            }
        }
    }catch(const std::exception& e){std::cerr<<"monet-kde-lab: "<<e.what()<<'\n';return 1;}
}
