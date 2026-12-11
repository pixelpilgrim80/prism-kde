#include "dynamic_background.h"
#include "contrast.h"
#include "hct.h"
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <sstream>
using namespace monet;
void check(bool b) { if (!b) throw std::runtime_error("background assertion failed"); }
template<class E, class F> void rejects(F f) { bool caught=false; try {f();} catch(const E&) {caught=true;} check(caught); }
void emit(double d) { std::cout << std::bit_cast<std::uint64_t>(d) << ' '; }
// Test-only diagnostics; no alternate numeric backend or correction.
void candidate(double t,double r,bool dark) {
    double y=contrast::y_from_tone(t),plus=y+5.0,op=dark?plus/r:plus*r,c=op-5.0;
    emit(y); emit(plus); emit(op); emit(c);
    if(c>=0.0 && c<=100.0) {
        double x=c/100.0,p=x>0.008856451679035631?std::pow(x,0.3333333333333333):0.0;
        double lab=detail::lab_f(x),times=lab*116.0,minus=times-16.0;
        emit(x);emit(p);emit(lab);emit(times);emit(minus);
    } else { for(int i=0;i<5;++i)emit(0.0); }
}
void dump() {
    std::string line;
    while(std::getline(std::cin,line)) {
        std::istringstream in(line); int spec,dark,bg,fixed; std::uint64_t a,b,c,l,n,m,h;
        if(!(in>>spec>>dark>>bg>>fixed>>a>>b>>c>>l>>n>>m>>h))throw std::runtime_error("invalid background row");
        auto d=[](std::uint64_t u){return std::bit_cast<double>(u);};
        DynamicBackgroundInput x{static_cast<SpecVersion>(spec),d(a),d(b),d(c),{d(l),d(n),d(m),d(h)},dark!=0,bg!=0,fixed!=0};
        auto v=resolve_dynamic_background(x);
        for(double t:{v.target_ratio,v.initial_ratio,v.contrast_tone,v.band_ratio.value_or(-1.0),v.tone})emit(t);
        std::cout<<v.insufficient<<' '<<v.decreasing_contrast<<' '<<v.adjusted<<' '<<v.band_applied<<' ';
        const double light=contrast::lighter(x.background_tone,v.target_ratio), dd=contrast::darker(x.background_tone,v.target_ratio);
        candidate(x.background_tone,v.target_ratio,false);candidate(x.background_tone,v.target_ratio,true);
        double lt=light<0?100:light,dt=dd>0?dd:0;
        double lr=contrast::ratio_of_tones(lt,x.background_tone),dr=contrast::ratio_of_tones(dt,x.background_tone);
        for(double t:{light,dd,lr,dr,contrast::foreground_tone(x.background_tone,v.target_ratio)})emit(t);
        bool prefer=contrast::tone_prefers_light_foreground(x.background_tone);
        bool negligible=std::abs(lr-dr)<0.1 && lr<v.target_ratio && dr<v.target_ratio;
        bool choose=prefer?(lr>=v.target_ratio || lr>=dr || negligible):!(dr>=v.target_ratio || dr>=lr);
        std::cout<<(light<0)<<' '<<(dd<0)<<' '<<prefer<<' '<<negligible<<' '<<choose<<' '<<v.band_upper<<'\n';
    }
}
int main(int argc,char**argv) {
    try {
        check(std::fegetround()==FE_TONEAREST);
        std::string mode=argc>1?argv[1]:"";
        if(mode=="dump") {dump();return 0;}
        DynamicBackgroundInput x{SpecVersion::spec_2021,55,0,0,{1,1,1,1},false,true};
        if(mode=="rules") {
            check(resolve_dynamic_background(x).tone==49);
            x.background_tone=50;x.curve={22,22,22,22};check(resolve_dynamic_background(x).adjusted);
            x={SpecVersion::spec_2025,57,0,0,{1,1,1,1},false,true};check(resolve_dynamic_background(x).tone==65);
            x.name_ends_with_fixed_dim=true;check(resolve_dynamic_background(x).tone==57);
            x.spec=SpecVersion::spec_2026;check(resolve_dynamic_background(x).tone==57);
            x.contrast=-0.5;check(resolve_dynamic_background(x).adjusted);
        } else if(mode=="limits") {
            for(double q:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}) {
                auto y=x;y.foreground_tone=q;rejects<std::invalid_argument>([&]{resolve_dynamic_background(y);});
                y=x;y.background_tone=q;rejects<std::invalid_argument>([&]{resolve_dynamic_background(y);});
                y=x;y.contrast=q;rejects<std::invalid_argument>([&]{resolve_dynamic_background(y);});
                for(int node=0;node<4;++node) {
                    y=x;
                    if(node==0)y.curve.low=q;
                    if(node==1)y.curve.normal=q;
                    if(node==2)y.curve.medium=q;
                    if(node==3)y.curve.high=q;
                    rejects<std::invalid_argument>([&]{resolve_dynamic_background(y);});
                }
            }
            for(double q:{-1.0,101.0}) {
                auto y=x;y.foreground_tone=q;rejects<std::out_of_range>([&]{resolve_dynamic_background(y);});
                y=x;y.background_tone=q;rejects<std::out_of_range>([&]{resolve_dynamic_background(y);});
            }
            x.curve={0,0,0,0};rejects<std::invalid_argument>([&]{resolve_dynamic_background(x);});
            x.curve={-1,-1,-1,-1};rejects<std::invalid_argument>([&]{resolve_dynamic_background(x);});
            x.curve={1,1,1,1};x.spec=static_cast<SpecVersion>(42);rejects<std::invalid_argument>([&]{resolve_dynamic_background(x);});
        } else if(mode=="unsupported") {
            x.has_tone_delta_pair=true;rejects<UnsupportedDynamicBackground>([&]{resolve_dynamic_background(x);});
            x.has_tone_delta_pair=false;x.has_second_background=true;rejects<UnsupportedDynamicBackground>([&]{resolve_dynamic_background(x);});
        } else throw std::runtime_error("unknown mode");
        std::cout<<"PASS "<<mode<<'\n';return 0;
    }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
}
