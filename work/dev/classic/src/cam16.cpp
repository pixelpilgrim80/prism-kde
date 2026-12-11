#include "cam16.h"
#include "cam16_internal.h"
#include <array>
#include <cmath>
#include <numbers>
#include <limits>
namespace monet {
static_assert(sizeof(float)==4 && sizeof(double)==8 && std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559);
namespace {
constexpr double pi=std::numbers::pi;
double y50() {const double f=(50.0+16.0)/116.0;return f*f*f*100.0;}
float linear_f(unsigned c) {
    const float n=static_cast<float>(c)/255.f;
    return n<=.04045f ? (n/12.92f)*100.f : static_cast<float>(std::pow((.055f+n)/1.055f,2.4000000953674316))*100.f;
}
double linear_d(unsigned c) {
    const double n=c/255.0;
    return (n<=.040449936 ? n/12.92 : std::pow((n+.055)/1.055,2.4))*100.0;
}
struct FrameF {
    float n,aw,nbb,c,fl,z;
    std::array<float,3> rgbD;
    FrameF() {
        const std::array<float,3> w{95.047f,100.f,108.883f};
        const float rw=w[0]*.401288f+w[1]*.650173f+w[2]*(-.051461f);
        const float gw=w[0]*(-.250268f)+w[1]*1.204414f+w[2]*.045854f;
        const float bw=w[0]*(-.002079f)+w[1]*.048952f+w[2]*.953127f;
        const float la=static_cast<float>((std::pow((16.0+50.0)/116.0,3.0)*100.0*63.66197723675813)/100.0);
        const float f=2.f/10.f+.8f;
        c=.59f+(.69f-.59f)*((f-.9f)*10.f);
        const float d=(1.f-static_cast<float>(std::exp(static_cast<double>((-la-42.f)/92.f)))*.2777778f)*f;
        rgbD={((100.f/rw)*d+1.f)-d,((100.f/gw)*d+1.f)-d,((100.f/bw)*d+1.f)-d};
        const float k=1.f/(5.f*la+1.f),k4=k*k*k*k,kf=1.f-k4;
        fl=k4*la+.1f*kf*kf*static_cast<float>(std::cbrt(static_cast<double>(la)*5.0));
        n=static_cast<float>(std::pow((16.0+50.0)/116.0,3.0)*100.0)/100.f;
        z=static_cast<float>(std::sqrt(static_cast<double>(n)))+1.48f;
        nbb=.725f/static_cast<float>(std::pow(n,.2));
        std::array<float,3> a{};const std::array<float,3> ww{rw,gw,bw};
        for(std::size_t i=0;i<3;++i) {
            const float factor=static_cast<float>(std::pow(static_cast<double>((rgbD[i]*fl)*ww[i])/100.0,.42));
            a[i]=(factor*400.f)/(factor+27.13f);
        }
        aw=((a[0]*2.f)+a[1]+a[2]*.05f)*nbb;
    }
};
struct FrameD {
    double n,aw,nbb,c,fl,z;
    std::array<double,3> rgbD;
    FrameD() {
        const double la=(y50()*63.66197723675813)/100.0;
        const double rw=(-.051461*108.883)+(.650173*100.0+.401288*95.047);
        const double gw=(.045854*108.883)+(1.204414*100.0)+(-.250268*95.047);
        const double bw=(108.883*.953127)+(100.0*.048952)+(95.047*(-.002079));
        c=.9999999999999998*.69+(1.0-.9999999999999998)*.59;
        const double d=(1.0-std::exp((-la-42.0)/92.0)*.2777777777777778)*1.0;
        rgbD={((100.0/rw)*d+1.0)-d,((100.0/gw)*d+1.0)-d,((100.0/bw)*d+1.0)-d};
        const double five=5.0*la,k=1.0/(five+1.0),k4=k*k*k*k,kf=1.0-k4;
        fl=std::cbrt(five)*.1*kf*kf+k4*la;
        n=y50()/100.0;z=std::sqrt(n)+1.48;nbb=.725/std::pow(n,.2);
        std::array<double,3> a{};const std::array<double,3> ww{rw,gw,bw};
        for(std::size_t i=0;i<3;++i) {const double p=std::pow(((rgbD[i]*fl)*ww[i])/100.0,.42);a[i]=(p*400.0)/(p+27.13);}
        aw=(a[2]*.05+a[0]*2.0+a[1])*nbb;
    }
};
}
FrameworkCam framework_cam16(Argb color) {
    static const FrameF v;
    const auto bits=color.value();
    const float r=linear_f((bits>>16)&255),g=linear_f((bits>>8)&255),b=linear_f(bits&255);
    const float x=static_cast<float>(r*.41233895+g*.35762064+b*.18051042);
    const float y=static_cast<float>(r*.2126+g*.7152+b*.0722);
    const float z=static_cast<float>(r*.01932141+g*.11916382+b*.95034478);
    std::array<float,3> d{v.rgbD[0]*(x*.401288f+y*.650173f+z*(-.051461f)),v.rgbD[1]*(x*(-.250268f)+y*1.204414f+z*.045854f),v.rgbD[2]*(x*(-.002079f)+y*.048952f+z*.953127f)};
    std::array<float,3> a{};
    for(std::size_t i=0;i<3;++i) {
        const float p=static_cast<float>(std::pow(static_cast<double>(v.fl*std::abs(d[i]))/100.0,.42));
        const float sign=d[i]==0?d[i]:(d[i]<0?-1.f:1.f);
        a[i]=((sign*400.f)*p)/(p+27.13f);
    }
    const float aa=static_cast<float>(static_cast<double>(a[0])*11.0+static_cast<double>(a[1])*(-12.0)+a[2])/11.f;
    const float bb=static_cast<float>(static_cast<double>(a[0]+a[1])-static_cast<double>(a[2])*2.0)/9.f;
    const float u=(a[0]*20.f+a[1]*20.f+21.f*a[2])/20.f;
    const float p2=(40.f*a[0]+a[1]*20.f+a[2])/20.f;
    const float angle=(static_cast<float>(std::atan2(static_cast<double>(bb),static_cast<double>(aa)))*180.f)/3.1415927f;
    const float hue=angle<0?angle+360.f:(angle>=360.f?angle-360.f:angle);
    const float j=static_cast<float>(std::pow(static_cast<double>((v.nbb*p2)/v.aw),v.c*v.z))*100.f;
    const float hp=hue<20.14 ? hue+360.f:hue;
    const float eh=static_cast<float>(std::cos((static_cast<double>(hp)*pi)/180.0+2.0)+3.8)*.25f;
    const float p1=3846.1538f*eh*1.f*v.nbb;
    const float t=static_cast<float>(std::sqrt(static_cast<double>(aa*aa+bb*bb)))*p1/(.305f+u);
    const float alpha=static_cast<float>(std::pow(t,.9))*static_cast<float>(std::pow(1.64-std::pow(.29,v.n),.73));
    return {hue,alpha*static_cast<float>(std::sqrt(static_cast<double>(j)/100.0))};
}
double detail::seed_linearized(unsigned channel) {return linear_d(channel);}
detail::SeedViewingConditions detail::seed_viewing_conditions() {
    static const FrameD v;
    return {v.n,v.aw,v.nbb,v.c,v.fl,v.z};
}
SeedCam seed_cam16(Argb color) {
    static const FrameD v;
    const auto bits=color.value();
    const double r=linear_d((bits>>16)&255),g=linear_d((bits>>8)&255),b=linear_d(bits&255);
    const double x=.18051042*b+.35762064*g+.41233895*r;
    const double y=.0722*b+.7152*g+.2126*r;
    const double z=b*.95034478+g*.11916382+r*.01932141;
    const std::array<double,3> d{v.rgbD[0]*(-.051461*z+.650173*y+.401288*x),v.rgbD[1]*(.045854*z+1.204414*y+(-.250268)*x),v.rgbD[2]*(z*.953127+y*.048952+x*(-.002079))};
    std::array<double,3> a{};
    for(std::size_t i=0;i<3;++i) {const double p=std::pow((std::abs(d[i])*v.fl)/100.0,.42);const double sign=d[i]==0?d[i]:(d[i]<0?-1.0:1.0);a[i]=(sign*400.0*p)/(p+27.13);}
    const double aa=((-12.0)*a[1]+a[0]*11.0+a[2])/11.0;
    const double bb=(a[0]+a[1]-a[2]*2.0)/9.0;
    const double twenty=a[1]*20.0,u=(a[2]*21.0+(a[0]*20.0+twenty))/20.0;
    const double p2=(a[0]*40.0+twenty+a[2])/20.0;
    double hue=std::atan2(bb,aa)*(180.0/pi);hue=std::fmod(hue,360.0);if(hue<0)hue+=360.0;
    const double jp=(std::pow((p2*v.nbb)/v.aw,v.c*v.z)*100.0)/100.0;
    const double hp=hue<20.14?360.0+hue:hue;
    const double factor=((((std::cos(hp*(pi/180.0)+2.0)+3.8)*.25)*3846.153846153846)*1.0)*v.nbb;
    const double alpha=std::pow((std::hypot(aa,bb)*factor)/(u+.305),.9)*std::pow(1.64-std::pow(.29,v.n),.73);
    return {hue,std::sqrt(jp)*alpha};
}
}
