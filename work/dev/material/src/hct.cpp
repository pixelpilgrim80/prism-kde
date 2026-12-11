#include "monet_kde/hct.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>

namespace monet_kde {
namespace {
using Vec = std::array<double,3>;
using Mat = std::array<Vec,3>;
constexpr double pi = 3.141592653589793238462643383279502884;
constexpr Mat xyz_from_linear{{{{.41233895,.35762064,.18051042}},{{.2126,.7152,.0722}},{{.01932141,.11916382,.95034478}}}};
constexpr Mat cam16_from_xyz{{{{.401288,.650173,-.051461}},{{-.250268,1.204414,.045854}},{{-.002079,.048952,.953127}}}};
constexpr Mat scaled_from_linear{{{{.001200833568784504,.002389694492170889,.0002795742885861124}},{{.0005891086651375999,.0029785502573438758,.0003270666104008398}},{{.00010146692491640572,.0005364214359186694,.0032979401770712076}}}};
constexpr Mat linear_from_scaled{{{{1373.2198709594231,-1100.4251190754821,-7.278681089101213}},{{-271.815969077903,559.6580465940733,-32.46047482791194}},{{1.9622899599665666,-57.173814538844006,308.7233197812385}}}};
constexpr Vec y_weights{.2126,.7152,.0722};
[[nodiscard]] Vec mm(const Vec& v, const Mat& m) {
    Vec out{};
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)out[i]+=m[i][j]*v[j];
    return out;
}
[[nodiscard]] double clamp(double x,double a,double b){return std::clamp(x,a,b);}
[[nodiscard]] double wrap(double h){h=std::fmod(h,360.);return h<0?h+360.:h;}
[[nodiscard]] double sign(double x){return (x>0)-(x<0);}
[[nodiscard]] double y_from_lstar(double l){const double x=(l+16)/116,x3=x*x*x;return (x3>216./24389?x3:(116*x-16)/(24389./27))*100;}
[[nodiscard]] double lstar_from_y(double y){const double n=y/100.;return 116*(n>216./24389?std::cbrt(n):((24389./27)*n+16)/116)-16;}
[[nodiscard]] double linear(double c){const double x=c/255.;return (x<=.040449936?x/12.92:std::pow((x+.055)/1.055,2.4))*100;}
[[nodiscard]] double nonlinear(double c){const double x=c/100.;return 255*(x<=.0031308?x*12.92:1.055*std::pow(x,1/2.4)-.055);}
[[nodiscard]] int channel(double linear_c){return static_cast<int>(clamp(std::floor(nonlinear(linear_c)+.5),0,255));}
[[nodiscard]] Rgb rgb_from_linear(const Vec& v){return {channel(v[0]),channel(v[1]),channel(v[2])};}
struct Conditions {double n,z,nbb,ncb,c,nc,fl,aw;Vec rgbD;};
[[nodiscard]] Conditions conditions(){
    const Vec white{95.047,100.,108.883};
    const double la=200/pi*y_from_lstar(50)/100;
    const double d=clamp(1-(1/3.6)*std::exp((-la-42)/92),0,1);
    const Vec w=mm(white,cam16_from_xyz);
    const double n=y_from_lstar(50)/white[1],z=1.48+std::sqrt(n),nbb=.725/std::pow(n,.2);
    const double k=1/(5*la+1),k4=k*k*k*k,fl=k4*la+.1*(1-k4)*(1-k4)*std::cbrt(5*la);
    Vec rgbD{},rgbA{};
    for(int i=0;i<3;++i){rgbD[i]=d*100/w[i]+1-d;const double t=std::pow(fl*rgbD[i]*w[i]/100,.42);rgbA[i]=400*t/(t+27.13);}
    return {n,z,nbb,nbb,.69,1.,fl,(2*rgbA[0]+rgbA[1]+.05*rgbA[2])*nbb,rgbD};
}
const Conditions vc=conditions();
[[nodiscard]] double adapt(double c){const double a=std::pow(std::abs(c),.42);return sign(c)*400*a/(a+27.13);}
[[nodiscard]] double inv_adapt(double a){return sign(a)*std::pow(std::max(0.,27.13*std::abs(a)/(400-std::abs(a))),1/.42);}
[[nodiscard]] double hue_of(const Vec& lin){const Vec v=mm(lin,scaled_from_linear);const double r=adapt(v[0]),g=adapt(v[1]),b=adapt(v[2]);return std::atan2((r+g-2*b)/9,(11*r-12*g+b)/11);}
[[nodiscard]] double sanitize(double a){a=std::fmod(a+pi*8,pi*2);return a<0?a+pi*2:a;}
[[nodiscard]] bool in_order(double a,double b,double c){return sanitize(b-a)<sanitize(c-a);}
[[nodiscard]] Vec vertex(double y,int n){
    const double a=n%4<=1?0:100,b=n%2==0?0:100;
    if(n<4){const double r=(y-a*y_weights[1]-b*y_weights[2])/y_weights[0];return r>=0&&r<=100?Vec{r,a,b}:Vec{-1,-1,-1};}
    if(n<8){const double g=(y-b*y_weights[0]-a*y_weights[2])/y_weights[1];return g>=0&&g<=100?Vec{b,g,a}:Vec{-1,-1,-1};}
    const double blue=(y-a*y_weights[0]-b*y_weights[1])/y_weights[2];
    return blue>=0&&blue<=100?Vec{a,b,blue}:Vec{-1,-1,-1};
}
[[nodiscard]] std::pair<Vec,Vec> bisect_segment(double y,double target){
    Vec left{-1,-1,-1},right=left;double leftHue=0,rightHue=0;bool initialized=false,uncut=true;
    for(int n=0;n<12;++n){
        const Vec mid=vertex(y,n);if(mid[0]<0)continue;
        const double h=hue_of(mid);
        if(!initialized){left=right=mid;leftHue=rightHue=h;initialized=true;continue;}
        if(uncut||in_order(leftHue,h,rightHue)){
            uncut=false;
            if(in_order(leftHue,target,h)){right=mid;rightHue=h;}
            else{left=mid;leftHue=h;}
        }
    }
    return {left,right};
}
[[nodiscard]] Vec interpolate(const Vec& a,double t,const Vec& b){Vec o{};for(int i=0;i<3;++i)o[i]=a[i]+(b[i]-a[i])*t;return o;}
[[nodiscard]] Vec bisect_limit(double y,double target){
    auto [left,right]=bisect_segment(y,target);
    double leftHue=hue_of(left);
    for(int axis=0;axis<3;++axis){
        if(left[axis]==right[axis])continue;
        int lp=-1,rp=255;
        if(left[axis]<right[axis]){lp=static_cast<int>(std::floor(nonlinear(left[axis])-.5));rp=static_cast<int>(std::ceil(nonlinear(right[axis])-.5));}
        else{lp=static_cast<int>(std::ceil(nonlinear(left[axis])-.5));rp=static_cast<int>(std::floor(nonlinear(right[axis])-.5));}
        for(int i=0;i<8;++i){
            if(std::abs(rp-lp)<=1)break;
            const int mp=static_cast<int>(std::floor((lp+rp)/2.));
            const double x=(mp+.5)/255.;
            const double coord=(x<=.040449936?x/12.92:std::pow((x+.055)/1.055,2.4))*100;
            const Vec mid=interpolate(left,(coord-left[axis])/(right[axis]-left[axis]),right);
            if(in_order(leftHue,target,hue_of(mid))){right=mid;rp=mp;}
            else{left=mid;leftHue=hue_of(mid);lp=mp;}
        }
    }
    Vec out{};for(int i=0;i<3;++i)out[i]=(left[i]+right[i])/2;return out;
}
[[nodiscard]] std::optional<Rgb> find_by_j(double angle,double chroma,double y){
    double j=std::sqrt(y)*11;
    const double tInner=1/std::pow(1.64-std::pow(.29,vc.n),.73);
    const double eHue=.25*(std::cos(angle+2)+3.8),p1=eHue*(50000./13)*vc.nc*vc.ncb;
    const double sn=std::sin(angle),cs=std::cos(angle);
    for(int iter=0;iter<5;++iter){
        const double jnorm=j/100.,alpha=chroma==0||j==0?0:chroma/std::sqrt(jnorm);
        const double t=std::pow(alpha*tInner,1/.9);
        const double ac=vc.aw*std::pow(jnorm,1/vc.c/vc.z),p2=ac/vc.nbb;
        const double gamma=23*(p2+.305)*t/(23*p1+11*t*cs+108*t*sn);
        const double a=gamma*cs,b=gamma*sn;
        const double ra=(460*p2+451*a+288*b)/1403,ga=(460*p2-891*a-261*b)/1403,ba=(460*p2-220*a-6300*b)/1403;
        const Vec lin=mm(Vec{inv_adapt(ra),inv_adapt(ga),inv_adapt(ba)},linear_from_scaled);
        if(std::any_of(lin.begin(),lin.end(),[](double x){return x<0;}))return std::nullopt;
        double fnj=0;for(int i=0;i<3;++i)fnj+=lin[i]*y_weights[i];
        if(fnj<=0)return std::nullopt;
        if(iter==4||std::abs(fnj-y)<.002){
            if(std::any_of(lin.begin(),lin.end(),[](double x){return x>100.01;}))return std::nullopt;
            return rgb_from_linear(lin);
        }
        j=j-(fnj-y)*j/(2*fnj);
    }
    return std::nullopt;
}
[[nodiscard]] int piecewise(double hue,const std::vector<double>& b,const std::vector<int>& v){
    for(std::size_t i=0;i<v.size();++i)if(hue>=b[i]&&hue<b[i+1])return v[i];
    throw std::runtime_error("hue out of range");
}
} // anonymous

