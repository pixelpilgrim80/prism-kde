#include "hct.h"
#include "cam16_internal.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <stdexcept>
namespace monet::detail {
namespace {
using Vec=std::array<double,3>;
using Matrix=std::array<Vec,3>;
constexpr Matrix scaled{{{.001200833568784504,.002389694492170889,2.795742885861124E-4},{5.891086651375999E-4,.0029785502573438758,3.270666104008398E-4},{1.0146692491640572E-4,5.364214359186694E-4,.0032979401770712076}}};
constexpr Matrix inverse{{{1373.2198709594231,-1100.4251190754821,-7.278681089101213},{-271.815969077903,559.6580465940733,-32.46047482791194},{1.9622899599665666,-57.173814538844006,308.7233197812385}}};
constexpr Vec luminance{.2126,.7152,.0722};
constexpr std::array<double,255> planes{
#include "hct_critical_planes.inc"
};
Vec multiply(Vec v,const Matrix& m) {
    return {m[0][2]*v[2]+(m[0][1]*v[1]+m[0][0]*v[0]),m[1][2]*v[2]+m[1][1]*v[1]+m[1][0]*v[0],v[2]*m[2][2]+v[1]*m[2][1]+v[0]*m[2][0]};
}
double true_delinearized(double c) {const double n=c/100.0;return (n<=.0031308?n*12.92:std::pow(n,.4166666666666667)*1.055-.055)*255.0;}
unsigned delinearized(double c) {
    if(!std::isfinite(c))throw std::runtime_error("nonfinite HCT channel; reconstruction branch unsupported");
    return static_cast<unsigned>(std::clamp(std::floor(true_delinearized(c)+.5),0.0,255.0));
}
Argb pack(Vec rgb) {return Argb(0xff000000U|(delinearized(rgb[0])<<16)|(delinearized(rgb[1])<<8)|delinearized(rgb[2]));}
double adaptation(double x) {const double p=std::pow(std::abs(x),.42);const double sign=x<0?-1:(x==0?0:1);return ((sign*400.0)*p)/(p+27.13);}
double inverse_adaptation(double x) {const double a=std::abs(x),p=std::max(0.0,27.13*a/(400.0-a));return std::pow(p,2.380952380952381)*(x<0?-1:(x==0?0:1));}
double hue_of(Vec rgb) {
    auto c=multiply(rgb,scaled);for(auto& v:c)v=adaptation(v);
    return std::atan2((c[0]+c[1]-c[2]*2.0)/9.0,((-12.0)*c[1]+c[0]*11.0+c[2])/11.0);
}
bool cyclic(double a,double b,double c) {return std::fmod((b-a)+25.132741228718345,6.283185307179586)<std::fmod((c-a)+25.132741228718345,6.283185307179586);}
Vec vertex(double y,int n) {
    const double a=n%4<=1?0:100,b=n%2==0?0:100;
    Vec v{};int axis;
    if(n<4){axis=0;v={0,a,b};}else if(n<8){axis=1;v={b,0,a};}else{axis=2;v={a,b,0};}
    if(axis==0)v[0]=((y-luminance[1]*a)-luminance[2]*b)/luminance[0];
    else if(axis==1)v[1]=((y-luminance[0]*b)-luminance[2]*a)/luminance[1];
    else v[2]=((y-luminance[0]*a)-luminance[1]*b)/luminance[2];
    return v[static_cast<std::size_t>(axis)]>=0 && v[static_cast<std::size_t>(axis)]<=100?v:Vec{-1,-1,-1};
}
Vec boundary(double y,double hue) {
    Vec left{-1,-1,-1},right=left;double lh=0,rh=0;bool initialized=false,uncut=true;
    for(int n=0;n<12;++n) {
        const auto mid=vertex(y,n);if(mid[0]<0)continue;const double mh=hue_of(mid);
        if(!initialized){left=right=mid;lh=rh=mh;initialized=true;continue;}
        if(uncut||cyclic(lh,mh,rh)) {
            uncut=false;if(cyclic(lh,hue,mh)){right=mid;rh=mh;}else{left=mid;lh=mh;}
        }
    }
    for(std::size_t axis=0;axis<3;++axis) {
        if(left[axis]==right[axis])continue;
        const bool ascending=left[axis]<right[axis];
        int low=static_cast<int>(ascending?std::floor(true_delinearized(left[axis])-.5):std::ceil(true_delinearized(left[axis])-.5));
        int high=static_cast<int>(ascending?std::ceil(true_delinearized(right[axis])-.5):std::floor(true_delinearized(right[axis])-.5));
        for(int i=0;i<8&&std::abs(high-low)>1;++i) {
            const int plane=static_cast<int>(std::floor((low+high)/2.0));
            if(plane<0||plane>=255)throw std::runtime_error("HCT critical plane outside recovered domain");
            const double t=(planes[static_cast<std::size_t>(plane)]-left[axis])/(right[axis]-left[axis]);
            Vec mid{};for(std::size_t j=0;j<3;++j)mid[j]=left[j]+(right[j]-left[j])*t;
            const double mh=hue_of(mid);
            if(cyclic(lh,hue,mh)){right=mid;high=plane;}else{left=mid;lh=mh;low=plane;}
        }
    }
    return {(left[0]+right[0])/2.0,(left[1]+right[1])/2.0,(left[2]+right[2])/2.0};
}
std::optional<Argb> newton(double hue,double chroma,double y) {
    const auto v=seed_viewing_conditions();double j=std::sqrt(y)*11.0;
    const double inner=1.0/std::pow(1.64-std::pow(.29,v.n),.73);
    const double p1=(std::cos(hue+2.0)+3.8)*.25*3846.153846153846*v.nbb;
    const double sn=std::sin(hue),cs=std::cos(hue);
    for(int i=0;i<5;++i) {
        const double normalized=j/100.0;
        const double t=std::pow((chroma==0||j==0?0:chroma/std::sqrt(normalized))*inner,1.1111111111111112);
        const double p2=(std::pow(normalized,(1.0/v.c)/v.z)*v.aw)/v.nbb;
        const double gamma=(((.305+p2)*23.0)*t)/((t*108.0)*sn+((t*11.0)*cs+23.0*p1));
        const double a=gamma*cs,b=gamma*sn,k=p2*460.0;
        const Vec rgb=multiply({inverse_adaptation((b*288.0+(451.0*a+k))/1403.0),inverse_adaptation((k-891.0*a-261.0*b)/1403.0),inverse_adaptation((k-a*220.0-b*6300.0)/1403.0)},inverse);
        if(rgb[0]<0||rgb[1]<0||rgb[2]<0)return {};
        const double actual=luminance[2]*rgb[2]+luminance[1]*rgb[1]+luminance[0]*rgb[0];
        if(actual<=0)return {};
        if(i==4||std::abs(actual-y)<.002) {
            if(rgb[0]>100.01||rgb[1]>100.01||rgb[2]>100.01)return {};
            return pack(rgb);
        }
        j-=(actual-y)*j/(actual*2.0);
    }
    return {};
}
}
Argb solve_hct(double hue,double chroma,double tone) {
    if(!std::isfinite(hue)||!std::isfinite(chroma)||!std::isfinite(tone)||chroma<0||chroma>200||tone<0||tone>100)
        throw std::out_of_range("HCT requires finite hue, chroma 0..200 and tone 0..100");
    const double y=y_from_tone(tone);
    if(chroma<1e-4||tone<1e-4||tone>99.9999)return pack({y,y,y});
    const double radians=(sanitize_hue(hue)/180.0)*std::numbers::pi;
    const auto exact=newton(radians,chroma,y);return exact?*exact:pack(boundary(y,radians));
}
}
