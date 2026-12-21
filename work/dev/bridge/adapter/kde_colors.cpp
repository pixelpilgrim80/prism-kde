// SPDX-License-Identifier: GPL-3.0-or-later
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
double rel_lum(std::uint32_t c) {
    auto lin=[](unsigned x){double v=x/255.;return v<=0.04045?v/12.92:std::pow((v+0.055)/1.055,2.4);};
    return .2126*lin((c>>16)&255)+.7152*lin((c>>8)&255)+.0722*lin(c&255);
}
void add(Document& d,const RoleValues& s,std::string g,std::string k,std::string role,Context c,Category cat) {
    const auto& colors=c==Context::main?s.main:s.opposite;
    const auto it=colors.find(role);
    if(it==colors.end())throw engine::Unsupported("KDE mapping requires Ruby role: "+role);
    d.colors.push_back({std::move(g),std::move(k),std::move(role),c,cat,it->second});
}
void validate(const Document& d) {
    if(d.effective_spec!=engine::Spec::v2021 && d.effective_spec!=engine::Spec::v2025 &&
       d.effective_spec!=engine::Spec::v2026)
        throw engine::Unsupported("KDE mapping supports effective 2021/2025/2026 only");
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
Document map(const RoleValues& s) {
    Document d{s.config,s.effective_spec,{}, {}};
    const bool dark = s.config.dark;
    for(auto set:sets)for(bool inactive:{false,true}) {
        const std::string name=set;
        const std::string g="Colors:"+name+(inactive?"][Inactive":"");
        const bool selection=(name=="Selection");
        const bool button=(name=="Button");
        const bool tooltip=(name=="Tooltip");
        const bool complementary=(name=="Complementary");
        const bool header=(name=="Header");
        const bool inverse_surface_group = tooltip || (complementary && !dark);

        std::string bg="surface";
        Context bg_ctx=Context::main;
        std::string alternate="surface_container_low";
        Context alt_ctx=Context::main;

        if(selection) {
            bg = inactive ? "primary_container" : "primary";
            alternate = inactive ? "primary_container" : "primary_dim";
        } else if(button) {
            bg = inactive ? "surface_container" : "surface_container_high";
            alternate = bg;
        } else if(name=="View") {
            bg = "surface_container_lowest";
            alternate = "surface_container_low";
        } else if(header) {
            bg = inactive ? "surface" : "surface_container_high";
            alternate = inactive ? "surface_container_low" : "surface_container";
        } else if(tooltip) {
            bg = "inverse_surface";
            alternate = "inverse_surface";
        } else if(complementary) {
            if(!dark) {
                bg = "inverse_surface";
                alternate = "surface_container_high";
                alt_ctx = Context::opposite;
            } else {
                bg = "surface_container_highest";
                alternate = "surface_container_high";
            }
        }

        std::string fg="on_surface";
        Context fg_ctx=Context::main;
        if(selection) {
            fg = inactive ? "on_primary_container" : "on_primary";
        } else if(inverse_surface_group) {
            if(inactive) {
                fg = "on_surface_variant";
                fg_ctx = Context::opposite;
            } else {
                fg = "inverse_on_surface";
                fg_ctx = Context::main;
            }
        } else {
            fg = inactive ? "on_surface_variant" : "on_surface";
        }

        const Category bg_cat = (name=="Window" || tooltip) ? Category::direct : Category::policy;
        const Category fg_cat = (!inactive && (name=="Window" || name=="View" || name=="Button" || name=="Header" || tooltip || (complementary && dark)))
            ? Category::direct : Category::policy;

        add(d,s,g,"BackgroundNormal",bg,bg_ctx,bg_cat);
        const std::uint32_t bg_argb = d.colors.back().argb;
        const Context sel_ctx = (rel_lum(bg_argb) < 0.18) != dark ? Context::opposite : Context::main;
        add(d,s,g,"BackgroundAlternate",alternate,alt_ctx,Category::policy);
        add(d,s,g,"ForegroundNormal",fg,fg_ctx,fg_cat);

        for(auto key:{"ForegroundInactive","ForegroundActive","ForegroundLink","ForegroundVisited","ForegroundNegative","ForegroundNeutral","ForegroundPositive","DecorationFocus","DecorationHover"}) {
            const std::string_view kv(key);
            std::string role;
            Context rctx = Context::main;
            Category cat = Category::policy;

            if(selection) {
                if(kv=="DecorationFocus") { role=fg; rctx=Context::main; }
                else if(kv=="ForegroundInactive") { role="on_surface_variant"; rctx=sel_ctx; }
                else if(kv=="ForegroundActive" || kv=="DecorationHover") { role="tertiary"; rctx=sel_ctx; }
                else if(kv=="ForegroundLink") { role="primary"; rctx=sel_ctx; }
                else if(kv=="ForegroundVisited") { role="secondary"; rctx=sel_ctx; }
                else if(kv=="ForegroundPositive") { role="positive"; rctx=sel_ctx; }
                else if(kv=="ForegroundNeutral") { role="warning"; rctx=sel_ctx; }
                else { role="error"; rctx=sel_ctx; }
            } else if(inverse_surface_group) {
                if(kv=="ForegroundInactive") { role="on_surface_variant"; rctx=Context::opposite; }
                else if(kv=="ForegroundActive" || kv=="ForegroundLink" || kv=="DecorationFocus") {
                    role="inverse_primary"; rctx=Context::main;
                    if(tooltip && kv=="ForegroundLink") cat=Category::direct;
                }
                else if(kv=="ForegroundVisited") { role="tertiary"; rctx=Context::opposite; }
                else if(kv=="ForegroundNegative") { role="error"; rctx=Context::opposite; }
                else if(kv=="ForegroundNeutral") { role="warning"; rctx=Context::opposite; }
                else if(kv=="ForegroundPositive") { role="positive"; rctx=Context::opposite; }
                else { role="secondary"; rctx=Context::opposite; }
            } else {
                if(kv=="ForegroundInactive") { role="on_surface_variant"; cat=Category::direct; }
                else if(kv=="ForegroundNegative") { role="error"; cat=Category::direct; }
                else if(kv=="ForegroundNeutral") { role="warning"; }
                else if(kv=="ForegroundPositive") { role="positive"; }
                else if(kv=="ForegroundVisited") { role="tertiary"; }
                else if(kv=="DecorationHover") { role="secondary"; }
                else { role="primary"; }
            }
            add(d,s,g,key,role,rctx,cat);
        }
    }
    for(bool inactive:{false,true}) {
        add(d,s,"WM",inactive?"inactiveBackground":"activeBackground",
            inactive?"surface":"surface_container_high",Context::main,Category::policy);
        add(d,s,"WM",inactive?"inactiveForeground":"activeForeground",
            inactive?"on_surface_variant":"on_surface",Context::main,Category::policy);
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
