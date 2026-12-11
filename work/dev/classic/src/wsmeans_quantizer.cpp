#include "quantizer.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
namespace monet {
WSMeansResult WSMeansQuantizer::quantize(const std::vector<ColorPopulation>& input,
                                       std::span<const Argb> seeds,int maximum) {
    if(maximum<1 || maximum>128) throw std::out_of_range("supported maximum colors: 1..128");
    if(input.empty()) throw std::invalid_argument("empty WSMeans input");
    if(seeds.empty()) throw ReconstructionBlocked("recovered unseeded WSMeans initialization is invalid; no substitute");
    std::set<std::uint32_t> keys;
    std::int64_t total=0;
    std::vector<LabPoint> points,clusters;
    for(const auto& e:input) {
        if(e.population<=0 || e.population>std::numeric_limits<std::int32_t>::max() || !keys.insert(e.color.value()).second)
            throw std::invalid_argument("WSMeans requires positive unique ordered histogram");
        total+=e.population;
        if(total>std::numeric_limits<std::int32_t>::max()) throw std::out_of_range("WSMeans total exceeds Java int");
        points.push_back(LabPointProvider::from_argb(e.color));
    }
    const auto k=std::min({static_cast<std::size_t>(maximum),seeds.size(),points.size()});
    for(Argb seed: seeds.first(k)) clusters.push_back(LabPointProvider::from_argb(seed));
    std::vector<std::size_t> assignment(points.size());
    std::vector<int> populations(points.size()); // original initialization is per POINT
    JavaRandom random(272008);
    for(std::size_t i=0;i<points.size();++i) {
        assignment[i]=static_cast<std::size_t>(random.next_int(static_cast<int>(k)));
        populations[i]=static_cast<int>(input[i].population);
    }
    WSMeansResult result;
    std::vector<std::vector<float>> distances(k,std::vector<float>(k));
    std::vector<std::vector<std::size_t>> order(k,std::vector<std::size_t>(k));
    for(int iteration=0;iteration<10;++iteration) {
        for(std::size_t i=0;i<k;++i) for(std::size_t j=i+1;j<k;++j)
            distances[i][j]=distances[j][i]=LabPointProvider::distance(clusters[i],clusters[j]);
        for(std::size_t i=0;i<k;++i) {
            std::iota(order[i].begin(),order[i].end(),0);
            std::stable_sort(order[i].begin(),order[i].end(),[&](auto x,auto y) {
                // Float.compare: NaNs after finite distances; signed zero ordered.
                const auto a=distances[i][x],b=distances[i][y];
                if(std::isnan(a)) return false;
                if(std::isnan(b)) return true;
                if(a==b) return std::signbit(a) && !std::signbit(b);
                return a<b;
            });
        }
        bool moved=false;
        for(std::size_t i=0;i<points.size();++i) {
            const auto previous=assignment[i];
            const float before=LabPointProvider::distance(points[i],clusters[previous]);
            float minimum=before;
            std::size_t chosen=previous;
            for(std::size_t j=1;j<k;++j) {
                const auto t=order[previous][j];
                if(distances[previous][t]>=4.f*before) break;
                const auto distance=LabPointProvider::distance(points[i],clusters[t]);
                if(distance<minimum) {minimum=distance;chosen=t;}
            }
            if(chosen!=previous) {
                const float change=static_cast<float>(std::abs(std::sqrt(static_cast<double>(minimum))-std::sqrt(static_cast<double>(before))));
                if(change>3.f) {moved=true;assignment[i]=chosen;}
            }
        }
        if(!moved) break; // intentionally before population recomputation, even iteration 0
        populations.assign(k,0);
        std::vector<LabPoint> sums(k);
        for(std::size_t i=0;i<points.size();++i) {
            const auto t=assignment[i];const int count=static_cast<int>(input[i].population);
            populations[t]+=count;
            for(std::size_t j=0;j<3;++j) sums[t][j]=sums[t][j]+points[i][j]*static_cast<float>(count);
        }
        for(std::size_t i=0;i<k;++i) for(std::size_t j=0;j<3;++j)
            // Empty clusters produce Java 0/0 -> NaN. Do not reseed or drop them.
            clusters[i][j]=populations[i]==0 ? std::numeric_limits<float>::quiet_NaN() : sums[i][j]/static_cast<float>(populations[i]);
        ++result.recalculations;
    }
    for(std::size_t i=0;i<k;++i) result.swatches.push_back({LabPointProvider::to_argb(clusters[i]),populations[i]});
    return result;
}
}
