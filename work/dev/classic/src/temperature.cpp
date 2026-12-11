#include "temperature.h"
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>
namespace monet::detail {
double raw_temperature(Hct color) {
    const auto bits=color.argb.value();
    const double r=linearized((bits>>16)&255),g=linearized((bits>>8)&255),b=linearized(bits&255);
    const double x=.18051042*b+.35762064*g+.41233895*r;
    const double y=.0722*b+.7152*g+.2126*r;
    const double z=.95034478*b+.11916382*g+.01932141*r;
    const double fx=lab_f(x/95.047),fy=lab_f(y/100.0),fz=lab_f(z/108.883);
    const double a=(fx-fy)*500.0,bb=(fy-fz)*200.0;
    const double hue=sanitize_hue(sanitize_hue(std::atan2(bb,a)*(180.0/std::numbers::pi))-50.0);
    return std::cos(hue*(std::numbers::pi/180.0))*(std::pow(std::hypot(a,bb),1.07)*.02)-.5;
}
Hct fix_disliked(Hct color) {
    const double h=std::floor(color.hue+.5),c=std::floor(color.chroma+.5),t=std::floor(color.tone+.5);
    return h>=90&&h<=111&&c>16&&t<65?Hct::from(color.hue,color.chroma,70):color;
}
Hct temperature_complement(Hct input) {
    std::vector<Hct> colors;std::vector<double> temps;
    for(int i=0;i<=360;++i)colors.push_back(Hct::from(i,input.chroma,input.tone));
    colors.push_back(input);
    std::size_t cold=0,warm=0;
    for(std::size_t i=0;i<colors.size();++i) {
        temps.push_back(raw_temperature(colors[i]));
        if(temps[i]<temps[cold])cold=i;
        if(temps[i]>=temps[warm])warm=i; // stable sort: last among equal warmest
    }
    const double cold_hue=colors[cold].hue,warm_hue=colors[warm].hue,minimum=temps[cold],range=temps[warm]-minimum;
    const auto between=[](double value,double start,double end){return start>=end?start<=value||value<=end:start<=value&&value<=end;};
    const bool inside=between(input.hue,cold_hue,warm_hue);
    const double start=inside?warm_hue:cold_hue,end=inside?cold_hue:warm_hue;
    auto result=colors[static_cast<std::size_t>(std::floor(input.hue+.5))];
    const double relative=range==0?.5:(temps.back()-minimum)/range;
    const double desired=1.0-relative;
    double best=1000;
    for(int i=0;i<=360;++i) {
        const double h=sanitize_hue(i+start);if(!between(h,start,end))continue;
        const auto j=static_cast<std::size_t>(std::floor(h+.5));
        const double candidate=range==0?std::numeric_limits<double>::quiet_NaN():(temps[j]-minimum)/range;
        const double error=std::abs(desired-candidate);
        if(error<best){result=colors[j];best=error;}
    }
    return result;
}
}
