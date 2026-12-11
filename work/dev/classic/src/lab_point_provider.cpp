#include "quantizer.h"
#include <cmath>
namespace monet {
namespace {
using Matrix=std::array<float,9>;
float clamp(float x,float lo,float hi) {return x<lo?lo:(x>hi?hi:x);}
LabPoint multiply(const Matrix& m,LabPoint v) {
    return {m[0]*v[0]+m[3]*v[1]+m[6]*v[2],m[1]*v[0]+m[4]*v[1]+m[7]*v[2],m[2]*v[0]+m[5]*v[1]+m[8]*v[2]};
}
Matrix multiply(const Matrix& a,const Matrix& b) {
    Matrix out{};
    for(std::size_t j=0;j<3;++j) for(std::size_t i=0;i<3;++i)
        out[j*3+i]=a[i]*b[j*3]+a[3+i]*b[j*3+1]+a[6+i]*b[j*3+2];
    return out;
}
Matrix inverse(const Matrix& m) {
    const float a=m[0],b=m[3],c=m[6],d=m[1],e=m[4],f=m[7],g=m[2],h=m[5],i=m[8];
    const float A=e*i-f*h,B=f*g-d*i,C=d*h-e*g;
    const float det=a*A+b*B+c*C;
    return {A/det,B/det,C/det,(c*h-b*i)/det,(a*i-c*g)/det,(b*g-a*h)/det,(b*f-c*e)/det,(c*d-a*f)/det,(a*e-b*d)/det};
}
Matrix srgb_d50() {
    // ColorSpace.Rgb.computeXYZMatrix, float operations in recovered order.
    const float Rx=.64f,Ry=.33f,Gx=.3f,Gy=.6f,Bx=.15f,By=.06f,Wx=.31271f,Wy=.32902f;
    const float rx=(1.f-Rx)/Ry,gx=(1.f-Gx)/Gy,bx=(1.f-Bx)/By,wx=(1.f-Wx)/Wy;
    const float rr=Rx/Ry,gg=Gx/Gy,bb=Bx/By,ww=Wx/Wy;
    const float BY=((wx-rx)*(gg-rr)-(ww-rr)*(gx-rx))/((bx-rx)*(gg-rr)-(bb-rr)*(gx-rx));
    const float GY=((ww-rr)-(bb-rr)*BY)/(gg-rr),RY=(1.f-GY)-BY;
    const float r=RY/Ry,g=GY/Gy,b=BY/By;
    const Matrix rgb{r*Rx,RY,((1.f-Rx)-Ry)*r,g*Gx,GY,((1.f-Gx)-Gy)*g,b*Bx,BY,((1.f-Bx)-By)*b};
    const Matrix bradford{.8951f,-.7502f,.0389f,.2664f,1.7135f,-.0685f,-.1614f,.0367f,1.0296f};
    const auto src=multiply(bradford,LabPoint{Wx/Wy,1.f,((1.f-Wx)-Wy)/Wy});
    const auto dst=multiply(bradford,LabPoint{.964212f,1.f,.825188f});
    Matrix diagonal=bradford;
    for(std::size_t j=0;j<3;++j) for(std::size_t i=0;i<3;++i) diagonal[j*3+i]=(dst[i]/src[i])*bradford[j*3+i];
    return multiply(multiply(inverse(bradford),diagonal),rgb);
}
const Matrix& transform() {static const Matrix m=srgb_d50();return m;}
const Matrix& reverse() {static const Matrix m=inverse(transform());return m;}
constexpr double a=.9478672985781991,b=.05213270142180095,c=.07739938080495357,d=.04045,g=2.4;
float eotf(float x) {const double v=clamp(x,0,1);return static_cast<float>(v>=d ? std::pow(a*v+b,g) : c*v);}
float oetf(float x) {
    const double v=x;
    const double encoded=v>=d*c ? (std::pow(v,1.0/g)-b)/a : v/c;
    // ColorSpace.Rgb double clamp maps NaN to mMax (1), unlike Lab.clamp.
    return static_cast<float>(encoded<0 ? 0 : (encoded<=1 ? encoded : 1));
}
}
LabPoint LabPointProvider::from_argb(Argb color) {
    const auto bits=color.value();
    auto v=multiply(transform(),LabPoint{eotf(static_cast<float>((bits>>16)&255)/255.f),eotf(static_cast<float>((bits>>8)&255)/255.f),eotf(static_cast<float>(bits&255)/255.f)});
    for(std::size_t i=0;i<3;++i) {
        const float w=std::array<float,3>{.964212f,1.f,.825188f}[i];
        const float x=v[i]/w;
        v[i]=x>.008856452f ? static_cast<float>(std::pow(static_cast<double>(x),1.0/3.0)) : x*7.787037f+.13793103f;
    }
    return {clamp(116.f*v[1]-16.f,0,100),clamp((v[0]-v[1])*500.f,-128,128),clamp((v[1]-v[2])*200.f,-128,128)};
}
Argb LabPointProvider::to_argb(LabPoint point) {
    const float fy=(clamp(point[0],0,100)+16.f)/116.f;
    const float fx=clamp(point[1],-128,128)*.002f+fy;
    const float fz=fy-clamp(point[2],-128,128)*.005f;
    const auto pivot=[](float x) {return x>.20689656f ? x*x*x : (x-.13793103f)*.12841855f;};
    const auto rgb=multiply(reverse(),LabPoint{.964212f*pivot(fx),pivot(fy),.825188f*pivot(fz)});
    const auto channel=[](float x) {return static_cast<std::uint32_t>(255.f*oetf(x)+.5f);};
    return Argb(0xff000000U | (channel(rgb[0])<<16) | (channel(rgb[1])<<8) | channel(rgb[2]));
}
float LabPointProvider::distance(const LabPoint& a,const LabPoint& b) {
    // Subtraction is float before widening to double in LABPointProvider.
    const double l=a[0]-b[0],x=a[1]-b[1],y=a[2]-b[2];
    return static_cast<float>(l*l+x*x+y*y);
}
}