std::string Rgb::hex() const {char buf[8];std::snprintf(buf,sizeof(buf),"#%02X%02X%02X",r,g,b);return buf;}
Rgb from_hex(std::string_view hex){
    if(hex.size()!=7||hex[0]!='#')throw std::invalid_argument("Expected #RRGGBB");
    auto nib=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;throw std::invalid_argument("Invalid hexadecimal color");};
    return {nib(hex[1])*16+nib(hex[2]),nib(hex[3])*16+nib(hex[4]),nib(hex[5])*16+nib(hex[6])};
}
Hct rgb_to_hct(Rgb color){
    const Vec rgb{linear(color.r),linear(color.g),linear(color.b)};
    const Vec xyz=mm(rgb,xyz_from_linear),res=mm(xyz,cam16_from_xyz);
    Vec adapted{};
    for(int i=0;i<3;++i){const double rd=vc.rgbD[i]*res[i],q=std::pow(vc.fl*std::abs(rd)/100,.42);adapted[i]=sign(rd)*400*q/(q+27.13);}
    const double ra=adapted[0],ga=adapted[1],ba=adapted[2];
    const double a=(11*ra-12*ga+ba)/11,bb=(ra+ga-2*ba)/9;
    const double u=(20*ra+20*ga+21*ba)/20,p2=(40*ra+20*ga+ba)/20;
    const double hue=wrap(std::atan2(bb,a)*180/pi);
    const double j=100*std::pow((p2*vc.nbb)/vc.aw,vc.c*vc.z);
    const double hp=hue<20.14?hue+360:hue,eHue=.25*(std::cos(hp*pi/180+2)+3.8);
    const double p1=(50000./13)*eHue*vc.nc*vc.ncb;
    const double t=p1*std::hypot(a,bb)/(u+.305);
    const double alpha=std::pow(t,.9)*std::pow(1.64-std::pow(.29,vc.n),.73);
    return {hue,alpha*std::sqrt(j/100),lstar_from_y(xyz[1])};
}
Rgb hct_to_rgb(double hue,double chroma,double tone){
    if(chroma<.0001||tone<.0001||tone>99.9999){const int x=channel(y_from_lstar(clamp(tone,0,100)));return {x,x,x};}
    const double angle=wrap(hue)*pi/180,y=y_from_lstar(clamp(tone,0,100));
    if(const auto found=find_by_j(angle,chroma,y))return *found;
    return rgb_from_linear(bisect_limit(y,angle));
}
std::vector<TonalPalette> tonal_spot_2025(double seed_hue,bool dark){
    const double h=wrap(seed_hue);
    const int shift=piecewise(h,{0,20,71,161,333,360},{-40,48,-32,40,-32});
    const int errorHue=piecewise(h,{0,3,13,23,33,43,153,273,360},{12,22,32,12,22,32,22,12});
    return {{"primary",h,dark?26.:32.},{"secondary",h,16.},{"tertiary",wrap(h+shift),28.},{"neutral",h,5.},{"neutralVariant",h,8.5},{"error",wrap(errorHue),60.}};
}
Rgb tonal_color(const TonalPalette& p,int tone){
    if(tone==99&&p.hue>=105&&p.hue<125){
        const auto a=hct_to_rgb(p.hue,p.chroma,98),b=hct_to_rgb(p.hue,p.chroma,100);
        // JS Math.round, not std::round-half-even.
        return {static_cast<int>(std::floor((a.r+b.r)/2.+.5)),static_cast<int>(std::floor((a.g+b.g)/2.+.5)),static_cast<int>(std::floor((a.b+b.b)/2.+.5))};
    }
    return hct_to_rgb(p.hue,p.chroma,tone);
}
} // namespace monet_kde
