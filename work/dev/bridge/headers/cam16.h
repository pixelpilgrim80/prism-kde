#ifndef MONET_CAM16_H
#define MONET_CAM16_H
#include "wallpaper_colors.h"
namespace monet {
struct FrameworkCam { float hue; float chroma; };
struct SeedCam { double hue; double chroma; };
// Forward transforms only. Default viewing conditions, RGB only (alpha ignored).
FrameworkCam framework_cam16(Argb color);
SeedCam seed_cam16(Argb color);
}
#endif
