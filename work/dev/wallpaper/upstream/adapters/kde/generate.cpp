#include <monet/kde_colors.h>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
namespace fs=std::filesystem;
int main(int argc,char**argv)try {
    using namespace monet;
    engine::Config c{0xff4285f4,engine::Variant::tonal_spot,false,0,engine::Spec::v2025,engine::Catalog::ruby};
    const char* variant_names[]={"monochrome","neutral","tonal_spot","vibrant","expressive","fidelity","content","rainbow","fruit_salad","cmf"};
    fs::path out;
    for(int i=1;i<argc;++i) {
        const std::string key=argv[i];if(++i>=argc)throw std::invalid_argument("option requires a value");
        const std::string value=argv[i];
        if(key=="--output")out=value;
        else if(key=="--seed") {
            auto text=std::string_view(value);if(text.starts_with("#"))text.remove_prefix(1);if(text.starts_with("0x"))text.remove_prefix(2);
            std::uint32_t v;auto r=std::from_chars(text.data(),text.data()+text.size(),v,16);
            if(r.ec!=std::errc{} || r.ptr!=text.data()+text.size() || (text.size()!=6 && text.size()!=8))throw std::invalid_argument("seed must be RRGGBB or AARRGGBB");
            c.seed_argb=text.size()==6?v|0xff000000u:v;
        } else if(key=="--spec") {
            if(value=="2021")c.spec=engine::Spec::v2021;else if(value=="2025")c.spec=engine::Spec::v2025;else throw std::invalid_argument("requested spec must be 2021 or 2025");
        } else if(key=="--contrast") {std::size_t n;c.contrast=std::stod(value,&n);if(n!=value.size())throw std::invalid_argument("invalid contrast");}
        else if(key=="--variant") {
            bool found=false;int n=0;
            for(auto name:variant_names) {
                if(value==name){c.variant=static_cast<engine::Variant>(n);found=true;}++n;
            }
            if(!found)throw std::invalid_argument("unknown variant");
        } else throw std::invalid_argument("unknown option: "+key);
    }
    if(out.empty())throw std::invalid_argument("--output directory is required");
    const auto light=kde::map(kde::acquire(c));c.dark=true;const auto dark=kde::map(kde::acquire(c));
    std::ostringstream audit;audit.imbue(std::locale::classic());audit<<std::setprecision(17);
    audit<<"mode\tgroup\tforeground\tbackground\tratio\trequirement\tresult\n";
    for(const auto* doc:{&light,&dark})for(const auto& a:kde::audit(*doc))
        audit<<(doc->config.dark?"Dark":"Light")<<'\t'<<a.group<<'\t'<<a.foreground<<'\t'<<a.background<<'\t'<<a.ratio<<'\t'<<a.classification<<'\t'<<(a.minimum==0?"NOT_APPLICABLE":a.meets?"CONFORMING":"INSUFFICIENT")<<'\n';
    std::ostringstream metadata;metadata.imbue(std::locale::classic());
    metadata<<"{\n  \"adapter\": \"monet-kde-color-adapter-r1\",\n  \"seed_argb\": "<<c.seed_argb
        <<",\n  \"variant_ordinal\": "<<static_cast<int>(c.variant)<<",\n  \"variant\": \""<<variant_names[static_cast<unsigned>(c.variant)]<<"\""<<",\n  \"contrast\": "<<std::setprecision(17)<<c.contrast
        <<",\n  \"requested_spec\": "<<(c.spec==engine::Spec::v2021?2021:2025)<<",\n  \"effective_spec\": "<<(dark.effective_spec==engine::Spec::v2021?2021:2025)
        <<",\n  \"catalog\": \"ruby\",\n  \"disabled\": \"DERIVED: KDE mix(foreground, normal background, 0.55); Disabled Selection uses Window\",\n  \"inactive\": \"POLICY: explicit Inactive subgroups; KDE effects/tint disabled\"\n}\n";
    const std::pair<std::string,std::string> files[]{
        {"MonetKDELight.colors",kde::serialize(light)},{"MonetKDEDark.colors",kde::serialize(dark)},
        {"mapping-light.tsv",kde::mapping_tsv(light)},{"mapping-dark.tsv",kde::mapping_tsv(dark)},
        {"contrast.tsv",audit.str()},{"metadata.json",metadata.str()}};
    fs::create_directories(out);
    for(const auto& [name,data]:files) {
        const auto temp=out/(name+".tmp");
        {std::ofstream f(temp,std::ios::binary|std::ios::trunc);f.exceptions(std::ios::badbit|std::ios::failbit);f<<data;f.close();}
        fs::rename(temp,out/name);
    }
    std::cout<<"generated Light/Dark; requested="<<(c.spec==engine::Spec::v2021?2021:2025)<<" effective="<<(dark.effective_spec==engine::Spec::v2021?2021:2025)<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
