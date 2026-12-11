#include "quantizer.h"
#include <bit>
#include <limits>
namespace monet {
namespace {
// Java int arithmetic is modulo 2^32, including squares BEFORE double promotion.
int java_int(std::uint32_t x) { return std::bit_cast<std::int32_t>(x); }
int squared_sum(int r,int g,int b) {
    const auto x=static_cast<std::uint32_t>(r), y=static_cast<std::uint32_t>(g), z=static_cast<std::uint32_t>(b);
    return java_int(x*x+y*y+z*z);
}
struct Box { int lo[3]{},hi[3]{32,32,32}; int size() const {return (hi[0]-lo[0])*(hi[1]-lo[1])*(hi[2]-lo[2]);} };
constexpr std::size_t index(int r,int g,int b) {return static_cast<std::size_t>(r*1089+g*33+b);}
struct Moment { std::uint32_t w=0,r=0,g=0,b=0; double q=0; };
Moment operator+(Moment a,Moment b) {return {a.w+b.w,a.r+b.r,a.g+b.g,a.b+b.b,a.q+b.q};}
Moment operator-(Moment a,Moment b) {return {a.w-b.w,a.r-b.r,a.g-b.g,a.b-b.b,a.q-b.q};}
class Wu {
    std::vector<Moment> m=std::vector<Moment>(35937);
    Moment volume(Box c) const {
        const auto at=[&](int r,int g,int b){return m[index(r,g,b)];};
        return at(c.hi[0],c.hi[1],c.hi[2])-at(c.hi[0],c.hi[1],c.lo[2])
             - at(c.hi[0],c.lo[1],c.hi[2])+at(c.hi[0],c.lo[1],c.lo[2])
             - at(c.lo[0],c.hi[1],c.hi[2])+at(c.lo[0],c.hi[1],c.lo[2])
             + at(c.lo[0],c.lo[1],c.hi[2])-at(c.lo[0],c.lo[1],c.lo[2]);
    }
    static double score(Moment v) { return static_cast<double>(squared_sum(java_int(v.r),java_int(v.g),java_int(v.b)))/java_int(v.w); }
    double variance(Box b) const {const auto v=volume(b);return v.q-score(v);}
    std::pair<int,double> maximize(Box b,int axis) const {
        const auto whole=volume(b);
        double best=0; int cut=-1;
        for (int p=b.lo[axis]+1;p<b.hi[axis];++p) {
            Box half=b; half.hi[axis]=p;
            const auto one=volume(half),two=whole-one;
            if(one.w==0 || two.w==0) continue;
            const double s=score(one)+score(two);
            if(s>best) {best=s;cut=p;}
        }
        return {cut,best};
    }
    bool cut(Box& one,Box& two) const {
        const auto r=maximize(one,0),g=maximize(one,1),b=maximize(one,2);
        int axis=0,p=r.first;
        if(r.second<g.second || r.second<b.second) {
            if(g.second>=r.second && g.second>=b.second) {axis=1;p=g.first;}
            else {axis=2;p=b.first;}
        } else if(p<0) return false;
        two=one;one.hi[axis]=p;two.lo[axis]=p;
        return true;
    }
public:
    explicit Wu(const std::vector<ColorPopulation>& pixels) {
        for (const auto& e:pixels) {
            const auto c=e.color.value();
            const auto r=(c>>16)&255,g=(c>>8)&255,b=c&255;
            const auto count=static_cast<std::uint32_t>(e.population);
            auto& v=m[index(static_cast<int>((r>>3)+1),static_cast<int>((g>>3)+1),static_cast<int>((b>>3)+1))];
            v.w+=count;v.r+=r*count;v.g+=g*count;v.b+=b*count;
            v.q+=java_int(count*(r*r+g*g+b*b));
        }
        for(int r=1;r<=32;++r) {
            std::array<Moment,33> area{};
            for(int g=1;g<=32;++g) {
                Moment line;
                for(int b=1;b<=32;++b) {
                    const auto i=index(r,g,b);
                    line=line+m[i];area[static_cast<std::size_t>(b)]=area[static_cast<std::size_t>(b)]+line;
                    m[i]=m[index(r-1,g,b)]+area[static_cast<std::size_t>(b)];
                }
            }
        }
    }
    std::vector<Argb> run(int maximum) const {
        std::vector<Box> boxes(static_cast<std::size_t>(maximum));
        std::vector<double> variances(static_cast<std::size_t>(maximum));
        int next=0,generated=0;
        for(int i=1;i<maximum;++i) {
            if(cut(boxes[static_cast<std::size_t>(next)],boxes[static_cast<std::size_t>(i)])) {
                for(int k: {next,i}) variances[static_cast<std::size_t>(k)]=boxes[static_cast<std::size_t>(k)].size()>1 ? variance(boxes[static_cast<std::size_t>(k)]) : 0;
            } else {variances[static_cast<std::size_t>(next)]=0;--i;}
            next=0;double best=variances[0];
            for(int k=1;k<=i;++k) if(variances[static_cast<std::size_t>(k)]>best) {best=variances[static_cast<std::size_t>(k)];next=k;}
            generated=i+1;
            if(best<=0) break;
        }
        std::vector<Argb> result;
        for(int i=0;i<generated;++i) {
            const auto v=volume(boxes[static_cast<std::size_t>(i)]);
            if(java_int(v.w)>0) {
                const auto w=java_int(v.w);
                const auto r=static_cast<std::uint32_t>(java_int(v.r)/w),g=static_cast<std::uint32_t>(java_int(v.g)/w),b=static_cast<std::uint32_t>(java_int(v.b)/w);
                result.emplace_back(0xff000000U | (r<<16) | (g<<8) | b);
            }
        }
        return result;
    }
};
}
WuResult WuQuantizer::quantize(std::span<const Argb> pixels,int maximum) {
    if(maximum<1 || maximum>128) throw std::out_of_range("supported maximum colors: 1..128");
    if(pixels.empty()) throw std::invalid_argument("empty quantization input");
    WuResult result{{},QuantizerMap::quantize(pixels)};
    if(result.input.size()<=static_cast<std::size_t>(maximum)) {
        for(const auto& e:result.input) result.clusters.push_back(e.color);
    } else result.clusters=Wu(result.input).run(maximum);
    // Original createBoxes(1) returns resultCount=0, hence no seeds. Do not repair.
    return result;
}
}
