#include "dynamic_two_background.h"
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
void check(bool b) { if(!b) throw std::runtime_error("two background assertion failed"); }
template<class E,class F> void rejects(F f){bool caught=false;try{f();}catch(const E&){caught=true;}check(caught);}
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
        std::istringstream in(line);int spec,dark,bg,fixed;std::uint64_t a,b,c,l,n,m,h,second;
        if(!(in>>spec>>dark>>bg>>fixed>>a>>b>>c>>l>>n>>m>>h>>second))throw std::runtime_error("invalid row");
        auto d=[](std::uint64_t u){return std::bit_cast<double>(u);};
        DynamicTwoBackgroundInput x{static_cast<SpecVersion>(spec),d(a),d(b),d(second),d(c),{d(l),d(n),d(m),d(h)},dark!=0,bg!=0,fixed!=0};
        auto r=resolve_dynamic_two_background(x);auto v=r.first_stage;
        // Same 38-field prefix as R3-B; copied test diagnostics, not a new backend.
        for(double t:{v.target_ratio,v.initial_ratio,v.contrast_tone,v.band_ratio.value_or(-1.0),v.tone})emit(t);
        std::cout<<v.insufficient<<' '<<v.decreasing_contrast<<' '<<v.adjusted<<' '<<v.band_applied<<' ';
        double light=contrast::lighter(x.first_background_tone,v.target_ratio),dd=contrast::darker(x.first_background_tone,v.target_ratio);
        candidate(x.first_background_tone,v.target_ratio,false);candidate(x.first_background_tone,v.target_ratio,true);
        double lt=light<0?100:light,dt=dd>0?dd:0;
        double lr=contrast::ratio_of_tones(lt,x.first_background_tone),dr=contrast::ratio_of_tones(dt,x.first_background_tone);
        for(double t:{light,dd,lr,dr,contrast::foreground_tone(x.first_background_tone,v.target_ratio)})emit(t);
        bool prefer=contrast::tone_prefers_light_foreground(x.first_background_tone);
        bool negligible=std::abs(lr-dr)<0.1 && lr<v.target_ratio && dr<v.target_ratio;
        bool choose=prefer?(lr>=v.target_ratio || lr>=dr || negligible):!(dr>=v.target_ratio || dr>=lr);
        std::cout<<(light<0)<<' '<<(dd<0)<<' '<<prefer<<' '<<negligible<<' '<<choose<<' '<<v.band_upper<<' ';
        for(double t:{r.maximum_background,r.minimum_background,r.maximum_ratio,r.minimum_ratio.value_or(-1.0),r.lighter_candidate.value_or(-1.0),r.darker_candidate.value_or(-1.0),r.tone})emit(t);
        std::cout<<r.corrected<<' '<<r.minimum_ratio.has_value()<<' '<<r.lighter_valid<<' '<<r.darker_valid<<' '<<r.first_prefers_light<<' '<<r.second_preference_checked<<' '<<r.second_prefers_light<<' '<<static_cast<int>(r.choice)<<' ';
        if(r.corrected){candidate(r.maximum_background,v.target_ratio,false);candidate(r.minimum_background,v.target_ratio,true);}
        else for(int i=0;i<18;++i)emit(0.0);
        std::cout<<'\n';
    }
}
int main(int argc,char**argv) {
    try {
        check(std::fegetround()==FE_TONEAREST);
        std::string mode=argc>1?argv[1]:"";
        if(mode=="dump"){dump();return 0;}
        DynamicTwoBackgroundInput x{SpecVersion::spec_2021,50,0,100,0,{4.5,4.5,4.5,4.5}};
        if(mode=="rules") {
            auto r=resolve_dynamic_two_background(x);check(r.corrected);check(r.tone==100);check(r.choice==TwoBackgroundChoice::fallback_light);
            x.first_background_tone=100;x.second_background_tone=100;r=resolve_dynamic_two_background(x);check(!r.corrected);
            x.curve={22,22,22,22};r=resolve_dynamic_two_background(x);check(r.choice==TwoBackgroundChoice::fallback_dark);check(r.tone==0);
            x.curve={1,1,1,1};x.foreground_tone=-0.0;x.first_background_tone=-0.0;x.second_background_tone=0.0;
            r=resolve_dynamic_two_background(x);check(std::signbit(r.minimum_background));check(!std::signbit(r.maximum_background));check(std::signbit(r.tone));
        }else if(mode=="limits") {
            for(double q:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
                auto y=x;y.second_background_tone=q;rejects<std::invalid_argument>([&]{resolve_dynamic_two_background(y);});
                y=x;y.first_background_tone=q;rejects<std::invalid_argument>([&]{resolve_dynamic_two_background(y);});
                y=x;y.foreground_tone=q;rejects<std::invalid_argument>([&]{resolve_dynamic_two_background(y);});
                y=x;y.contrast=q;rejects<std::invalid_argument>([&]{resolve_dynamic_two_background(y);});
            }
            for(double q:{-1.,101.}){auto y=x;y.second_background_tone=q;rejects<std::out_of_range>([&]{resolve_dynamic_two_background(y);});}
            x.curve={0,0,0,0};rejects<std::invalid_argument>([&]{resolve_dynamic_two_background(x);});
            x.curve={1,1,1,1};x.spec=static_cast<SpecVersion>(42);rejects<std::invalid_argument>([&]{resolve_dynamic_two_background(x);});
        }else if(mode=="unsupported") {
            x.has_tone_delta_pair=true;rejects<UnsupportedDynamicBackground>([&]{resolve_dynamic_two_background(x);});
        }else throw std::runtime_error("unknown mode");
        std::cout<<"PASS "<<mode<<'\n';return 0;
    }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
}
