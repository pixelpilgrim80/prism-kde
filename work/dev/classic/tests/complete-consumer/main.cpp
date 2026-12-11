#include <monet/engine.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
int main(int argc,char**argv) {
    using namespace monet::engine;
    const int iterations=argc>1?std::atoi(argv[1]):1;
    if(iterations<=0)return 1;
    std::uint64_t checksum=0;std::size_t colors=0;
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<iterations;++i){
        Config c{0xff4285f4u+static_cast<unsigned>(i),Variant::tonal_spot,(i%2)!=0,0,
                 (i%2)?Spec::v2025:Spec::v2021,Catalog::ruby};
        Scheme s(c);
        const auto roles=s.roles();
        if(roles.size()!=((i%2)?67:63))return 2;
        for(auto role:roles){
            if(role.status!=RoleStatus::supported)return 3;
            const auto color=s.color(role.name);
            checksum+=color.argb;++colors;
            if(color.effective_spec!=s.effective_spec())return 4;
        }
    }
    const auto micros=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
    Scheme s({0xff4285f4,Variant::tonal_spot,false,0,Spec::v2026,Catalog::ruby});
    if(s.requested_spec()!=Spec::v2026 || s.effective_spec()!=Spec::v2025)return 5;
    if(s.role_status("missing")!=RoleStatus::absent)return 6;
    try{(void)s.color("missing");return 7;}catch(const AbsentRole&){}
    Scheme legacy({0xff4285f4});
    if(legacy.role_status("primary")!=RoleStatus::unsupported)return 8;
    std::cout<<"iterations="<<iterations<<" colors="<<colors<<" us/scheme+catalog="
             <<micros/iterations<<" checksum="<<checksum<<'\n';
}
