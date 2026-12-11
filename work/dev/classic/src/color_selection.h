#ifndef MONET_COLOR_SELECTION_H
#define MONET_COLOR_SELECTION_H
#include "cam16.h"
#include "quantizer.h"
namespace monet {
struct RankedColor {
    Argb color;
    double hue;
    double chroma;
    double proportion;
    double score;
};
struct MainColorsResult {
    std::vector<Argb> colors;
    std::vector<RankedColor> ranking;
};
enum class PopulationOrder { supplied, android_bitmap_put };
class MainColors final {
public:
    // Input order is the iteration order of the original allColors Map.
    static MainColorsResult select(std::span<const ColorPopulation> populations);
    static WallpaperColors resolve(const PendingWallpaperColors& pending, ColorHints hints,
                                   InputMetadata metadata, PopulationOrder order);
};
enum class SeedStyle { ordinary, content };
struct SeedSelection {
    std::vector<Argb> colors;
    bool used_fallback;
    bool zero_population_branch;
    int separation_degrees; // 0 in mainColors branch; 90 with candidates, 15 if none survive
    std::vector<RankedColor> ranking;
};
class SeedSelector final {
public:
    static SeedSelection select(const WallpaperColors& colors, bool filter);
    // Ruby ColorScheme(WallpaperColors,...,style) calls filter=(style!=6).
    static SeedSelection for_style(const WallpaperColors& colors, SeedStyle style);
};
namespace detail {
bool histogram_includes(double chroma,bool filter);
bool seed_candidate(double chroma,double proportion,bool filter);
double seed_score(double chroma,double proportion);
double seed_hue_difference(double a,double b);
float main_hue_difference(float a,float b);
double hue_neighborhood(const std::array<double,360>& histogram,int hue,bool inclusive_upper);
}
}
#endif
