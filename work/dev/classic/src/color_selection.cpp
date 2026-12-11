#include "color_selection.h"
#include "java_hashmap_order.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <map>
#include <set>
namespace monet {
namespace {
int wrap(int hue) {const int n=hue%360;return n<0?n+360:n;}
int rounded(double hue) {return wrap(static_cast<int>(std::floor(hue+.5)));}
std::vector<Argb> keys(std::span<const ColorPopulation> p) {
    std::vector<Argb> out;std::set<std::uint32_t> seen;
    for(auto e:p) {
        if(e.population<0 || e.population>std::numeric_limits<std::int32_t>::max()) throw std::out_of_range("population outside Java nonnegative int");
        if(!seen.insert(e.color.value()).second) throw std::invalid_argument("duplicate population key");
        out.push_back(e.color);
    }
    return out;
}
bool descending(double a,double b) {
    if(std::isnan(a))return !std::isnan(b);
    if(std::isnan(b))return false;
    if(a==b)return !std::signbit(a)&&std::signbit(b);
    return a>b;
}
void sort(std::vector<RankedColor>& r) {std::stable_sort(r.begin(),r.end(),[](auto& a,auto& b){return descending(a.score,b.score);});}
std::vector<Argb> seed_colors(const std::vector<RankedColor>& ranking,int separation) {
    std::vector<Argb> result;
    for(auto e:ranking) {
        const bool near=std::any_of(result.begin(),result.end(),[&](Argb c) {
            const auto other=std::find_if(ranking.begin(),ranking.end(),[&](auto& r){return r.color==c;});
            return detail::seed_hue_difference(e.hue,other->hue)<separation;
        });
        if(!near) {result.push_back(e.color);if(result.size()>=4)break;}
    }
    return result;
}
}
namespace detail {
bool histogram_includes(double c,bool filter) {return !filter || c>5.0;}
bool seed_candidate(double c,double p,bool filter) {return !filter || (c>=5.0 && p>.01);}
double seed_score(double c,double p) {return (c-48.0)*(c<48.0?.1:.3)+p*70.0;}
double seed_hue_difference(double a,double b) {const double d=std::abs(a-b);return d>180.0?360.0-d:d;}
float main_hue_difference(float a,float b) {return 180.f-std::abs(std::abs(a-b)-180.f);}
double hue_neighborhood(const std::array<double,360>& histogram,int hue,bool inclusive_upper) {
    double p=0;
    for(int i=hue-15;i<hue+15+(inclusive_upper?1:0);++i)p+=histogram[static_cast<std::size_t>(wrap(i))];
    return p;
}
}
MainColorsResult MainColors::select(std::span<const ColorPopulation> populations) {
    const auto input_keys=keys(populations);
    std::map<std::uint32_t,FrameworkCam> cams;
    double total=0;
    for(auto e:populations) {cams.emplace(e.color.value(),framework_cam16(e.color));total+=static_cast<double>(e.population);}
    std::array<double,360> histogram{};
    for(auto e:populations) {
        const auto bin=static_cast<std::size_t>(rounded(cams.at(e.color.value()).hue));
        const double p=total==0?std::numeric_limits<double>::quiet_NaN():static_cast<double>(e.population)/total;
        histogram[bin]+=p;
    }
    // colorToHueProportion is populated from input keys; score HashMap is then
    // populated from its entrySet. Both use put, not merge.
    const auto proportions_order=detail::java_hashmap_put_order(input_keys);
    const auto score_order=detail::java_hashmap_put_order(proportions_order);
    MainColorsResult result;
    for(Argb color:score_order) {
        const auto cam=cams.at(color.value());const int hue=rounded(cam.hue);
        const double proportion=detail::hue_neighborhood(histogram,hue,false);
        result.ranking.push_back({color,cam.hue,cam.chroma,proportion,static_cast<double>(cam.chroma)+100.0*proportion});
    }
    sort(result.ranking);
    for(auto e:result.ranking) {
        const bool near=std::any_of(result.colors.begin(),result.colors.end(),[&](Argb c){return detail::main_hue_difference(cams.at(e.color.value()).hue,cams.at(c.value()).hue)<15.f;});
        if(!near)result.colors.push_back(e.color);
    }
    return result;
}
WallpaperColors MainColors::resolve(const PendingWallpaperColors& pending,ColorHints hints,InputMetadata metadata,PopulationOrder order) {
    if(order==PopulationOrder::supplied)
        return pending.complete(select(pending.populations()).colors,hints,std::move(metadata),"ruby-framework-maincolors-phase3c-v1-supplied-order");
    if(order!=PopulationOrder::android_bitmap_put)throw std::invalid_argument("unknown population order policy");
    const auto& input=pending.populations();
    std::vector<ColorPopulation> ordered;
    for(Argb c:detail::java_hashmap_put_order(keys(input))) {
        ordered.push_back(*std::find_if(input.begin(),input.end(),[&](auto e){return e.color==c;}));
    }
    return WallpaperColors::from_quantized_result(ordered,select(ordered).colors,hints,std::move(metadata),"ruby-framework-maincolors-phase3c-v1-bitmap-put-order");
}
SeedSelection SeedSelector::select(const WallpaperColors& wallpaper,bool filter) {
    const auto& populations=wallpaper.all_colors();
    const auto input_keys=keys(populations);
    std::uint32_t sum=0;for(auto e:populations)sum+=static_cast<std::uint32_t>(e.population);
    const double total=std::bit_cast<std::int32_t>(sum); // IntStream.sum, then widened to double
    SeedSelection result{{},false,total==0,0,{}};
    if(total==0) {
        std::set<std::uint32_t> seen;
        for(Argb c:wallpaper.main_colors()) if(seen.insert(c.value()).second && (!filter || seed_cam16(c).chroma>=5.0))result.colors.push_back(c);
    } else {
        std::map<std::uint32_t,SeedCam> cams;
        std::map<std::uint32_t,double> population;
        for(auto e:populations) {cams.emplace(e.color.value(),seed_cam16(e.color));population.emplace(e.color.value(),static_cast<double>(e.population)/total);}
        const auto map_order=detail::java_hashmap_put_order(input_keys);
        std::array<double,360> histogram{};
        for(Argb c:map_order) {
            const auto cam=cams.at(c.value());
            if(detail::histogram_includes(cam.chroma,filter))histogram[static_cast<std::size_t>(rounded(cam.hue))]+=population.at(c.value());
        }
        std::map<std::uint32_t,double> excited;
        for(Argb c:input_keys) {
            const int hue=rounded(cams.at(c.value()).hue);
            const double p=detail::hue_neighborhood(histogram,hue,true);
            excited.emplace(c.value(),p);
        }
        std::vector<Argb> candidates;
        for(Argb c:map_order) {const auto cam=cams.at(c.value());if(detail::seed_candidate(cam.chroma,excited.at(c.value()),filter))candidates.push_back(c);}
        const auto candidate_order=filter?detail::java_hashmap_put_order(candidates):map_order;
        for(Argb c:candidate_order) {
            const auto cam=cams.at(c.value());const double p=excited.at(c.value());
            result.ranking.push_back({c,cam.hue,cam.chroma,p,detail::seed_score(cam.chroma,p)});
        }
        sort(result.ranking);
        for(int separation=90;separation>=15;--separation) {
            result.colors=seed_colors(result.ranking,separation);result.separation_degrees=separation;
            if(!result.colors.empty())break; // RUBY-SEED-STOP: acquired DEX confirmation
        }
    }
    if(result.colors.empty()) {result.colors.emplace_back(0xff1b6ef3);result.used_fallback=true;}
    return result;
}
SeedSelection SeedSelector::for_style(const WallpaperColors& colors,SeedStyle style) {
    if(style!=SeedStyle::ordinary && style!=SeedStyle::content)throw std::invalid_argument("unknown seed style policy");
    return select(colors,style!=SeedStyle::content);
}
}
