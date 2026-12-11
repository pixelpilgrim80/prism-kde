#include "dynamic_tone_delta.h"
#include "dynamic_background.h"
#include "contrast.h"
#include "hct.h"
#include <bit>
#include <cmath>
#include <cfenv>
#include <cstdint>
#include <iostream>
#include <limits>
#include <sstream>
using namespace monet;
void check(bool b){if(!b)throw std::runtime_error("dynamic pair assertion failed");}
template<class E,class F>void rejects(F f){bool caught=false;try{f();}catch(const E&){caught=true;}check(caught);}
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
void probe(SpecVersion spec,double tone,double background,double level,double target){
DynamicBackgroundInput x{spec,tone,background,level,{target,target,target,target}};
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
        std::cout<<(light<0)<<' '<<(dd<0)<<' '<<prefer<<' '<<negligible<<' '<<choose<<' '<<v.band_upper<<' ';
}

void trace(const DynamicToneDeltaTrace& t,const DynamicToneDeltaInput& in,bool a){
for(double v:{t.step,t.pair_a,t.pair_b,t.contrast_a,t.contrast_b,t.final_a,t.final_b,t.tone,t.target_a.value_or(-1.),t.target_b.value_or(-1.),t.ratio_a.value_or(-1.),t.ratio_b.value_or(-1.)})emit(v);
std::cout<<t.nearer_a<<' '<<t.contrast_applied<<' '<<t.insufficient_a<<' '<<t.insufficient_b<<' '<<t.forced<<' '<<t.adjusted_a<<' '<<t.adjusted_b<<' '<<t.separated_farther<<' '<<t.separated_nearer<<' '<<t.band<<' '<<t.constraint_branch<<' ';
const auto bg=a?in.background_a:in.background_b;
for(bool member:{true,false}){
 const bool adjusted=member?t.adjusted_a:t.adjusted_b;
 if(adjusted){double tone=in.spec==SpecVersion::spec_2021?(member?in.base_a:in.base_b):(member?t.pair_a:t.pair_b);probe(in.spec,tone,*bg,in.contrast,*(member?t.target_a:t.target_b));}
 else for(int i=0;i<38;++i)std::cout<<0<<' ';
}}
void dump(){std::string line;while(std::getline(std::cin,line)){
std::istringstream r(line);int spec,dark,pol,con,stay,swap,fixeda,fixedb,bga,bgb,ca,cb,iba,ibb;std::uint64_t delta,a,b,ra,rb,level,ba,bb,la,na,ma,ha,lb,nb,mb,hb;
if(!(r>>spec>>dark>>pol>>con>>stay>>swap>>fixeda>>fixedb>>bga>>bgb>>ca>>cb>>iba>>ibb>>delta>>a>>b>>ra>>rb>>level>>ba>>bb>>la>>na>>ma>>ha>>lb>>nb>>mb>>hb))throw std::runtime_error("invalid pair row");
auto d=[](std::uint64_t u){return std::bit_cast<double>(u);};
std::string an=swap?"b":"a",bn=swap?"a":"b";if(fixeda)an+="_fixed_dim";if(fixedb)bn+="_fixed_dim";
ToneDeltaPair p{an,bn,d(delta),static_cast<TonePolarity>(pol),stay!=0,static_cast<DeltaConstraint>(con)};
DynamicToneDeltaInput x{static_cast<SpecVersion>(spec),dark!=0,d(level),d(a),d(b),d(ra),d(rb),bga?std::optional<double>(d(ba)):std::nullopt,bgb?std::optional<double>(d(bb)):std::nullopt,ca?std::optional<ContrastCurve>({d(la),d(na),d(ma),d(ha)}):std::nullopt,cb?std::optional<ContrastCurve>({d(lb),d(nb),d(mb),d(hb)}):std::nullopt,iba!=0,ibb!=0};
auto v=resolve_dynamic_tone_delta(p,x);trace(v.request_a,x,true);trace(v.request_b,x,false);std::cout<<'\n';}}
int main(int argc,char**argv){try{
check(std::fegetround()==FE_TONEAREST);std::string mode=argc>1?argv[1]:"";if(mode=="dump"){dump();return 0;}
ToneDeltaPair p=ToneDeltaPair::legacy("a","b",TonePolarity::nearer,true);
DynamicToneDeltaInput x{SpecVersion::spec_2021,false,0,55,55,50,50,std::nullopt,std::nullopt,std::nullopt,std::nullopt};
if(mode=="rules"){
 auto r=resolve_dynamic_tone_delta(p,x);check(r.tone_a==49 && r.tone_b==39);
 x.spec=SpecVersion::spec_2025;r=resolve_dynamic_tone_delta(p,x);check(r.tone_a==60 && r.tone_b==40);
 x.spec=SpecVersion::spec_2026;x.curve_a=ContrastCurve{4.5,4.5,4.5,4.5};x.background_a=50;r=resolve_dynamic_tone_delta(p,x);check(r.request_a.contrast_applied);
}else if(mode=="limits"){
 for(double v:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}){auto y=x;y.base_a=v;rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,y);});y=x;y.contrast=v;rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,y);});}
 for(double q:{-1.,101.}){auto y=x;y.base_b=q;rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,y);});y=x;y.background_b=q;rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,y);});}
 {auto y=x;y.spec=static_cast<SpecVersion>(42);rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,y);});}
 {auto q=p;q.polarity=static_cast<TonePolarity>(42);rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(q,x);});q=p;q.constraint=static_cast<DeltaConstraint>(42);rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(q,x);});}
 p.role_b="a";rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,x);});p.role_b="b";
 x.curve_a=ContrastCurve{0,0,0,0};rejects<std::invalid_argument>([&]{resolve_dynamic_tone_delta(p,x);});
}else if(mode=="unsupported"){
 x.spec=SpecVersion::spec_2025;x.resolved_b.reset();rejects<UnsupportedToneDelta>([&]{resolve_dynamic_tone_delta(p,x);});
 x.resolved_b=50;p.delta=1000;p.constraint=DeltaConstraint::farther;x.background_a=50;x.curve_a=ContrastCurve{4.5,4.5,4.5,4.5};rejects<UnsupportedToneDelta>([&]{resolve_dynamic_tone_delta(p,x);});
}else throw std::runtime_error("unknown mode");std::cout<<"PASS "<<mode<<'\n';return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
