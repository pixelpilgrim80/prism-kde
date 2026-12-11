#include "color_selection.h"
#include <bit>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace monet;
namespace {
void check(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}
template<class F>void rejects(F f) {bool caught=false;try{f();}catch(const std::exception&){caught=true;}check(caught,"expected exception");}
WallpaperColors wallpaper(std::vector<ColorPopulation> p,std::vector<Argb> main={}) {
    return WallpaperColors::from_quantized_result(std::move(p),std::move(main),ColorHints(0),{"selection-fixture","ruby-3c","1",{}},"fixture-main-list");
}
void dump(bool cam,std::ostream& out=std::cout) {
    std::ifstream input(std::string(MONET_FIXTURE_DIR)+"/selection-input.txt");
    check(input.good(),"missing selection corpus");
    int id,n,m,filter;
    while(input>>id>>n>>m>>filter) {
        std::vector<ColorPopulation> p;std::vector<Argb> main;
        for(int i=0;i<n;++i) {std::uint32_t c;std::int64_t population;input>>c>>population;p.push_back({Argb(c),population});}
        for(int i=0;i<m;++i) {std::uint32_t c;input>>c;main.emplace_back(c);}
        if(cam) {
            for(auto e:p) {const auto f=framework_cam16(e.color);const auto d=seed_cam16(e.color);
                out<<id<<' '<<e.color.value()<<' '<<std::bit_cast<std::uint32_t>(f.hue)<<' '<<std::bit_cast<std::uint32_t>(f.chroma)<<' '<<std::bit_cast<std::uint64_t>(d.hue)<<' '<<std::bit_cast<std::uint64_t>(d.chroma)<<'\n';}
        } else {
            const auto a=MainColors::select(p);const auto b=SeedSelector::select(wallpaper(p,main),filter!=0);
            out<<id<<' '<<a.colors.size();for(auto c:a.colors)out<<' '<<c.value();
            out<<' '<<b.colors.size();for(auto c:b.colors)out<<' '<<c.value();out<<'\n';
        }
    }
    check(input.eof(),"malformed selection corpus");
}
void cam_test() {
    for(const auto bits:{0U,0xffffffffU,0xff000000U,0xffff0000U,0xff00ff00U,0xff0000ffU,0xff777777U}) {
        const auto f=framework_cam16(Argb(bits));const auto d=seed_cam16(Argb(bits));
        check(std::isfinite(f.hue)&&std::isfinite(f.chroma)&&f.hue>=0&&f.hue<=360&&f.chroma>=0,"finite framework CAM");
        check(std::isfinite(d.hue)&&std::isfinite(d.chroma)&&d.hue>=0&&d.hue<360&&d.chroma>=0,"finite seed CAM");
        const auto other=seed_cam16(Argb(bits^0xff000000));check(d.hue==other.hue&&d.chroma==other.chroma,"CAM ignores alpha without rewriting ARGB");
    }
    check(framework_cam16(Argb(0)).chroma==0 && seed_cam16(Argb(0)).chroma==0,"black chroma");
    check(seed_cam16(Argb(0xff777777)).chroma<5,"neutral filter");
    const auto f=framework_cam16(Argb(0xffff0000));const auto d=seed_cam16(Argb(0xffff0000));
    check(static_cast<double>(f.hue)!=d.hue,"separate float/double paths");
}
void main_test() {
    check(MainColors::select({}).colors.empty(),"empty MainColors has no fallback");
    const std::vector<ColorPopulation> p{{Argb(0xffff0000),10},{Argb(0xff00ff00),20},{Argb(0xff0000ff),70}};
    const auto r=MainColors::select(p);check(r.colors.size()==3 && r.colors.front()==Argb(0xff0000ff),"known main ranking");
    const auto z=MainColors::select(std::vector<ColorPopulation>{{Argb(0xffff0000),0}});
    check(z.colors==std::vector<Argb>{Argb(0xffff0000)}&&std::isnan(z.ranking[0].score),"all-zero Java NaN ranking preserved");
    const auto several=MainColors::select(std::vector<ColorPopulation>{{Argb(0xffff0000),1},{Argb(0xffffff00),1},{Argb(0xff00ff00),1},{Argb(0xff00ffff),1},{Argb(0xff0000ff),1},{Argb(0xffff00ff),1}});
    check(several.colors.size()>3,"no invented three-mainColors cap");
    rejects([&]{MainColors::select(std::vector<ColorPopulation>{{Argb(1),1},{Argb(1),2}});});
    rejects([&]{MainColors::select(std::vector<ColorPopulation>{{Argb(1),-1}});});
}
void zero_test() {
    const auto w=wallpaper({{Argb(0xffff0000),0},{Argb(0xff777777),0},{Argb(0xff00ff00),0}},{Argb(0xff00ff00),Argb(0xffff0000),Argb(0xff00ff00),Argb(0xff777777)});
    const auto a=SeedSelector::select(w,true),b=SeedSelector::select(w,false);
    check(a.colors==std::vector<Argb>{Argb(0xff00ff00),Argb(0xffff0000)}&&a.zero_population_branch,"zero main order and distinct");
    check(b.colors.size()==3&&b.colors.back()==Argb(0xff777777),"Content/unfiltered retains neutral");
    check(w.main_colors().size()==4&&w.total_population()==0,"input duplicate list and populations untouched");
    const auto overflow=wallpaper({{Argb(0xffff0000),2147483647},{Argb(0xff00ff00),2147483647},{Argb(0xff0000ff),2}},{Argb(0xff0000ff)});
    check(overflow.total_population()==4294967296ULL&&SeedSelector::select(overflow,true).zero_population_branch,"Java int sum wraps to zero without mutating 3A total");
    const auto empty=SeedSelector::select(wallpaper({}),true);
    check(empty.colors==std::vector<Argb>{Argb(0xff1b6ef3)}&&empty.used_fallback,"zero fallback");
}
void thresholds() {
    using namespace monet::detail;
    check(!histogram_includes(5,true)&&histogram_includes(std::nextafter(5.0,6.0),true),"histogram strictly >5");
    check(seed_candidate(5,.02,true)&&!seed_candidate(std::nextafter(5.0,4.0),.02,true),"candidate >=5");
    check(!seed_candidate(10,.01,true)&&seed_candidate(10,std::nextafter(.01,1.0),true),"proportion strictly >.01");
    check(seed_candidate(0,0,false)&&histogram_includes(0,false),"filter disabled");
    check(seed_score(48,.5)==35&&seed_score(38,0)==-1&&seed_score(58,0)==3,"piecewise score exact");
    check(seed_hue_difference(359,1)==2&&seed_hue_difference(0,180)==180,"wraparound");
    check(main_hue_difference(0,15)==15&&main_hue_difference(359,1)==2,"MainColors float angle");
    std::array<double,360> h{};h[345]=1;h[15]=2;
    check(hue_neighborhood(h,0,false)==1&&hue_neighborhood(h,0,true)==3,"30-bin vs 31-bin endpoints and wrap");
    check(seed_cam16(Argb(4286740603U)).chroma<5&&seed_cam16(Argb(4285889144U)).chroma>5,"real RGB straddles chroma threshold");
    const auto left=seed_cam16(Argb(4294901898U)),right=seed_cam16(Argb(4294901899U));
    check(left.hue<1&&right.hue>359&&seed_hue_difference(left.hue,right.hue)<1,"real hues around zero");
    // Real RGB proportions at, below and above the threshold in distinct hue neighborhoods.
    for(int count:{0,1,2}) {
        const auto r=SeedSelector::select(wallpaper({{Argb(0xffff0000),count},{Argb(0xff0000ff),100-count}}),true);
        check(r.ranking.size()==static_cast<std::size_t>(count==2?2:1),"real one-percent boundary");
    }
}
void stop_test() {
    const auto w=wallpaper({{Argb(0xffff0000),50},{Argb(0xffff8000),50}});
    const auto r=SeedSelector::select(w,true);
    check(r.colors.size()==1&&r.separation_degrees==90&&!r.used_fallback,"RUBY-SEED-STOP exits with one at 90");
    const auto a=seed_cam16(Argb(0xffff0000)),b=seed_cam16(Argb(0xffff8000));
    check(detail::seed_hue_difference(a.hue,b.hue)>15&&detail::seed_hue_difference(a.hue,b.hue)<90,"fixture distinguishes later thresholds");
}
void integration() {
    const PendingWallpaperColors pending(CelebiQuantizer::quantize(std::vector<Argb>{Argb(0xffff0000),Argb(0xffff0000),Argb(0xff0000ff)},5));
    const auto w=MainColors::resolve(pending,ColorHints(4),{"pipeline","ruby-host","1",{}},PopulationOrder::supplied);
    check(w.all_colors()==pending.populations()&&!w.main_colors().empty()&&w.color_hints().bits()==4,"3B->MainColors->3A");
    const auto original_order=MainColors::resolve(pending,ColorHints(4),{"pipeline","ruby-host","1",{}},PopulationOrder::android_bitmap_put);
    check(original_order.total_population()==w.total_population(),"bitmap map adapter preserves population total");
    for(auto e:w.all_colors())check(original_order.population(e.color)==e.population,"bitmap map adapter preserves exact ARGB/count");
    const auto s=SeedSelector::for_style(w,SeedStyle::ordinary);check(!s.colors.empty(),"3A->seed");
    const auto neutral=wallpaper({{Argb(0xff777777),100}});
    check(SeedSelector::for_style(neutral,SeedStyle::ordinary).used_fallback,"neutral fallback");
    check(SeedSelector::for_style(neutral,SeedStyle::content).colors==std::vector<Argb>{Argb(0xff777777)},"Content disables filter");
    check(SeedSelector::for_style(wallpaper({{Argb(0),1}}),SeedStyle::content).colors==std::vector<Argb>{Argb(0)},"getSeedColors Content preserves zero ARGB; later scheme sanitization excluded");
    rejects([&]{SeedSelector::for_style(w,static_cast<SeedStyle>(-1));});
}
void framework_fixture() {
    std::ifstream expected(std::string(MONET_FIXTURE_DIR)+"/cam-host-java.txt");check(expected.good(),"CAM fixture missing");
    int id;std::uint32_t color,hue,chroma;std::uint64_t dh,dc;
    while(expected>>id>>color>>hue>>chroma>>dh>>dc) {
        const auto cam=framework_cam16(Argb(color));
        check(std::bit_cast<std::uint32_t>(cam.hue)==hue&&std::bit_cast<std::uint32_t>(cam.chroma)==chroma,"framework float bits differ from Java");
    }
    check(expected.eof(),"malformed CAM fixture");
}
void fixtures() {
    std::ifstream input(std::string(MONET_FIXTURE_DIR)+"/selection-host-java.txt");check(input.good(),"missing Java fixture");
    const std::string expected((std::istreambuf_iterator<char>(input)),{});
    std::ostringstream actual;dump(false,actual);check(actual.str()==expected,"ordered mainColors/seed fixture mismatch");
}
void repeat() {std::ostringstream reference;dump(false,reference);for(int i=0;i<4;++i){std::ostringstream actual;dump(false,actual);check(actual.str()==reference.str(),"determinism of full ordered lists");}}
}
int main(int argc,char** argv) {
    try {const std::string name=argc==2?argv[1]:"";
        if(name=="--dump-selection")dump(false);else if(name=="--dump-cam")dump(true);
        else if(name=="cam")cam_test();else if(name=="main")main_test();else if(name=="zero")zero_test();
        else if(name=="thresholds")thresholds();else if(name=="stop")stop_test();else if(name=="integration")integration();
        else if(name=="framework_fixture")framework_fixture();else if(name=="fixtures")fixtures();else if(name=="repeat")repeat();else throw std::runtime_error("unknown test");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
