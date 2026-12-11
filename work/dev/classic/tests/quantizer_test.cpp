#include "quantizer.h"
#include <cmath>
#include <iostream>
#include <fstream>
#include <sstream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
using namespace monet;
namespace {
void check(bool ok,const char* what) {if(!ok) throw std::runtime_error(what);}
template<class E=std::exception,class F> void rejects(F f) {bool caught=false;try {f();} catch(const E&) {caught=true;}check(caught,"expected exception");}
std::vector<Argb> colors(std::initializer_list<std::uint32_t> values) {std::vector<Argb> out;for(auto c:values) out.emplace_back(c);return out;}
std::int64_t total(const std::vector<ColorPopulation>& p) {std::int64_t n=0;for(auto e:p)n+=e.population;return n;}
std::vector<Argb> corpus(int id) {
    if(id==0) return std::vector<Argb>(12544,Argb(0xffff0000));
    if(id==1) return colors({0x00112233,0x80112233,0xff112233,0x00112233});
    if(id==2) return colors({0xffff0000,0xffff0000,0xff00ff00,0xff0000ff,0xff0000ff,0xff0000ff});
    if(id==30) {std::vector<Argb> p;for(int i=0;i<12544;++i)p.emplace_back(i%3==0?0xffff0000U:(i%3==1?0xff00ff00U:0xff0000ffU));return p;}
    if(id==31) {std::vector<Argb> p;for(std::uint32_t i=0;i<256;++i)p.emplace_back(0xff000000U|i*0x010101U);return p;}
    if(id==32) {std::vector<Argb> p;for(std::uint32_t i=0;i<2000;++i)p.emplace_back(i*64);return p;}
    std::vector<Argb> p;
    std::uint32_t state=static_cast<std::uint32_t>(id);
    for(int i=0;i<30+id*3;++i) {
        state=state*1664525U+1013904223U;
        p.emplace_back(0xff000000U | (state&0xffffff));
    }
    return p;
}
void dump(bool celebi=false,std::ostream& out=std::cout) {
    for(int id=0;id<33;++id) for(int k: {1,2,5,16,128}) {
        auto p=corpus(id); const auto r=WuQuantizer::quantize(p,k);
        if(celebi) {
            if(r.clusters.empty()) continue;
            const auto c=CelebiQuantizer::quantize(p,k);
            out<<id<<' '<<k<<' '<<c.swatches.size();
            for(auto e:c.swatches) out<<' '<<e.color.value()<<':'<<e.population;
            out<<'\n';
            continue;
        }
        out<<id<<' '<<k<<' '<<r.clusters.size();
        for(auto c:r.clusters) out<<' '<<c.value();
        out<<'\n';
    }
}
void dump_edges(std::ostream& out=std::cout) {
    for(int id=0;id<5;++id) {
        std::vector<ColorPopulation> input{{Argb(0xff000000),3},{Argb(0xffffffff),7},{Argb(0xffff0000),2}};
        auto seeds=colors({0xff000000,0xff000000,0xffffffff});int max=3;
        if(id==0) {input.pop_back();seeds=colors({0xff000000});max=1;}
        if(id==2) {input={{Argb(0x00112233),2},{Argb(0x80112233),1},{Argb(0xff112233),1}};seeds=colors({0x00112233,0x80112233,0xff112233});}
        if(id==3) {input={{Argb(0xff101010),9},{Argb(0xff111111),4},{Argb(0xff121212),1}};seeds=colors({0xff101010,0xff111111,0xff121212});}
        if(id==4) seeds=colors({0xff000000,0xff000000,0xff000000});
        auto r=WSMeansQuantizer::quantize(input,seeds,max);
        out<<id<<' '<<r.swatches.size();for(auto e:r.swatches)out<<' '<<e.color.value()<<':'<<e.population;out<<'\n';
    }
}
void dump_random(std::ostream& out=std::cout) {
    JavaRandom random(272008);
    for(int bound:{1,2,3,5,128,1073741825,2147483647}) {
        out<<bound;for(int i=0;i<12;++i)out<<' '<<random.next_int(bound);out<<'\n';
    }
}
void fixtures() {
    for(const std::string mode:{"wu","celebi","edges","random"}) {
        std::ifstream in(std::string(MONET_FIXTURE_DIR)+"/"+mode+"-host-java.txt");
        check(in.good(),"fixture missing");
        const std::string expected((std::istreambuf_iterator<char>(in)),{});
        std::ostringstream actual;
        if(mode=="edges") dump_edges(actual);else if(mode=="random")dump_random(actual);else dump(mode=="celebi",actual);
        check(actual.str()==expected,"exact independent host-Java fixture mismatch");
    }
}
void raster() {
    const auto p=colors({0x00112233,0x80112233,0xff123456,0xffabcdef,0xffffffff,0xff000000});
    const Raster r(3,2,p);
    check(std::vector<Argb>(r.pixels().begin(),r.pixels().end())==p,"ARGB row-major preserved");
    const auto down=sample_nearest(r,{2,1});
    check(down.pixels()[0]==p[3] && down.pixels()[1]==p[5],"pixel center sampling independent hand fixture");
    check(sample_nearest(r,r.size()).pixels()[1]==p[1],"identity alpha");
    rejects([&]{Raster bad(3,3,p);}); rejects([&]{Raster bad(0,2,{});});
    rejects([&]{sample_nearest(r,{-1,1});});
}
void dimensions() {
    check(wallpaper_size({112,112})==RasterSize{112,112},"area boundary");
    check(wallpaper_size({113,112})==RasterSize{112,111},"truncate dimensions");
    check(wallpaper_size({224,224})==RasterSize{112,112},"square");
    check(wallpaper_size({1000000,1})==RasterSize{112000,1},"long rectangle clamp exceeds nominal area");
    check(palette_size({112000,1})==RasterSize{37483,1},"second ceil pass");
    const auto thin=prepare_raster(Raster(1000000,1,std::vector<Argb>(1000000,Argb(0x80123456))),RasterSampling::host_pixel_center_nearest);
    check(thin.raster.size()==RasterSize{37483,1} && thin.raster.pixels()[100]==Argb(0x80123456),"two-pass thin raster alpha");
    check(wallpaper_size({1,1000000})==RasterSize{1,112000},"transpose");
    rejects([&]{wallpaper_size({std::numeric_limits<int>::max(),2});});
    const auto r=prepare_raster(Raster(129,1,std::vector<Argb>(129,Argb(7))),RasterSampling::host_pixel_center_nearest);
    check(r.maximum_colors==8 && r.raster.size()==RasterSize{129,1},"count from original area");
    const auto square=prepare_raster(Raster(224,224,std::vector<Argb>(224*224,Argb(8))),RasterSampling::host_pixel_center_nearest);
    check(square.maximum_colors==128 && square.raster.size()==RasterSize{112,112},"prepared square");
}
void map() {
    const auto p=colors({0x00112233,0x80112233,0x00112233,0xff112233});
    const auto r=QuantizerMap::quantize(p);
    check(r.size()==3 && total(r)==4,"alpha counted as distinct");
    for(auto e:r)check(e.population==(e.color.value()==0x00112233 ? 2:1),"known counts");
    check(QuantizerMap::quantize({}).empty(),"empty count");
    // All hash spreads share the low six bits: exercise tree bins.
    std::vector<Argb> collision;for(std::uint32_t i=0;i<30;++i)collision.emplace_back(i*64);
    check(QuantizerMap::quantize(collision).size()==30,"tree bin counts");
}
void random_test() {
    JavaRandom r(0);
    check(r.next_int(1000)==360 && r.next_int(1000)==948 && r.next_int(1000)==29,"Java known sequence");
    JavaRandom a(272008),b(272008);
    for(int bound:{1,2,3,5,128,1073741825,2147483647}) for(int i=0;i<100;++i)
        check(a.next_int(bound)==b.next_int(bound),"rejection sampling determinism");
    rejects([&]{a.next_int(0);});
}
void wu() {
    const auto uniform=WuQuantizer::quantize(corpus(0),128);
    check(uniform.clusters==colors({0xffff0000}) && uniform.input[0].population==12544,"uniform");
    auto distinct=corpus(2);
    const auto r=WuQuantizer::quantize(distinct,128);
    check(r.clusters.size()==3 && total(r.input)==6,"known multi populations");
    // Source createBoxes max=1 leaves generated count at zero.
    check(WuQuantizer::quantize(distinct,1).clusters.empty(),"max one decompiled edge");
    const auto samebin=colors({0xff000000,0xff000001,0xff000002});
    const auto collapsed=WuQuantizer::quantize(samebin,2);
    check(collapsed.clusters==colors({0xff000001}),"unsplittable bin centroid truncation");
    rejects([&]{WuQuantizer::quantize({},5);});rejects([&]{WuQuantizer::quantize(distinct,0);});
}
void lab() {
    check(LabPointProvider::from_argb(Argb(0))[0]==0,"black Lab exact");
    for(auto c:colors({0xff000000,0xffffffff,0xffff0000,0xff00ff00,0xff0000ff,0x80123456,0x00112233}))
        check(LabPointProvider::to_argb(LabPointProvider::from_argb(c)).value()==(c.value()|0xff000000),"Lab RGB roundtrip (not parity proof)");
    const float nan=std::numeric_limits<float>::quiet_NaN();
    check(LabPointProvider::to_argb({nan,nan,nan}).value()==0xffffffff,"Android double clamp NaN -> white");
    check(LabPointProvider::distance({1,2,3},{4,6,3})==25,"distance");
}
void wsmeans() {
    auto p=corpus(2);
    const auto result=CelebiQuantizer::quantize(p,128);
    check(total(result.swatches)==6,"known colors total");
    const auto uniform=CelebiQuantizer::quantize(corpus(0),128);
    check(uniform.swatches==std::vector<ColorPopulation>{{Argb(0xffff0000),12544}} && uniform.recalculations==0,"uniform first-iteration exit");
    // Explicit histogram order; k=1 means no moves, original population[0] survives.
    const std::vector<ColorPopulation> input{{Argb(0xff000000),3},{Argb(0xffffffff),7}};
    const auto seed=colors({0xff000000});
    const auto one=WSMeansQuantizer::quantize(input,seed,1);
    check(one.swatches==std::vector<ColorPopulation>{{Argb(0xff000000),3}},"do not silently fix source population anomaly");
    rejects<ReconstructionBlocked>([&]{WSMeansQuantizer::quantize(input,{},2);});
    rejects([&]{WSMeansQuantizer::quantize({{Argb(0),0}},seed,1);});
    const auto alpha=CelebiQuantizer::quantize(corpus(1),128);
    check(total(alpha.swatches)==4,"alpha-equivalent points populations");
    for(const auto& e:alpha.swatches)check((e.color.value()>>24)==255,"Lab output opaque");
}
void integration() {
    const WSMeansResult swatches{{{Argb(1),9},{Argb(2),2},{Argb(1),0}},0};
    const PendingWallpaperColors pending(swatches);
    check(pending.populations()==std::vector<ColorPopulation>{{Argb(1),0},{Argb(2),2}},"stable sort then put, not merge");
    const auto done=pending.complete({Argb(2)},ColorHints(0),{"fixture","phase3b","1",{}},"test-only-resolved-list");
    check(done.population(Argb(1))==0 && done.population(Argb(3))==std::nullopt && done.total_population()==2,"3A bridge retains zeros");
    rejects([&]{pending.complete({Argb(3)},ColorHints(0),{"x","p","r",{}},"test");});
}
void determinism() {
    for(int id=3;id<30;++id) {
        const auto p=corpus(id);const auto a=CelebiQuantizer::quantize(p,5);
        for(int run=0;run<4;++run) {
            const auto b=CelebiQuantizer::quantize(p,5);
            check(a.swatches==b.swatches && a.recalculations==b.recalculations,"deterministic cluster order, populations and iteration count");
        }
        check(total(a.swatches)==static_cast<std::int64_t>(p.size()),"recalculated corpus total");
    }
}
}
int main(int argc,char** argv) {
    try {
        const std::string name=argc==2?argv[1]:"";
        if(name=="--dump-wu")dump();
        else if(name=="--dump-celebi")dump(true);
        else if(name=="--dump-edges")dump_edges();
        else if(name=="--dump-random")dump_random();
        else if(name=="fixtures")fixtures();
        else if(name=="raster")raster(); else if(name=="dimensions")dimensions();else if(name=="map")map();
        else if(name=="random")random_test();else if(name=="wu")wu();else if(name=="lab")lab();
        else if(name=="wsmeans")wsmeans();else if(name=="integration")integration();else if(name=="determinism")determinism();
        else throw std::runtime_error("unknown test");
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
