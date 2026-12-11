#include "dynamic_tone_delta.h"
#include "contrast.h"
#include <cmath>
namespace monet {
namespace {
double clamp(double lo,double hi,double t) { if(t<lo)return lo;return t>hi?hi:t; }
double jmax(double a,double b) { if(a==0 && b==0)return std::signbit(a)?b:a;return a>=b?a:b; }
double jmin(double a,double b) { if(a==0 && b==0)return std::signbit(a)?a:b;return a<=b?a:b; }
void tone(double t) { if(!std::isfinite(t)||t<0||t>100)throw std::invalid_argument("finite input tone outside 0..100"); }
void contrast_stage(DynamicToneDeltaTrace& t,bool a,double bg,double target,double level,double& value,bool legacy) {
    auto& ratio=a?t.ratio_a:t.ratio_b;auto& requested=a?t.target_a:t.target_b;
    auto& insufficient=a?t.insufficient_a:t.insufficient_b;auto& adjusted=a?t.adjusted_a:t.adjusted_b;
    requested=target;
    if(value<0 || value>100 || !std::isfinite(value))
        throw UnsupportedToneDelta("pair result outside Contrast domain before background correction");
    ratio=contrast::ratio_of_tones(bg,value);insufficient=*ratio<target;
    if(legacy) { if(insufficient){value=contrast::foreground_tone(bg,target);adjusted=true;} }
    else if(insufficient || level<0){value=contrast::foreground_tone(bg,target);adjusted=true;}
}
DynamicToneDeltaTrace request(const ToneDeltaPair& p,const DynamicToneDeltaInput& in,bool a) {
    DynamicToneDeltaTrace t{};
    const auto bg=a?in.background_a:in.background_b;
    const auto curve=a?in.curve_a:in.curve_b;
    if(in.spec==SpecVersion::spec_2021) {
        t.nearer_a=p.polarity==TonePolarity::nearer ||
            (p.polarity==TonePolarity::lighter && !in.dark) ||
            (p.polarity==TonePolarity::darker && !in.dark);
        double va=in.base_a,vb=in.base_b;const double direction=in.dark?1.0:-1.0;
        t.step=p.delta*direction;
        if(bg && in.curve_a && in.curve_b) {
            t.contrast_applied=true;t.forced=in.contrast<0;
            double ta,tb;
            if(t.nearer_a){ta=in.curve_a->get(in.contrast);tb=in.curve_b->get(in.contrast);}
            else{tb=in.curve_b->get(in.contrast);ta=in.curve_a->get(in.contrast);}
            // Original processes nearer then farther, then repeats both when decreasing.
            if(t.nearer_a){contrast_stage(t,true,*bg,ta,in.contrast,va,true);contrast_stage(t,false,*bg,tb,in.contrast,vb,true);}
            else{contrast_stage(t,false,*bg,tb,in.contrast,vb,true);contrast_stage(t,true,*bg,ta,in.contrast,va,true);}
            if(t.forced) {
                if(t.nearer_a){va=contrast::foreground_tone(*bg,ta);vb=contrast::foreground_tone(*bg,tb);}
                else{vb=contrast::foreground_tone(*bg,tb);va=contrast::foreground_tone(*bg,ta);}
                t.adjusted_a=t.adjusted_b=true;
            }
        }
        t.contrast_a=va;t.contrast_b=vb;
        double n=t.nearer_a?va:vb,f=t.nearer_a?vb:va;
        if((f-n)*direction<p.delta) {
            t.separated_farther=true;f=clamp(0,100,n+t.step);
            if((f-n)*direction<p.delta){t.separated_nearer=true;n=clamp(0,100,f-t.step);}
        }
        t.pair_a=t.nearer_a?n:f;t.pair_b=t.nearer_a?f:n;
        if(50<=n && n<60) {
            t.band=1;n=direction>0?60:49;
            f=direction>0?jmax(f,(p.delta*direction)+60):jmin(f,(p.delta*direction)+49);
        }else if(50<=f && f<60) {
            if(p.stay_together) {
                t.band=2;n=direction>0?60:49;
                f=direction>0?jmax(f,(p.delta*direction)+60):jmin(f,(p.delta*direction)+49);
            }else{t.band=3;f=direction>0?60:49;}
        }
        t.final_a=t.nearer_a?n:f;t.final_b=t.nearer_a?f:n;
    }else {
        double delta=p.delta;
        if(p.polarity==TonePolarity::darker || (p.polarity==TonePolarity::relative_lighter && in.dark) ||
           (p.polarity==TonePolarity::relative_darker && !in.dark))delta=-delta;
        t.step=delta*static_cast<double>(a?1:-1);
        const double other=a?*in.resolved_b:*in.resolved_a;
        double v=a?in.base_a:in.base_b;
        switch(p.constraint) {
        case DeltaConstraint::exact:t.constraint_branch=0;v=clamp(0,100,other+t.step);break;
        case DeltaConstraint::nearer:
            t.constraint_branch=t.step>0?1:2;
            v=t.step>0?clamp(0,100,clamp(other,other+t.step,v)):clamp(0,100,clamp(other+t.step,other,v));break;
        case DeltaConstraint::farther:
            t.constraint_branch=t.step>0?3:4;v=t.step>0?clamp(other+t.step,100,v):clamp(0,other+t.step,v);break;
        }
        t.pair_a=a?v:other;t.pair_b=a?other:v;
        if(bg && curve) {
            t.contrast_applied=true;t.forced=in.contrast<0;
            contrast_stage(t,a,*bg,curve->get(in.contrast),in.contrast,v,false);
        }
        t.contrast_a=a?v:other;t.contrast_b=a?other:v;
        const bool is_bg=a?in.is_background_a:in.is_background_b;
        const auto& name=a?p.role_a:p.role_b;
        if(is_bg && !name.ends_with("_fixed_dim")){t.band=v>=57?5:4;v=v>=57?clamp(65,100,v):clamp(0,49,v);}
        t.final_a=a?v:other;t.final_b=a?other:v;
    }
    t.tone=a?t.final_a:t.final_b;return t;
}
}
double resolve_dynamic_tone_delta_request(const ToneDeltaPair& p,
    const DynamicToneDeltaInput& in, bool request_a) {
    // Integration boundary: only properties demanded by the selected Java path
    // have been evaluated. Do not compute or validate the opposite request.
    return request(p, in, request_a).tone;
}
DynamicToneDeltaResult resolve_dynamic_tone_delta(const ToneDeltaPair& p,const DynamicToneDeltaInput& in) {
    if(p.role_a.empty() || p.role_b.empty() || p.role_a==p.role_b)throw std::invalid_argument("distinct pair role names required");
    if(static_cast<unsigned>(p.polarity)>5 || static_cast<unsigned>(p.constraint)>2 || static_cast<unsigned>(in.spec)>2)
        throw std::invalid_argument("unknown pair enum");
    if(!std::isfinite(p.delta)||!std::isfinite(in.contrast))throw std::invalid_argument("non-finite pair input");
    tone(in.base_a);tone(in.base_b);
    for(auto v:{in.resolved_a,in.resolved_b,in.background_a,in.background_b})if(v)tone(*v);
    for(const auto& c:{in.curve_a,in.curve_b})if(c){const double r=c->get(in.contrast);if(!std::isfinite(r)||r<=0)throw std::invalid_argument("evaluated ratio must be positive and finite");}
    if(in.spec!=SpecVersion::spec_2021 && (!in.resolved_a || !in.resolved_b))throw UnsupportedToneDelta("both resolved peer anchors required");
    const auto a=request(p,in,true),b=request(p,in,false);
    return {a,b,a.tone,b.tone};
}
}
