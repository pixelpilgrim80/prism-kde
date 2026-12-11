#ifndef MONET_CONTRAST_H
#define MONET_CONTRAST_H
namespace monet::contrast {
// Tone/Y inputs: finite 0..100. Ratios: finite and >0 (including synthetic <1).
double y_from_tone(double tone);
double ratio_of_ys(double y_a, double y_b);
double ratio_of_tones(double tone_a, double tone_b);
// Finite tones outside 0..100 return the original -1 sentinel.
double lighter(double tone, double ratio);
double darker(double tone, double ratio);
bool tone_prefers_light_foreground(double tone);
double foreground_tone(double background_tone, double ratio);
}
#endif
