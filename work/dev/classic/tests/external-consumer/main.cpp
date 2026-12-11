#include <monet/engine.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
int main(int argc,char** argv) {
    using namespace monet::engine;
    const int iterations=argc>1?std::atoi(argv[1]):1;
    if(iterations<=0) return 4;
    std::uint64_t checksum=0;
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<iterations;++i) {
        Scheme s({0xff4285f4u+static_cast<unsigned>(i),Variant::tonal_spot,(i%2)!=0,0,Spec::v2021});
        for(auto name:{"surface","on_surface","primary_fixed","primary_fixed_dim","on_primary_fixed"}) {
            const auto c=s.color(name);
            if((c.argb>>24)!=255 || c.effective_spec!=Spec::v2021) return 1;
            checksum+=c.argb;
        }
    }
    const auto elapsed=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
    Scheme s({0xff4285f4});
    if(s.supports("unknown")) return 2;
    try { (void)s.color("unknown"); return 3; } catch(const Unsupported&) {}
    std::cout << "iterations=" << iterations << " us/scheme+5roles=" << elapsed/iterations
              << " checksum=" << checksum << '\n';
}
