#include "monet_kde/refiner.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace monet_kde;
namespace {
void check(bool condition,const std::string& message){if(!condition)throw std::runtime_error(message);}
}
int main(){
    try{
        check(from_hex("#4285F4").hex()=="#4285F4","parse/hex roundtrip");
        check(wcag_ratio({0,0,0},{255,255,255})>20.99,"black on white");
        check(composite_srgb({255,255,255},{0,0,0},.14)==(Rgb{36,36,36}),"alpha composite");
        check(std::abs(delta_oklab_100({0,0,0},{0,0,0}))<1e-12,"OKLab identity");
        int n_config=0;
        for(const char* seed:{"#4285F4","#EA4335","#34A853","#FBBC05","#A142F4","#000000","#FFFFFF"}){
            for(const auto mode:{Mode::light,Mode::dark}){
                const Scheme scheme=generate_scheme(from_hex(seed),mode);
                check(scheme.palettes.size()==6,"6 families");
                check(scheme.auxiliary_primary.size()==5,"5 auxiliary primary families");
                check(scheme.roles.size()==102,"102 roles");
                int measured=0;
                for(const auto& role:scheme.roles){
                    if(role.category!="text")continue;
                    measured++;
                    check(role.candidates.size()==14,"14 candidates per text role");
                    if(role.status=="PASS"){
                        check(role.final.has_value(),"PASS must have color");
                        for(const auto& ctx:role.contexts)
                            check(wcag_ratio(role.final->color,ctx.background)>=4.5,"PASS threshold");
                    }
                    if(role.proposed_tone){
                        bool found=false;
                        for(const auto& a:role.candidates)if(a.tone==*role.proposed_tone){check(a.compliant,"chosen must comply");found=true;}
                        check(found,"chosen tone must be among candidates");
                    }
                    if(role.status=="UNSAT")check(!role.proposed_tone,"UNSAT must not propose a tone");
                }
                check(measured==64,"64 text slots");
                n_config++;
            }
        }
        Settings strict;strict.text_threshold=7;
        const Scheme light=generate_scheme(from_hex("#4285F4"),Mode::light,strict);
        int unsat=0;
        for(const auto& r:light.roles)if(r.status=="UNSAT")unsat++;
        check(unsat==8,"AAA light: 8 unsatisfiable text roles for default model");
        Settings audit;audit.scope=Scope::audit;
        const Scheme dry=generate_scheme(from_hex("#4285F4"),Mode::dark,audit);
        for(const auto& r:dry.roles)check(!r.changed,"audit must not change assignments");
        std::cout<<"PASS: "<<n_config<<" configurations; 102 roles; 64 text roles; RMCC; AAA UNSAT; audit; OKLab.\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;
    }
}
