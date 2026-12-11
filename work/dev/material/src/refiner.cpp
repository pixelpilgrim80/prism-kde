#include "monet_kde/refiner.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace monet_kde {
namespace {
constexpr std::array<std::pair<const char*,const char*>,5> auxiliary_seeds{{
    {"google-blue-primary","#4285F4"},
    {"google-purple-primary","#A142F4"}, // Viola sperimentale, non una tinta Google ufficiale certificata.
    {"google-red-primary","#EA4335"},
    {"google-green-primary","#34A853"},
    {"google-yellow-primary","#FBBC05"}
}};
constexpr std::array<const char*,8> sections{{"Window","View","Button","Selection","Tooltip","Complementary","Header","Header Inactive"}};
constexpr std::array<const char*,12> slots{{"BackgroundNormal","BackgroundAlternate","ForegroundNormal","ForegroundInactive","ForegroundActive","ForegroundLink","ForegroundVisited","ForegroundNegative","ForegroundNeutral","ForegroundPositive","DecorationFocus","DecorationHover"}};
constexpr std::array<const char*,6> wm_slots{{"activeBackground","activeBlend","activeForeground","inactiveBackground","inactiveBlend","inactiveForeground"}};
constexpr std::array<const char*,8> text_slots{{"ForegroundNormal","ForegroundInactive","ForegroundActive","ForegroundLink","ForegroundVisited","ForegroundNegative","ForegroundNeutral","ForegroundPositive"}};
[[nodiscard]] bool is_text(const std::string& s){return std::find(text_slots.begin(),text_slots.end(),s)!=text_slots.end();}
[[nodiscard]] bool is_gap(const std::string& s){return s=="ForegroundLink"||s=="ForegroundVisited"||s=="ForegroundNeutral"||s=="ForegroundPositive";}
[[nodiscard]] int t(bool dark,int light,int dark_tone){return dark?dark_tone:light;}
[[nodiscard]] std::string candidate_family(const std::string& slot){
    if(slot=="ForegroundLink")return "google-blue-primary";
    if(slot=="ForegroundVisited")return "google-purple-primary";
    if(slot=="ForegroundNeutral")return "google-yellow-primary";
    if(slot=="ForegroundPositive")return "google-green-primary";
    return {};
}
[[nodiscard]] const TonalPalette& palette(const Scheme& s,const std::string& name){
    if(const auto it=s.auxiliary_primary.find(name);it!=s.auxiliary_primary.end())return it->second;
    for(const auto& p:s.palettes)if(p.id==name)return p;
    throw std::invalid_argument("Missing palette: "+name);
}
[[nodiscard]] Assignment color(const Scheme& s,std::string family,int tone){
    auto result=tonal_color(palette(s,family),tone);
    return {std::move(family),tone,result};
}
[[nodiscard]] const Role* lookup(const std::vector<Role>& roles,const std::string& section,const std::string& slot){
    for(const auto& r:roles)if(r.section==section&&r.slot==slot)return &r;
    return nullptr;
}
[[nodiscard]] std::optional<Rgb> background(const std::vector<Role>& roles,const std::string& section,const std::string& slot){
    if(const auto* r=lookup(roles,section,slot);r&&r->initial)return r->initial->color;
    return std::nullopt;
}
[[nodiscard]] std::array<double,3> oklab(Rgb rgb){
    auto conv=[](int x){double s=x/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
    const double r=conv(rgb.r),g=conv(rgb.g),b=conv(rgb.b);
    const double l=std::cbrt(.4122214708*r+.5363325363*g+.0514459929*b);
    const double m=std::cbrt(.2119034982*r+.6806995451*g+.1073969566*b);
    const double s=std::cbrt(.0883024619*r+.2817188376*g+.6299787005*b);
    return {.2104542553*l+.793617785*m-.0040720468*s,
            1.9779984951*l-2.428592205*m+.4505937099*s,
            .0259040371*l+.7827717662*m-.808675766*s};
}
[[nodiscard]] std::optional<Rgb> family_seed(const Scheme& s,const std::string& family){
    for(const auto& a:auxiliary_seeds)if(family==a.first)return from_hex(a.second);
    return s.seed;
}
[[nodiscard]] std::optional<Rgb> other_color(const Scheme& s,const Role& r){
    const std::string opposite=r.slot=="ForegroundLink"?"ForegroundVisited":r.slot=="ForegroundVisited"?"ForegroundLink":"ForegroundNormal";
    if(const auto* related=lookup(s.roles,r.section,opposite);related&&related->final)return related->final->color;
    return std::nullopt;
}
} // namespace

double relative_luminance(Rgb rgb){
    auto conv=[](int c){const double s=c/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
    return .2126*conv(rgb.r)+.7152*conv(rgb.g)+.0722*conv(rgb.b);
}
double wcag_ratio(Rgb foreground,Rgb background){
    const double a=relative_luminance(foreground),b=relative_luminance(background);
    return (std::max(a,b)+.05)/(std::min(a,b)+.05);
}
Rgb composite_srgb(Rgb fg,Rgb bg,double a){
    if(a<0||a>1)throw std::invalid_argument("alpha outside [0,1]");
    auto mix=[a](int f,int b){return static_cast<int>(std::floor(a*f+(1-a)*b+.5));};
    // Identico modello dimostrativo CSS v0.9: composizione sui canali sRGB quantizzata a 8 bit.
    return {mix(fg.r,bg.r),mix(fg.g,bg.g),mix(fg.b,bg.b)};
}
double delta_oklab_100(Rgb a,Rgb b){
    auto x=oklab(a),y=oklab(b);
    return 100*std::hypot(x[0]-y[0],x[1]-y[1],x[2]-y[2]);
}
std::vector<std::string> known_auxiliary_keys(){
    std::vector<std::string> keys;for(auto& a:auxiliary_seeds)keys.emplace_back(a.first);return keys;
}
Scheme generate_scheme(Rgb seed,Mode mode,const Settings& settings){
    if(settings.text_threshold<=0||!std::isfinite(settings.text_threshold))throw std::invalid_argument("Invalid contrast threshold");
    const bool dark=mode==Mode::dark;
    Scheme scheme{seed,mode,rgb_to_hct(seed),{}, {},{}};
    scheme.palettes=tonal_spot_2025(scheme.seed_hct.hue,dark);
    for(const auto& a:auxiliary_seeds){
        const Hct h=rgb_to_hct(from_hex(a.second));
        scheme.auxiliary_primary.emplace(a.first,tonal_spot_2025(h.hue,dark).front());
    }
    auto add=[&](const std::string& section,std::string slot,std::optional<Assignment> assignment){
        Role role;role.section=section;role.slot=std::move(slot);
        role.initial=assignment;role.final=assignment;
        scheme.roles.push_back(std::move(role));
    };
    auto fg=[&](std::string family,int tone){return std::optional<Assignment>{color(scheme,std::move(family),tone)};};
    // Prima fase: mappature sperimentali della v0.9; sfondi stabiliti prima dei foreground.
    for(const auto* sc:sections){
        const std::string section=sc;
        std::string background_family,alternate_family;
        int background_tone{},alternate_tone{};
        if(section=="Window") {background_family="neutral";background_tone=t(dark,95,10);alternate_family="neutralVariant";alternate_tone=t(dark,90,16);}
        if(section=="View") {background_family="neutral";background_tone=t(dark,99,6);alternate_family="neutralVariant";alternate_tone=t(dark,95,12);}
        if(section=="Button") {background_family="neutralVariant";background_tone=t(dark,90,25);alternate_family="neutralVariant";alternate_tone=t(dark,95,18);}
        if(section=="Selection") {background_family="primary";background_tone=t(dark,40,80);alternate_family="primary";alternate_tone=t(dark,30,70);}
        if(section=="Tooltip") {background_family="neutralVariant";background_tone=t(dark,95,20);alternate_family="neutral";alternate_tone=t(dark,98,15);}
        if(section=="Complementary") {background_family="neutral";background_tone=t(dark,18,16);alternate_family="neutralVariant";alternate_tone=t(dark,23,12);}
        if(section=="Header") {background_family="neutralVariant";background_tone=t(dark,90,25);alternate_family="neutral";alternate_tone=t(dark,95,18);}
        if(section=="Header Inactive") {background_family="neutral";background_tone=t(dark,95,14);alternate_family="neutralVariant";alternate_tone=t(dark,90,18);}
        const Rgb bg=color(scheme,background_family,background_tone).color;
        const bool special=section=="Selection"||section=="Complementary";
        std::map<std::string,std::optional<Assignment>> roles;
        roles["BackgroundNormal"]=fg(background_family,background_tone);
        roles["BackgroundAlternate"]=fg(alternate_family,alternate_tone);
        if(special){roles["ForegroundNormal"]=section=="Selection"?fg("neutral",t(dark,100,10)):fg("neutral",95);roles["ForegroundInactive"]=fg("neutralVariant",t(dark,85,80));}
        else {roles["ForegroundNormal"]=fg("neutral",t(dark,10,95));roles["ForegroundInactive"]=fg("neutralVariant",t(dark,45,70));}
        roles["ForegroundActive"]=fg("primary",t(dark,40,80));
        roles["ForegroundNegative"]=fg("error",t(dark,40,80));
        roles["DecorationFocus"]=fg("primary",t(dark,40,80));
        roles["DecorationHover"]=fg("primary",t(dark,50,70));
        for(const auto* missing:{"ForegroundLink","ForegroundVisited","ForegroundNeutral","ForegroundPositive"}){
            std::optional<Assignment> base;
            if(settings.baseline_autofill){
                const auto family=candidate_family(missing);
                const auto& p=palette(scheme,family);
                double minimum=std::numeric_limits<double>::infinity();int best=-1;
                for(int tone:kTones){const double contrast=wcag_ratio(tonal_color(p,tone),bg);
                    if(contrast>=settings.text_threshold&&(contrast<minimum||(contrast==minimum&&tone<best))){minimum=contrast;best=tone;}}
                if(best>=0)base=fg(family,best);
            }
            roles[missing]=base;
        }
        for(const auto* slot:slots)add(section,slot,roles.at(slot));
    }
    // KWin: dati candidato, NON valutati come se fossero elementi di rendering Qt/KWin.
    add("WM","activeBackground",fg("neutralVariant",t(dark,90,25)));
    add("WM","activeBlend",fg("neutralVariant",t(dark,90,25)));
    add("WM","activeForeground",fg("neutral",t(dark,10,95)));
    add("WM","inactiveBackground",fg("neutral",t(dark,95,14)));
    add("WM","inactiveBlend",fg("neutral",t(dark,95,14)));
    add("WM","inactiveForeground",fg("neutralVariant",t(dark,45,70)));
    if(scheme.roles.size()!=102)throw std::logic_error("Expected 102 KDE slots");
    // Seconda fase: contesti espliciti, decisione RMCC indipendente dalle UI.
    const auto window_bg=background(scheme.roles,"Window","BackgroundNormal");
    const auto view_bg=background(scheme.roles,"View","BackgroundNormal");
    for(auto& role:scheme.roles){
        if(role.section=="WM"){role.category="wm";role.status="NOT_EVALUATED";continue;}
        if(!is_text(role.slot)){
            role.category=role.slot=="DecorationFocus"||role.slot=="DecorationHover"?"decoration":"surface";
            role.status="NOT_EVALUATED";continue;
        }
        role.category="text";
        if(auto normal=background(scheme.roles,role.section,"BackgroundNormal"))role.contexts.push_back({role.section+".BackgroundNormal",*normal});
        if(settings.normal_and_alternate){
            if(auto alternate=background(scheme.roles,role.section,"BackgroundAlternate"))role.contexts.push_back({role.section+".BackgroundAlternate",*alternate});
            if(role.section=="View"&&is_gap(role.slot)&&window_bg&&view_bg){
                role.contexts.push_back({settings.overlay_tile?"Visible tile: 14% white over Window":"Visible tile: opaque View",
                    settings.overlay_tile?composite_srgb({255,255,255},*window_bg,.14):*view_bg});
            }
            if(role.section=="View"&&role.slot=="ForegroundNegative"&&window_bg){
                role.contexts.push_back({"Visible error text: Window.BackgroundNormal",*window_bg});
            }
        }
        const std::string family=role.initial?role.initial->family:candidate_family(role.slot);
        if(family.empty()||role.contexts.empty()){role.status="NOT_EVALUATED";continue;}
        const TonalPalette& p=palette(scheme,family);
        for(int tone:kTones){
            const Rgb rgb=tonal_color(p,tone);
            Candidate candidate;candidate.tone=tone;candidate.color=rgb;
            candidate.worst_contrast=std::numeric_limits<double>::infinity();
            for(const auto& context:role.contexts){
                const double contrast=wcag_ratio(rgb,context.background);
                candidate.contrasts.push_back(contrast);
                candidate.worst_contrast=std::min(candidate.worst_contrast,contrast);
            }
            candidate.minimum_margin=candidate.worst_contrast-settings.text_threshold;
            candidate.compliant=std::all_of(candidate.contrasts.begin(),candidate.contrasts.end(),
                [&](double value){return value>=settings.text_threshold;});
            const Hct actual=rgb_to_hct(rgb);
            const Rgb source=*family_seed(scheme,family);
            const Hct source_hct=rgb_to_hct(source);
            candidate.effective_chroma=actual.chroma;
            candidate.effective_tone=actual.tone;
            candidate.delta_tone_seed=std::abs(actual.tone-source_hct.tone);
            candidate.delta_ok_seed=delta_oklab_100(rgb,source);
            role.candidates.push_back(candidate);
        }
        const int baseline=role.initial?role.initial->tone:40;
        std::vector<const Candidate*> eligible;
        for(const auto& c:role.candidates)if(c.compliant)eligible.push_back(&c);
        std::sort(eligible.begin(),eligible.end(),[baseline](const Candidate* a,const Candidate* b){
            if(a->minimum_margin!=b->minimum_margin)return a->minimum_margin<b->minimum_margin;
            if(std::abs(a->tone-baseline)!=std::abs(b->tone-baseline))
                return std::abs(a->tone-baseline)<std::abs(b->tone-baseline);
            return a->tone<b->tone;
        });
        if(!eligible.empty())role.proposed_tone=eligible.front()->tone;
        const bool can_apply=settings.scope==Scope::all || (settings.scope==Scope::missing&&is_gap(role.slot));
        if(can_apply&&!eligible.empty()){
            const auto* chosen=eligible.front();
            role.final=Assignment{family,chosen->tone,chosen->color};
        }
        role.changed=role.final.has_value()!=role.initial.has_value() ||
            (role.initial&&role.final&&role.initial->color!=role.final->color);
        if(!eligible.empty()){
            if(!role.final){role.status="MISSING";}
            else{
                const bool valid=std::all_of(role.contexts.begin(),role.contexts.end(),[&](const Context& ctx){
                    return wcag_ratio(role.final->color,ctx.background)>=settings.text_threshold;
                });
                role.status=valid?"PASS":"FAIL";
            }
        }else{
            // Nessun candidato nella famiglia: preservare la base ma segnalare il conflitto.
            role.status="UNSAT";
        }
    }
    // Misure percettive rispetto al colore effettivo dello stato correlato.
    for(auto& role:scheme.roles){
        if(role.category!="text")continue;
        const auto partner=other_color(scheme,role);
        if(!partner)continue;
        for(auto& candidate:role.candidates)candidate.delta_ok_other=delta_oklab_100(candidate.color,*partner);
    }
    return scheme;
}
} // namespace monet_kde
