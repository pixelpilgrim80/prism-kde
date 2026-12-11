#include <monet/kde_colors.h>
#include <iostream>
int main(){
    using namespace monet;
    for(bool dark:{false,true}) {
        const auto doc=kde::map(kde::acquire({0xff4285f4,engine::Variant::tonal_spot,dark,0,engine::Spec::v2025,engine::Catalog::ruby}));
        if(doc.effective_spec!=engine::Spec::v2025 || doc.colors.size()!=172)return 1;
        std::cout<<(dark?"Dark":"Light")<<" bytes="<<kde::serialize(doc).size()<<" colors="<<doc.colors.size()<<'\n';
    }
}
