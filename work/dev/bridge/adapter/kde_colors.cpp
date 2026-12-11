#include <monet/kde_colors.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
namespace monet::kde {
namespace {
constexpr std::array sets{"Window","View","Button","Selection","Tooltip","Complementary","Header"};
constexpr std::array keys{"BackgroundNormal","BackgroundAlternate","ForegroundNormal","ForegroundInactive",
    "ForegroundActive","ForegroundLink","ForegroundVisited","ForegroundNegative","ForegroundNeutral",
    "ForegroundPositive","DecorationFocus","DecorationHover"};
std::string rgb(std::uint32_t c) {
    if((c>>24)!=255)throw std::invalid_argument("KDE adapter R1 requires opaque resolved colors");
    return std::to_string((c>>16)&255)+","+std::to_string((c>>8)&255)+","+std::to_string(c&255);
}
void add(Document& d,const Source& s,std::string g,std::string k,std::string role,Context c,Category cat) {
    const auto& scheme=c==Context::main?s.main:s.opposite;
    if(!scheme.supports(role))throw engine::Unsupported("KDE mapping requires Ruby role: "+role);
    const auto color=scheme.color(role).argb;
    d.colors.push_back({std::move(g),std::move(k),std::move(role),c,cat,color});
}
void validate(const Document& d) {
    if(d.effective_spec!=engine::Spec::v2021 && d.effective_spec!=engine::Spec::v2025)
        throw engine::Unsupported("KDE mapping supports effective 2021/2025 only");
    std::set<std::pair<std::string,std::string>> seen;
    for(const auto& e:d.colors) {
        bool valid=false;
        for(auto set:sets)for(auto suffix:{"", "][Inactive"})
            if(e.group==std::string("Colors:")+set+suffix && std::find(keys.begin(),keys.end(),e.key)!=keys.end())valid=true;
        if(e.group=="WM" && (e.key=="activeBackground" || e.key=="activeForeground" || e.key=="inactiveBackground" || e.key=="inactiveForeground"))valid=true;
        if(!valid || !seen.emplace(e.group,e.key).second)throw std::invalid_argument("invalid or duplicate KDE color key");
        (void)rgb(e.argb);
    }
    for(auto set:sets)for(auto suffix:{"", "][Inactive"})for(auto key:keys)
        if(!seen.contains({std::string("Colors:")+set+suffix,key}))throw std::invalid_argument("incomplete KDE color set");
    for(auto key:{"activeBackground","activeForeground","inactiveBackground","inactiveForeground"})
        if(!seen.contains({"WM",key}))throw std::invalid_argument("incomplete WM colors");
    const std::map<std::pair<std::string,std::string>,std::vector<std::string>> allowed{
        {{"General","Name"},{"Monet KDE Light","Monet KDE Dark"}},
        {{"General","shadeSortColumn"},{"false"}},{{"KDE","contrast"},{"7"}},
        {{"ColorEffects:Inactive","Enable"},{"false"}},{{"ColorEffects:Inactive","ChangeSelectionColor"},{"false"}},
        {{"ColorEffects:Disabled","Enable"},{"true"}},{{"ColorEffects:Disabled","IntensityEffect"},{"0"}},
        {{"ColorEffects:Disabled","ColorEffect"},{"0"}},{{"ColorEffects:Disabled","ContrastEffect"},{"1"}},
        {{"ColorEffects:Disabled","ContrastAmount"},{"0.55"}}};
    if(d.settings.size()!=allowed.size())throw std::invalid_argument("incomplete KDE settings");
    for(const auto& x:d.settings) {
        auto it=allowed.find({x.group,x.key});
        if(it==allowed.end() || std::find(it->second.begin(),it->second.end(),x.value)==it->second.end() || !seen.emplace(x.group,x.key).second)
            throw std::invalid_argument("invalid or duplicate KDE setting");
    }
}
}
Source acquire(engine::Config c) {
    if(c.catalog!=engine::Catalog::ruby)throw engine::Unsupported("KDE adapter requires Catalog::ruby");
    if(c.spec!=engine::Spec::v2021 && c.spec!=engine::Spec::v2025)
        throw engine::Unsupported("KDE adapter R1 accepts requested 2021/2025 only; no 2026 fallback");
    engine::Scheme main(c);auto opposite=c;opposite.dark=!c.dark;
    return {c,std::move(main),engine::Scheme(opposite)};
}
Document map(const Source& s) {
    if(s.main.effective_spec()!=s.opposite.effective_spec())throw std::invalid_argument("inconsistent opposite specification");
    Document d{s.config,s.main.effective_spec(),{}, {}};
    for(auto set:sets)for(bool inactive:{false,true}) {
        const std::string name=set;
        const auto context=name=="Tooltip" || name=="Complementary"?Context::opposite:Context::main;
        const std::string g="Colors:"+name+(inactive?"][Inactive":"");
        const bool selection=name=="Selection",button=name=="Button";
        const std::string bg=selection?(inactive?"secondary_container":"primary"):
            button?"secondary_container":name=="View"?"surface_container_lowest":
            (name=="Header" || context==Context::opposite)?"surface_container":"surface";
        const std::string fg=selection?(inactive?"on_secondary_container":"on_primary"):
            inactive?"on_surface_variant":button?"on_secondary_container":"on_surface";
        const std::string alternate=selection || button?bg:name=="View" || name=="Window"?"surface_container_low":"surface_container_high";
        add(d,s,g,"BackgroundNormal",bg,context,name=="Window"?Category::direct:Category::policy);
        add(d,s,g,"BackgroundAlternate",alternate,context,Category::policy);
        add(d,s,g,"ForegroundNormal",fg,context,selection || button || inactive || context==Context::opposite?Category::policy:Category::direct);
        for(auto key:{"ForegroundInactive","ForegroundActive","ForegroundLink","ForegroundVisited","ForegroundNegative","ForegroundNeutral","ForegroundPositive","DecorationFocus","DecorationHover"}) {
            std::string role;
            if(selection)role=fg; // preserve readable selected text; no nonexistent "on_primary_error" role
            else if(std::string_view(key)=="ForegroundInactive")role="on_surface_variant";
            else if(std::string_view(key)=="ForegroundNegative")role=button?"on_error_container":"error";
            else if(std::string_view(key)=="ForegroundVisited" || std::string_view(key)=="ForegroundNeutral")role="tertiary";
            else if(std::string_view(key)=="ForegroundPositive" || std::string_view(key)=="DecorationHover")role="secondary";
            else role="primary";
            auto cat=context==Context::main && !selection && !button && (std::string_view(key)=="ForegroundNegative" || std::string_view(key)=="ForegroundInactive")?Category::direct:Category::policy;
            add(d,s,g,key,role,context,cat);
        }
    }
    for(bool inactive:{false,true}) {
        add(d,s,"WM",inactive?"inactiveBackground":"activeBackground","surface_container",Context::main,Category::policy);
        add(d,s,"WM",inactive?"inactiveForeground":"activeForeground",inactive?"on_surface_variant":"on_surface",Context::main,Category::policy);
    }
    d.settings={{"General","Name",s.config.dark?"Monet KDE Dark":"Monet KDE Light"},{"General","shadeSortColumn","false"},
        {"KDE","contrast","7"},{"ColorEffects:Inactive","Enable","false"},{"ColorEffects:Inactive","ChangeSelectionColor","false"},
        {"ColorEffects:Disabled","Enable","true"},{"ColorEffects:Disabled","IntensityEffect","0"},
        {"ColorEffects:Disabled","ColorEffect","0"},{"ColorEffects:Disabled","ContrastEffect","1"},{"ColorEffects:Disabled","ContrastAmount","0.55"}};
    validate(d);return d;
}
std::string serialize(const Document& d) {
    validate(d);
    std::map<std::string,std::map<std::string,std::string>> groups;
    for(const auto& c:d.colors)groups[c.group][c.key]=rgb(c.argb);
    for(const auto& s:d.settings)groups[s.group][s.key]=s.value;
    std::ostringstream out;out.imbue(std::locale::classic());
    for(const auto& [group,entries]:groups) {
        out<<'['<<group<<"]\n";
        for(const auto& [key,value]:entries)out<<key<<'='<<value<<'\n';
        out<<'\n';
    }
    return out.str();
}
std::string mapping_tsv(const Document& d) {
    validate(d);auto colors=d.colors;
    std::sort(colors.begin(),colors.end(),[](const Entry& a,const Entry& b){return std::tie(a.group,a.key)<std::tie(b.group,b.key);});
    std::string text="group\tkey\tRuby_role\tcontext\tcategory\tRGB\n";
    for(const auto& c:colors)text+=c.group+'\t'+c.key+'\t'+c.role+'\t'+(c.context==Context::main?"main":"opposite")+'\t'+(c.category==Category::direct?"DIRECT":"POLICY")+'\t'+rgb(c.argb)+'\n';
    return text;
}
const Entry& entry(const Document& d,std::string_view group,std::string_view key) {
    auto it=std::find_if(d.colors.begin(),d.colors.end(),[&](const Entry& e){return e.group==group && e.key==key;});
    if(it==d.colors.end())throw std::invalid_argument("missing mapped color");
    return *it;
}
double contrast_ratio(std::uint32_t a,std::uint32_t b) {
    auto luminance=[](std::uint32_t c) {
        auto linear=[](unsigned x){double v=x/255.;return v<=0.04045?v/12.92:std::pow((v+0.055)/1.055,2.4);};
        return .2126*linear((c>>16)&255)+.7152*linear((c>>8)&255)+.0722*linear(c&255);
    };
    double x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);
}
std::vector<Contrast> audit(const Document& d) {
    validate(d);std::vector<Contrast> out;
    for(const auto& e:d.colors) {
        if(e.group=="WM")continue;
        if(e.key.starts_with("Background"))continue;
        const auto& bg=entry(d,e.group,"BackgroundNormal");
        bool text=e.key.starts_with("Foreground");
        double minimum=text?4.5:0.;
        auto ratio=contrast_ratio(e.argb,bg.argb);
        out.push_back({e.group,e.key,"BackgroundNormal",text?"WCAG22_AA_normal_text":"NOT_APPLICABLE_text_criterion",ratio,minimum,minimum==0 || ratio>=minimum});
        // Normal text on alternate rows is also a real reading pair.
        if(e.key=="ForegroundNormal") {
            ratio=contrast_ratio(e.argb,entry(d,e.group,"BackgroundAlternate").argb);
            out.push_back({e.group,e.key,"BackgroundAlternate","WCAG22_AA_normal_text",ratio,4.5,ratio>=4.5});
        }
    }
    for(auto state:{"active","inactive"}) {
        auto ratio=contrast_ratio(entry(d,"WM",std::string(state)+"Foreground").argb,entry(d,"WM",std::string(state)+"Background").argb);
        out.push_back({"WM",std::string(state)+"Foreground",std::string(state)+"Background","WCAG22_AA_normal_text",ratio,4.5,ratio>=4.5});
    }
    return out;
}
}
