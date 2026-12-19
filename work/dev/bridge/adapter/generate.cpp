#include <monet/kde_colors.h>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <map>
#include <utility>
#include <stdexcept>
#ifndef PRISM_MONET_RELEASE
#define PRISM_MONET_RELEASE "5.x"
#endif

namespace fs=std::filesystem;
namespace {
using namespace monet;

auto project_roles(const std::vector<engine::ResolvedRole>& roles) {
    std::map<std::string_view, std::uint32_t> by_name;
    for (const auto& role : roles) {
        if (!by_name.emplace(role.name, role.argb).second)
            throw std::invalid_argument("R4 snapshot has duplicate role: " + std::string(role.name));
    }

    std::map<std::string, std::uint32_t> values;
    for (auto name : kde::required_roles()) {
        const auto color = by_name.find(name);
        if (color == by_name.end())
            throw engine::Unsupported("R4 snapshot is missing required role: " + std::string(name));
        values.emplace(std::string(name), color->second);
    }
    return values;
}

std::pair<kde::Document, kde::Document> from_r4(engine::Config config) {
    if (config.variant != engine::Variant::tonal_spot ||
        config.catalog != engine::Catalog::ruby ||
        config.spec != engine::Spec::v2025 || config.contrast != 0.0)
        throw std::invalid_argument("--r4-snapshot requires Tonal Spot, Ruby, requested 2025 and contrast 0");

    const auto snapshot = engine::generate_from_seed(config.seed_argb);
    if (snapshot.effective_spec != engine::Spec::v2025)
        throw engine::Unsupported("R4 snapshot requires effective specification 2025");

    auto light_roles = project_roles(snapshot.light);
    auto dark_roles = project_roles(snapshot.dark);
    auto light = kde::map(kde::RoleValues{config, snapshot.effective_spec, light_roles, dark_roles});
    config.dark = true;
    auto dark = kde::map(kde::RoleValues{config, snapshot.effective_spec,
                                       std::move(dark_roles), std::move(light_roles)});
    return {std::move(light), std::move(dark)};
}
} // namespace

int main(int argc,char**argv)try {
    if (argc == 2) {
        const std::string_view option = argv[1];
        if (option == "--version") {
            std::cout << "PRISM Monet Translator " PRISM_MONET_RELEASE "\n";
            return 0;
        }
        if (option == "--help" || option == "-h") {
            std::cout <<
                "PRISM Monet Translator " PRISM_MONET_RELEASE "\n"
                "Uso: prism-monet-translator --output DIR [opzioni]\n"
                "  --seed RRGGBB|AARRGGBB   Seed esadecimale (default: FF4285F4)\n"
                "  --r4-snapshot           Profilo fisso Tonal Spot, Ruby, 2025, contrasto 0\n"
                "  --variant NOME          Variante (default: tonal_spot)\n"
                "  --spec 2021|2025        Specifica richiesta (default: 2025)\n"
                "  --contrast NUMERO       Livello di contrasto (default: 0)\n"
                "  --output DIR            Directory obbligatoria per gli output Light/Dark\n"
                "  -h, --help              Mostra questa guida\n"
                "  --version               Mostra la release\n";
            return 0;
        }
    }
    using namespace monet;
    engine::Config c{0xff4285f4,engine::Variant::tonal_spot,false,0,engine::Spec::v2025,engine::Catalog::ruby};
    const char* variant_names[]={"monochrome","neutral","tonal_spot","vibrant","expressive","fidelity","content","rainbow","fruit_salad","cmf"};
    fs::path out;
    bool r4_snapshot = false;
    for(int i=1;i<argc;++i) {
        const std::string key=argv[i];
        if (key == "--r4-snapshot") {
            r4_snapshot = true;
            continue;
        }
        if(++i>=argc)throw std::invalid_argument("option requires a value");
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
    const auto [light, dark] = [&] {
        if (r4_snapshot) return from_r4(c);
        auto legacy_light = kde::map(kde::acquire(c));
        auto dark_config = c;
        dark_config.dark = true;
        return std::pair{std::move(legacy_light), kde::map(kde::acquire(dark_config))};
    }();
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
