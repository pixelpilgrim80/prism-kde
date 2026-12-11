#include <monet/kde_colors.h>
#include <algorithm>
#include <iostream>
#include <limits>
#include <map>
#include <regex>
#include <set>
#include <sstream>
namespace k=monet::kde;namespace e=monet::engine;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
e::Config config(bool dark=false){return {0xff4285f4,e::Variant::tonal_spot,dark,0,e::Spec::v2025,e::Catalog::ruby};}
void syntax(const std::string& s) {
    std::istringstream in(s);std::string line,group;std::set<std::string> groups;std::set<std::pair<std::string,std::string>> keys;
    const std::regex header(R"(^\[([A-Za-z:]+)\](\[Inactive\])?$)"),color(R"(^([0-9]{1,3}),([0-9]{1,3}),([0-9]{1,3})$)");
    while(std::getline(in,line)) {
        if(line.empty())continue;
        if(line[0]=='['){check(std::regex_match(line,header),"invalid header");group=line;check(groups.insert(line).second,"duplicate section");continue;}
        auto n=line.find('=');check(n!=std::string::npos && !group.empty(),"invalid entry");
        auto key=line.substr(0,n),value=line.substr(n+1);check(keys.emplace(group,key).second,"duplicate key");
        if(group.starts_with("[Colors:") || group=="[WM]") {
            std::smatch m;check(std::regex_match(value,m,color),"invalid RGB syntax");
            for(int i=1;i<=3;++i)check(std::stoi(m[i])<=255,"RGB out of range");
        }
    }
    check(groups.size()==19,"missing section"); // 14 color groups + General/KDE/WM/two effects
}
int main(int argc,char**argv)try {
    const std::string op=argc>1?argv[1]:"light";
    auto c=config();auto source=k::acquire(c);auto light=k::map(source);c.dark=true;auto dark=k::map(k::acquire(c));
    if(op=="light" || op=="dark" || op=="syntax")syntax(k::serialize(op=="dark"?dark:light));
    else if(op=="determinism") {
        for(auto* d:{&light,&dark}) {
            auto text=k::serialize(*d);auto reversed=*d;std::reverse(reversed.colors.begin(),reversed.colors.end());std::reverse(reversed.settings.begin(),reversed.settings.end());
            check(text==k::serialize(reversed),"order changes bytes");check(text==k::serialize(k::map(k::acquire(d->config))),"repeat changes bytes");
        }
        check(k::serialize(light)!=k::serialize(dark),"Light equals Dark");
    }else if(op=="mapping") {
        for(const auto* d:{&light,&dark}) {
            auto s=k::acquire(d->config);
            for(const auto& row:d->colors)check(row.argb==(row.context==k::Context::main?s.main:s.opposite).color(row.role).argb,"non-Monet color");
            check(k::entry(*d,"Colors:Selection","BackgroundNormal").role=="primary","selection");
            check(k::entry(*d,"Colors:Window","ForegroundNegative").role=="error","negative");
            check(k::entry(*d,"Colors:View","ForegroundLink").category==k::Category::policy,"link is policy");
        }
    }else if(op=="required") {
        for(bool duplicate:{false,true}) {
            auto bad=light;if(duplicate)bad.colors.push_back(bad.colors.front());else bad.colors.pop_back();
            try{(void)k::serialize(bad);check(false,"incomplete/duplicate accepted");}catch(const std::invalid_argument&){}
        }
        auto s=source;s.main=e::Scheme({0xff4285f4,e::Variant::tonal_spot,false,0,e::Spec::v2025});
        try{(void)k::map(s);check(false,"missing Ruby roles accepted");}catch(const e::Unsupported&){}
    }else if(op=="limits") {
        check(k::contrast_ratio(0xff000000,0xffffffff)==21.,"luminance endpoints");
        auto bad=light;bad.colors[0].argb=0;try{(void)k::serialize(bad);check(false,"alpha accepted");}catch(const std::invalid_argument&){}
        bad=light;bad.settings[0].value="name\n[Injected]";try{(void)k::serialize(bad);check(false,"injection accepted");}catch(const std::invalid_argument&){}
        for(double level:{-100.,100.}){c=config();c.contrast=level;syntax(k::serialize(k::map(k::acquire(c))));}
        for(auto seed:{0u,0xffffffffu}){c=config();c.seed_argb=seed;syntax(k::serialize(k::map(k::acquire(c))));}
    }else if(op=="contrast") {
        for(const auto* d:{&light,&dark})for(const auto& a:k::audit(*d)) {
            std::cout<<(d->config.dark?"Dark":"Light")<<' '<<a.group<<' '<<a.foreground<<' '<<a.ratio<<' '<<a.meets<<'\n';
            check(a.meets,"declared contrast requirement not met");
        }
    }else if(op=="states") {
        for(const auto* d:{&light,&dark}) {
            check(k::entry(*d,"Colors:Window][Inactive","ForegroundNormal").role=="on_surface_variant","inactive text");
            check(k::entry(*d,"Colors:Selection][Inactive","BackgroundNormal").role=="secondary_container","inactive selection");
            check(k::entry(*d,"WM","activeForeground").argb!=k::entry(*d,"WM","inactiveForeground").argb,"no inactive WM distinction");
        }
    }else if(op=="seeds" || op=="variants" || op=="versions") {
        std::set<std::string> outputs;
        for(auto seed:{0xff4285f4u,0xffff0000u,0xff00ff00u})for(auto v:{e::Variant::monochrome,e::Variant::neutral,e::Variant::tonal_spot,e::Variant::vibrant,e::Variant::expressive,e::Variant::fidelity,e::Variant::rainbow,e::Variant::fruit_salad})for(auto spec:{e::Spec::v2021,e::Spec::v2025})for(bool mode:{false,true}) {
            if(op=="seeds" && (v!=e::Variant::tonal_spot || spec!=e::Spec::v2025))continue;
            if(op=="variants" && (seed!=0xff4285f4u || spec!=e::Spec::v2025))continue;
            if(op=="versions" && (seed!=0xff4285f4u || (v!=e::Variant::tonal_spot && v!=e::Variant::monochrome)))continue;
            c=config(mode);c.seed_argb=seed;c.variant=v;c.spec=spec;
            const auto d=k::map(k::acquire(c));syntax(k::serialize(d));outputs.insert(k::serialize(d));
            check(d.effective_spec==e::Scheme(c).effective_spec(),"wrong effective spec");
        }
        check(outputs.size()> (op=="seeds"?2u:op=="variants"?8u:3u),"no seed/variant diversity");
    }else if(op=="unsupported") {
        for(auto variant:{e::Variant::content,e::Variant::cmf}){c=config();c.variant=variant;try{(void)k::acquire(c);check(false,"unsupported variant accepted");}catch(const e::Unsupported&){}}
        c=config();c.spec=e::Spec::v2026;try{(void)k::acquire(c);check(false,"2026 fallback");}catch(const e::Unsupported&){}
        c=config();c.catalog=e::Catalog::integration_r1;try{(void)k::acquire(c);check(false,"wrong catalog accepted");}catch(const e::Unsupported&){}
        c=config();c.contrast=std::numeric_limits<double>::quiet_NaN();try{(void)k::acquire(c);check(false,"NaN accepted");}catch(const std::invalid_argument&){}
    }else return 2;
    std::cout<<"PASS "<<op<<'\n';return 0;
}catch(const std::exception& x){std::cerr<<x.what()<<'\n';return 1;}
