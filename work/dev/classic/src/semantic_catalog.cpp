// R2: source-transcribed definitions; see tests/generate_catalog.py and inventory.json.
#include "semantic_catalog.h"
#include "catalog_helpers.h"
namespace monet::integration {
namespace {
using namespace catalog_helpers;
RolePtr role_2021_background() {
auto r=std::make_shared<Role>(); r->name="background";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 16: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 6.0 : 98.0);
};
return r;
}
RolePtr role_2021_control_activated() {
auto r=std::make_shared<Role>(); r->name="control_activated";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda9 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda9 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 30.0 : 90.0);
};
return r;
}
RolePtr role_2021_control_normal() {
auto r=std::make_shared<Role>(); r->name="control_normal";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 2: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 80.0 : 30.0);
};
return r;
}
RolePtr role_2021_error() {
auto r=std::make_shared<Role>(); r->name="error";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda13 case 11: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 12: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 80.0 : 40.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 12: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("error_container", s.effective_spec), catalog_role("error", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 13: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 7.0};
};
return r;
}
RolePtr role_2021_error_container() {
auto r=std::make_shared<Role>(); r->name="error_container";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda0 case 27: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.error;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 28: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 30.0 : 90.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 7: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("error_container", s.effective_spec), catalog_role("error", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 29: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_inverse_on_surface() {
auto r=std::make_shared<Role>(); r->name="inverse_on_surface";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 11: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 12: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 20.0 : 95.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 26: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("inverse_surface", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 14: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_inverse_primary() {
auto r=std::make_shared<Role>(); r->name="inverse_primary";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 40.0 : 80.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 9: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("inverse_surface", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 5: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 7.0};
};
return r;
}
RolePtr role_2021_inverse_surface() {
auto r=std::make_shared<Role>(); r->name="inverse_surface";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda0 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 2: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 90.0 : 20.0);
};
return r;
}
RolePtr role_2021_on_background() {
auto r=std::make_shared<Role>(); r->name="on_background";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 20: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 21: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 90.0 : 10.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 11: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("background", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 22: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 3.0, 4.5, 7.0};
};
return r;
}
RolePtr role_2021_on_error() {
auto r=std::make_shared<Role>(); r->name="on_error";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 2: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 3: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 20.0 : 100.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 22: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("error", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 4: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_error_container() {
auto r=std::make_shared<Role>(); r->name="on_error_container";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 10: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 11: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool zIsMonochrome = is_mono(dynamicScheme);
[[maybe_unused]] bool z = dynamicScheme.input.dark;
if (zIsMonochrome) {
return (z ? 90.0 : 10.0);
}
return (z ? 90.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 10: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("error_container", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 12: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_primary() {
auto r=std::make_shared<Role>(); r->name="on_primary";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 21: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 22: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme3 = s;
[[maybe_unused]] bool zIsMonochrome = is_mono(dynamicScheme3);
[[maybe_unused]] bool z3 = dynamicScheme3.input.dark;
if (zIsMonochrome) {
return (z3 ? 10.0 : 90.0);
}
return (z3 ? 20.0 : 100.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 29: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("primary", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 23: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_primary_container() {
auto r=std::make_shared<Role>(); r->name="on_primary_container";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 21: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::monochrome;

[[maybe_unused]] const auto& dynamicScheme2 = s;
if (is_fidelity(dynamicScheme2)) {
return (contrast::foreground_tone(base_tone("primary_container", dynamicScheme2), 4.5));
}
[[maybe_unused]] Variant variant2 = dynamicScheme2.input.variant;
[[maybe_unused]] bool z3 = dynamicScheme2.input.dark;
if (variant2 == variant) {
return (z3 ? 0.0 : 100.0);
}
return (z3 ? 90.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 19: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("primary_container", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 22: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_primary_fixed() {
auto r=std::make_shared<Role>(); r->name="on_primary_fixed";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 26: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 0: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 100.0 : 10.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 11: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("primary_fixed_dim", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 17: secondBackground
r->second=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("primary_fixed", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 27: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_primary_fixed_variant() {
auto r=std::make_shared<Role>(); r->name="on_primary_fixed_variant";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 16: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 17: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 90.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 15: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("primary_fixed_dim", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 16: secondBackground
r->second=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("primary_fixed", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 18: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_secondary() {
auto r=std::make_shared<Role>(); r->name="on_secondary";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 27: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 28: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme4 = s;
[[maybe_unused]] bool zIsMonochrome2 = is_mono(dynamicScheme4);
[[maybe_unused]] bool z2 = dynamicScheme4.input.dark;
if (zIsMonochrome2) {
return (z2 ? 10.0 : 100.0);
}
return (z2 ? 20.0 : 100.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 13: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("secondary", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 29: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_secondary_container() {
auto r=std::make_shared<Role>(); r->name="on_secondary_container";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 9: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 24: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] const auto& dynamicScheme3 = s;
[[maybe_unused]] bool zIsMonochrome = is_mono(dynamicScheme3);
[[maybe_unused]] bool z4 = dynamicScheme3.input.dark;
if (zIsMonochrome) {
return (z4 ? 90.0 : 10.0);
}
if (is_fidelity(dynamicScheme3)) {
return (contrast::foreground_tone(base_tone("secondary_container", dynamicScheme3), 4.5));
}
return (z4 ? 90.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 25: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("secondary_container", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 10: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_secondary_fixed() {
auto r=std::make_shared<Role>(); r->name="on_secondary_fixed";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (10.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 8: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("secondary_fixed_dim", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 9: secondBackground
r->second=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("secondary_fixed", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 5: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_secondary_fixed_variant() {
auto r=std::make_shared<Role>(); r->name="on_secondary_fixed_variant";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 25: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 26: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 25.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 20: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("secondary_fixed_dim", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 21: secondBackground
r->second=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("secondary_fixed", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 28: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_surface() {
auto r=std::make_shared<Role>(); r->name="on_surface";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 0: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 0: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 90.0 : 10.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 0: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_surface_variant() {
auto r=std::make_shared<Role>(); r->name="on_surface_variant";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 27: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 28: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 80.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 29: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_tertiary() {
auto r=std::make_shared<Role>(); r->name="on_tertiary";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 20: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool zIsMonochrome2 = is_mono(dynamicScheme);
[[maybe_unused]] bool z2 = dynamicScheme.input.dark;
if (zIsMonochrome2) {
return (z2 ? 10.0 : 90.0);
}
return (z2 ? 20.0 : 100.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 6: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("tertiary", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 21: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_tertiary_container() {
auto r=std::make_shared<Role>(); r->name="on_tertiary_container";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 15: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 27: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] const auto& dynamicScheme4 = s;
[[maybe_unused]] bool zIsMonochrome2 = is_mono(dynamicScheme4);
[[maybe_unused]] bool z5 = dynamicScheme4.input.dark;
if (zIsMonochrome2) {
return (z5 ? 0.0 : 100.0);
}
if (is_fidelity(dynamicScheme4)) {
return (contrast::foreground_tone(base_tone("tertiary_container", dynamicScheme4), 4.5));
}
return (z5 ? 90.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 28: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("tertiary_container", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 16: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_on_tertiary_fixed() {
auto r=std::make_shared<Role>(); r->name="on_tertiary_fixed";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (is_mono(dynamicScheme) ? 100.0 : 10.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 1: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("tertiary_fixed_dim", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 2: secondBackground
r->second=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("tertiary_fixed", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 5: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{4.5, 7.0, 11.0, 21.0};
};
return r;
}
RolePtr role_2021_on_tertiary_fixed_variant() {
auto r=std::make_shared<Role>(); r->name="on_tertiary_fixed_variant";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 10: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 11: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (is_mono(dynamicScheme) ? 90.0 : 30.0);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 4: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("tertiary_fixed_dim", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 5: secondBackground
r->second=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return catalog_role("tertiary_fixed", s.effective_spec);
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 12: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 11.0};
};
return r;
}
RolePtr role_2021_outline() {
auto r=std::make_shared<Role>(); r->name="outline";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda3 case 23: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 24: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 60.0 : 50.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 25: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.5, 3.0, 4.5, 7.0};
};
return r;
}
RolePtr role_2021_outline_variant() {
auto r=std::make_shared<Role>(); r->name="outline_variant";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda3 case 4: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 5: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 30.0 : 80.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 6: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_primary() {
auto r=std::make_shared<Role>(); r->name="primary";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 9: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 10: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool zIsMonochrome = is_mono(dynamicScheme);
[[maybe_unused]] bool z = dynamicScheme.input.dark;
if (zIsMonochrome) {
return (z ? 100.0 : 0.0);
}
return (z ? 80.0 : 40.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 5: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("primary_container", s.effective_spec), catalog_role("primary", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 11: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 7.0};
};
return r;
}
RolePtr role_2021_primary_container() {
auto r=std::make_shared<Role>(); r->name="primary_container";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 7: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 3: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
if (is_fidelity(dynamicScheme)) {
return (dynamicScheme.source.tone);
}
[[maybe_unused]] Variant variant = dynamicScheme.input.variant;
[[maybe_unused]] bool z = dynamicScheme.input.dark;
if (variant == Variant::monochrome) {
return (z ? 85.0 : 25.0);
}
return (z ? 30.0 : 90.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 4: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("primary_container", s.effective_spec), catalog_role("primary", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 8: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_primary_fixed() {
auto r=std::make_shared<Role>(); r->name="primary_fixed";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda6 case 25: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda9 case 0: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (is_mono(dynamicScheme) ? 40.0 : 90.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 0: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity = TonePolarity::lighter;

return Pair{catalog_role("primary_fixed", s.effective_spec), catalog_role("primary_fixed_dim", s.effective_spec), 10.0, tonePolarity, true, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 9: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_primary_fixed_dim() {
auto r=std::make_shared<Role>(); r->name="primary_fixed_dim";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 2: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 30.0 : 80.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 2: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


TonePolarity tonePolarity = TonePolarity::lighter;

return Pair{catalog_role("primary_fixed", s.effective_spec), catalog_role("primary_fixed_dim", s.effective_spec), 10.0, tonePolarity, true, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 3: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_secondary() {
auto r=std::make_shared<Role>(); r->name="secondary";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda1 case 24: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 25: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 80.0 : 40.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 1: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("secondary_container", s.effective_spec), catalog_role("secondary", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 26: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 7.0};
};
return r;
}
RolePtr role_2021_secondary_container() {
auto r=std::make_shared<Role>(); r->name="secondary_container";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda13 case 14: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 13: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::monochrome;
[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool z = dynamicScheme.input.dark;
[[maybe_unused]] double d = z ? 30.0 : 90.0;
if (dynamicScheme.input.variant == variant) {
return (z ? 30.0 : 85.0);
}
if (!is_fidelity(dynamicScheme)) {
return (d);
}
[[maybe_unused]] const auto& tonalPalette = dynamicScheme.secondary;
[[maybe_unused]] double d2 = tonalPalette.hue();
[[maybe_unused]] double d3 = tonalPalette.chroma();
[[maybe_unused]] bool z2 = dynamicScheme.input.dark;
Hct hctFrom = hct_at(d2, d3, d);
[[maybe_unused]] double dMax = hctFrom.chroma;
if (dMax < d3) {
while (hctFrom.chroma < d3) {
[[maybe_unused]] double d4 = d + (!z2 ? -1.0 : 1.0);
[[maybe_unused]] double d5 = dMax;
[[maybe_unused]] double d6 = d2;
Hct hctFrom2 = hct_at(d6, d3, d4);
[[maybe_unused]] double d7 = hctFrom2.chroma;
if (d5 <= d7 && std::abs(d7 - d3) >= 0.4) {
if (std::abs(hctFrom2.chroma - d3) < std::abs(hctFrom.chroma - d3)) {
hctFrom = hctFrom2;
}
dMax = std::max(d5, hctFrom2.chroma);
d2 = d6;
d = d4;
} else {
d = d4;
break;
}
}
}
return (d);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 14: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("secondary_container", s.effective_spec), catalog_role("secondary", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 15: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_secondary_fixed() {
auto r=std::make_shared<Role>(); r->name="secondary_fixed";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda1 case 5: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 7: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 80.0 : 90.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 23: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity = TonePolarity::lighter;

return Pair{catalog_role("secondary_fixed", s.effective_spec), catalog_role("secondary_fixed_dim", s.effective_spec), 10.0, tonePolarity, true, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 8: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_secondary_fixed_dim() {
auto r=std::make_shared<Role>(); r->name="secondary_fixed_dim";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 27: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 28: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 70.0 : 80.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 8: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


TonePolarity tonePolarity = TonePolarity::lighter;

return Pair{catalog_role("secondary_fixed", s.effective_spec), catalog_role("secondary_fixed_dim", s.effective_spec), 10.0, tonePolarity, true, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 29: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_surface() {
auto r=std::make_shared<Role>(); r->name="surface";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda13 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 20: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 6.0 : 98.0);
};
return r;
}
RolePtr role_2021_surface_bright() {
auto r=std::make_shared<Role>(); r->name="surface_bright";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda6 case 0: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 15: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp;
[[maybe_unused]] const auto& dynamicScheme2 = s;
if (dynamicScheme2.input.dark) {
[[maybe_unused]] double d2 = dynamicScheme2.input.contrast;
dLerp = 24.0;
if (d2 > -1.0) {
if (d2 < 0.0) {
dLerp = lerp(24.0, 24.0, (d2 - (-1.0)) / 1.0);
} else if (d2 < 0.5) {
dLerp = lerp(24.0, 29.0, (d2 - 0.0) / 0.5);
} else {
dLerp = d2 < 1.0 ? lerp(29.0, 34.0, (d2 - 0.5) / 0.5) : 34.0;
}
}
} else {
dLerp = 98.0;
}
return (dLerp);
};
return r;
}
RolePtr role_2021_surface_container() {
auto r=std::make_shared<Role>(); r->name="surface_container";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 12: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 13: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp;

[[maybe_unused]] double d;

[[maybe_unused]] double dLerp2;
[[maybe_unused]] const auto& dynamicScheme2 = s;
[[maybe_unused]] bool z2 = dynamicScheme2.input.dark;
[[maybe_unused]] double d3 = dynamicScheme2.input.contrast;
if (z2) {
dLerp = 12.0;
if (d3 > -1.0) {
if (d3 < 0.0) {
dLerp = lerp(12.0, 12.0, (d3 - (-1.0)) / 1.0);
} else if (d3 < 0.5) {
dLerp = lerp(12.0, 16.0, (d3 - 0.0) / 0.5);
} else {
d = 20.0;
if (d3 < 1.0) {
dLerp = lerp(16.0, 20.0, (d3 - 0.5) / 0.5);
} else {
dLerp = d;
}
}
}
} else {
dLerp = 94.0;
if (d3 > -1.0) {
if (d3 < 0.0) {
dLerp2 = lerp(94.0, 94.0, (d3 - (-1.0)) / 1.0);
} else if (d3 < 0.5) {
dLerp2 = lerp(94.0, 92.0, (d3 - 0.0) / 0.5);
} else {
d = 90.0;
if (d3 < 1.0) {
dLerp2 = lerp(92.0, 90.0, (d3 - 0.5) / 0.5);
} else {
dLerp2 = d;
}
}
dLerp = dLerp2;
}
}
return (dLerp);
};
return r;
}
RolePtr role_2021_surface_container_high() {
auto r=std::make_shared<Role>(); r->name="surface_container_high";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda1 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 13: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp;

[[maybe_unused]] double d;

[[maybe_unused]] double dLerp2;
[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool z = dynamicScheme.input.dark;
[[maybe_unused]] double d3 = dynamicScheme.input.contrast;
if (z) {
dLerp = 17.0;
if (d3 > -1.0) {
if (d3 < 0.0) {
dLerp = lerp(17.0, 17.0, (d3 - (-1.0)) / 1.0);
} else if (d3 < 0.5) {
dLerp = lerp(17.0, 21.0, (d3 - 0.0) / 0.5);
} else {
d = 25.0;
if (d3 < 1.0) {
dLerp = lerp(21.0, 25.0, (d3 - 0.5) / 0.5);
} else {
dLerp = d;
}
}
}
} else {
dLerp = 92.0;
if (d3 > -1.0) {
if (d3 < 0.0) {
dLerp2 = lerp(92.0, 92.0, (d3 - (-1.0)) / 1.0);
} else if (d3 < 0.5) {
dLerp2 = lerp(92.0, 88.0, (d3 - 0.0) / 0.5);
} else {
d = 85.0;
if (d3 < 1.0) {
dLerp2 = lerp(88.0, 85.0, (d3 - 0.5) / 0.5);
} else {
dLerp2 = d;
}
}
dLerp = dLerp2;
}
}
return (dLerp);
};
return r;
}
RolePtr role_2021_surface_container_highest() {
auto r=std::make_shared<Role>(); r->name="surface_container_highest";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda1 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 20: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp3;

[[maybe_unused]] double d2;

[[maybe_unused]] double dLerp4;
[[maybe_unused]] const auto& dynamicScheme2 = s;
[[maybe_unused]] bool z2 = dynamicScheme2.input.dark;
[[maybe_unused]] double d4 = dynamicScheme2.input.contrast;
if (z2) {
dLerp3 = 22.0;
if (d4 > -1.0) {
if (d4 < 0.0) {
dLerp3 = lerp(22.0, 22.0, (d4 - (-1.0)) / 1.0);
} else if (d4 < 0.5) {
dLerp3 = lerp(22.0, 26.0, (d4 - 0.0) / 0.5);
} else {
d2 = 30.0;
if (d4 < 1.0) {
dLerp3 = lerp(26.0, 30.0, (d4 - 0.5) / 0.5);
} else {
dLerp3 = d2;
}
}
}
} else {
dLerp3 = 90.0;
if (d4 > -1.0) {
if (d4 < 0.0) {
dLerp4 = lerp(90.0, 90.0, (d4 - (-1.0)) / 1.0);
} else if (d4 < 0.5) {
dLerp4 = lerp(90.0, 84.0, (d4 - 0.0) / 0.5);
} else {
d2 = 80.0;
if (d4 < 1.0) {
dLerp4 = lerp(84.0, 80.0, (d4 - 0.5) / 0.5);
} else {
dLerp4 = d2;
}
}
dLerp3 = dLerp4;
}
}
return (dLerp3);
};
return r;
}
RolePtr role_2021_surface_container_low() {
auto r=std::make_shared<Role>(); r->name="surface_container_low";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda13 case 23: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 24: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp;

[[maybe_unused]] double d;

[[maybe_unused]] double dLerp2;
[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool z = dynamicScheme.input.dark;
[[maybe_unused]] double d2 = dynamicScheme.input.contrast;
if (z) {
dLerp = 10.0;
if (d2 > -1.0) {
if (d2 < 0.0) {
dLerp = lerp(10.0, 10.0, (d2 - (-1.0)) / 1.0);
} else if (d2 < 0.5) {
dLerp = lerp(10.0, 11.0, (d2 - 0.0) / 0.5);
} else {
d = 12.0;
if (d2 < 1.0) {
dLerp = lerp(11.0, 12.0, (d2 - 0.5) / 0.5);
} else {
dLerp = d;
}
}
}
} else {
dLerp = 96.0;
if (d2 > -1.0) {
if (d2 < 0.0) {
dLerp2 = lerp(96.0, 96.0, (d2 - (-1.0)) / 1.0);
} else if (d2 < 0.5) {
dLerp2 = lerp(96.0, 96.0, (d2 - 0.0) / 0.5);
} else {
d = 95.0;
if (d2 < 1.0) {
dLerp2 = lerp(96.0, 95.0, (d2 - 0.5) / 0.5);
} else {
dLerp2 = d;
}
}
dLerp = dLerp2;
}
}
return (dLerp);
};
return r;
}
RolePtr role_2021_surface_container_lowest() {
auto r=std::make_shared<Role>(); r->name="surface_container_lowest";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda6 case 18: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 19: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp2;

[[maybe_unused]] double d = 100.0;
[[maybe_unused]] const auto& dynamicScheme3 = s;
if (dynamicScheme3.input.dark) {
[[maybe_unused]] double d3 = dynamicScheme3.input.contrast;
d = 4.0;
if (d3 > -1.0) {
if (d3 < 0.0) {
dLerp2 = lerp(4.0, 4.0, (d3 - (-1.0)) / 1.0);
} else if (d3 < 0.5) {
dLerp2 = lerp(4.0, 2.0, (d3 - 0.0) / 0.5);
} else if (d3 < 1.0) {
dLerp2 = lerp(2.0, 0.0, (d3 - 0.5) / 0.5);
} else {
dLerp2 = 0.0;
}
d = dLerp2;
}
}
return (d);
};
return r;
}
RolePtr role_2021_surface_dim() {
auto r=std::make_shared<Role>(); r->name="surface_dim";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 17: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 26: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dLerp3;

[[maybe_unused]] double d2 = 6.0;
[[maybe_unused]] const auto& dynamicScheme3 = s;
if (!dynamicScheme3.input.dark) {
[[maybe_unused]] double d4 = dynamicScheme3.input.contrast;
if (d4 <= -1.0) {
d2 = 87.0;
} else {
if (d4 < 0.0) {
dLerp3 = lerp(87.0, 87.0, (d4 - (-1.0)) / 1.0);
} else if (d4 < 0.5) {
dLerp3 = lerp(87.0, 80.0, (d4 - 0.0) / 0.5);
} else if (d4 < 1.0) {
dLerp3 = lerp(80.0, 75.0, (d4 - 0.5) / 0.5);
} else {
dLerp3 = 75.0;
}
d2 = dLerp3;
}
}
return (d2);
};
return r;
}
RolePtr role_2021_surface_tint() {
auto r=std::make_shared<Role>(); r->name="surface_tint";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda0 case 24: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 25: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 80.0 : 40.0);
};
return r;
}
RolePtr role_2021_surface_variant() {
auto r=std::make_shared<Role>(); r->name="surface_variant";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda0 case 22: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 23: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 30.0 : 90.0);
};
return r;
}
RolePtr role_2021_tertiary() {
auto r=std::make_shared<Role>(); r->name="tertiary";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda0 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 7: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] bool zIsMonochrome = is_mono(dynamicScheme);
[[maybe_unused]] bool z = dynamicScheme.input.dark;
if (zIsMonochrome) {
return (z ? 90.0 : 25.0);
}
return (z ? 80.0 : 40.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 3: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("tertiary_container", s.effective_spec), catalog_role("tertiary", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 8: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{3.0, 4.5, 7.0, 7.0};
};
return r;
}
RolePtr role_2021_tertiary_container() {
auto r=std::make_shared<Role>(); r->name="tertiary_container";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda3 case 21: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 6: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme2 = s;
[[maybe_unused]] bool zIsMonochrome = is_mono(dynamicScheme2);
[[maybe_unused]] bool z2 = dynamicScheme2.input.dark;
if (zIsMonochrome) {
return (z2 ? 60.0 : 49.0);
}
if (is_fidelity(dynamicScheme2)) {
return (detail::fix_disliked(dynamicScheme2.tertiary.get_hct(dynamicScheme2.source.tone)).tone);
}
return (z2 ? 30.0 : 90.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 7: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity2 = TonePolarity::nearer;

return Pair{catalog_role("tertiary_container", s.effective_spec), catalog_role("tertiary", s.effective_spec), 10.0, tonePolarity2, false, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 22: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_tertiary_fixed() {
auto r=std::make_shared<Role>(); r->name="tertiary_fixed";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda6 case 23: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 24: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 40.0 : 90.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 12: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


TonePolarity tonePolarity = TonePolarity::lighter;

return Pair{catalog_role("tertiary_fixed", s.effective_spec), catalog_role("tertiary_fixed_dim", s.effective_spec), 10.0, tonePolarity, true, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 26: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_tertiary_fixed_dim() {
auto r=std::make_shared<Role>(); r->name="tertiary_fixed_dim";r->is_background=true;
// ColorSpec2021$$ExternalSyntheticLambda13 case 8: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 9: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (is_mono(s) ? 30.0 : 80.0);
};
// ColorSpec2021$$ExternalSyntheticLambda2 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {

return highest(s);
};
// ColorSpec2021$$ExternalSyntheticLambda11 case 10: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {

TonePolarity tonePolarity = TonePolarity::lighter;

return Pair{catalog_role("tertiary_fixed", s.effective_spec), catalog_role("tertiary_fixed_dim", s.effective_spec), 10.0, tonePolarity, true, DeltaConstraint::exact};
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 10: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return ContrastCurve{1.0, 1.0, 3.0, 4.5};
};
return r;
}
RolePtr role_2021_text_primary_inverse() {
auto r=std::make_shared<Role>(); r->name="text_primary_inverse";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda9 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda9 case 2: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 10.0 : 90.0);
};
return r;
}
RolePtr role_2021_primary_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="primary_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 13: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 14: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.primary.key_color().tone);
};
return r;
}
RolePtr role_2021_secondary_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="secondary_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 15: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 16: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.secondary.key_color().tone);
};
return r;
}
RolePtr role_2021_shadow() {
auto r=std::make_shared<Role>(); r->name="shadow";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda3 case 14: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 15: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (0.0);
};
return r;
}
RolePtr role_2021_scrim() {
auto r=std::make_shared<Role>(); r->name="scrim";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 15: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (0.0);
};
return r;
}
RolePtr role_2021_tertiary_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="tertiary_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda3 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 20: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.tertiary.key_color().tone);
};
return r;
}
RolePtr role_2021_neutral_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="neutral_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 17: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.neutral.key_color().tone);
};
return r;
}
RolePtr role_2021_neutral_variant_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="neutral_variant_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 2: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.neutral_variant.key_color().tone);
};
return r;
}
RolePtr role_2021_error_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="error_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 29: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 1: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.error.key_color().tone);
};
return r;
}
RolePtr role_2021_control_highlight() {
auto r=std::make_shared<Role>(); r->name="control_highlight";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 7: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 8: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 100.0 : 0.0);
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 9: opacity
r->opacity=[]([[maybe_unused]] const PaletteSet& s)->std::optional<double> {

return (s.input.dark ? 0.2 : 0.12);
};
return r;
}
RolePtr role_2021_text_secondary_and_tertiary_inverse() {
auto r=std::make_shared<Role>(); r->name="text_secondary_and_tertiary_inverse";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 13: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 14: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 30.0 : 80.0);
};
return r;
}
RolePtr role_2021_text_primary_inverse_disable_only() {
auto r=std::make_shared<Role>(); r->name="text_primary_inverse_disable_only";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 16: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 17: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 10.0 : 90.0);
};
return r;
}
RolePtr role_2021_text_secondary_and_tertiary_inverse_disabled() {
auto r=std::make_shared<Role>(); r->name="text_secondary_and_tertiary_inverse_disabled";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 17: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 10.0 : 90.0);
};
return r;
}
RolePtr role_2021_text_hint_inverse() {
auto r=std::make_shared<Role>(); r->name="text_hint_inverse";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 7: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 10.0 : 90.0);
};
return r;
}
RolePtr role_2025_background() {
auto r=std::make_shared<Role>(*catalog_role("surface", SpecVersion::spec_2025)); r->name="background"; return r; }
RolePtr role_2025_control_activated() {
auto r=std::make_shared<Role>(*catalog_role("primary_container", SpecVersion::spec_2025)); r->name="control_activated"; return r; }
RolePtr role_2025_control_normal() {
auto r=std::make_shared<Role>(*catalog_role("on_surface_variant", SpecVersion::spec_2025)); r->name="control_normal"; return r; }
RolePtr role_2025_error() {
auto r=std::make_shared<Role>(); r->name="error";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 10: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 11: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme2 = s;
[[maybe_unused]] Platform platform4 = dynamicScheme2.input.platform;
[[maybe_unused]] const auto& tonalPalette4 = dynamicScheme2.error;
if (platform4 == platform2) {
return (dynamicScheme2.input.dark ? t_min_c(tonalPalette4, 0.0, 98.0) : t_max_c(tonalPalette4));
}
return (t_min_c(tonalPalette4, 0.0, 100.0));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 13: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 14: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return Pair{catalog_role("error_container", s.effective_spec), catalog_role("error", s.effective_spec), 5.0, TonePolarity::relative_lighter, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 12: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(4.5) : curve25(7.0);
};
return r;
}
RolePtr role_2025_error_container() {
auto r=std::make_shared<Role>(); r->name="error_container";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda0 case 16: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 17: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;
[[maybe_unused]] const auto& dynamicScheme6 = s;
if (dynamicScheme6.input.platform == platform) {
return (30.0);
}
[[maybe_unused]] bool z2 = dynamicScheme6.input.dark;
[[maybe_unused]] const auto& tonalPalette3 = dynamicScheme6.error;
return (z2 ? t_min_c(tonalPalette3, 30.0, 93.0) : t_max_c(tonalPalette3, 0.0, 90.0, 1.0));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 9: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 10: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform) {
return Pair{catalog_role("error_container", s.effective_spec), catalog_role("error_dim", s.effective_spec), 10.0, TonePolarity::darker, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 18: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme7 = s;
if (dynamicScheme7.input.platform != platform2 || dynamicScheme7.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_inverse_on_surface() {
auto r=std::make_shared<Role>(); r->name="inverse_on_surface";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 9: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 9: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {



return catalog_role("inverse_surface", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 10: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("inverse_on_surface",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_inverse_primary() {
auto r=std::make_shared<Role>(); r->name="inverse_primary";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 17: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (t_max_c(s.primary));
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 17: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("inverse_surface", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 19: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::phone;
return s.input.platform == platform ? curve25(6.0) : curve25(7.0);
};
return r;
}
RolePtr role_2025_inverse_surface() {
auto r=std::make_shared<Role>(); r->name="inverse_surface";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 20: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 21: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 98.0 : 4.0);
};
return r;
}
RolePtr role_2025_on_background() {
auto r=std::make_shared<Role>(*catalog_role("on_surface", SpecVersion::spec_2025)); r->name="on_background"; return r; }
RolePtr role_2025_on_error() {
auto r=std::make_shared<Role>(); r->name="on_error";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda14 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 7: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.input.platform == platform ? catalog_role("error", s.effective_spec) : catalog_role("error_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 7: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_error",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_error_container() {
auto r=std::make_shared<Role>(); r->name="on_error_container";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 14: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 16: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("error_container", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 16: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::phone;
return s.input.platform == platform ? curve25(4.5) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_error_container",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_primary() {
auto r=std::make_shared<Role>(); r->name="on_primary";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda2 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 9: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.input.platform == platform ? catalog_role("primary", s.effective_spec) : catalog_role("primary_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 2: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_primary",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_primary_container() {
auto r=std::make_shared<Role>(); r->name="on_primary_container";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda14 case 8: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 8: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("primary_container", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 9: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_primary_container",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_primary_fixed() {
auto r=std::make_shared<Role>(); r->name="on_primary_fixed";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 15: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 0: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("primary_fixed_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 7: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_primary_fixed",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_primary_fixed_variant() {
auto r=std::make_shared<Role>(); r->name="on_primary_fixed_variant";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda0 case 22: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 3: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("primary_fixed_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 23: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_primary_fixed_variant",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_secondary() {
auto r=std::make_shared<Role>(); r->name="on_secondary";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 13: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.input.platform == platform ? catalog_role("secondary", s.effective_spec) : catalog_role("secondary_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 4: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::phone;
return s.input.platform == platform ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_secondary",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_secondary_container() {
auto r=std::make_shared<Role>(); r->name="on_secondary_container";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda0 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 2: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("secondary_container", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 20: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_secondary_container",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_secondary_fixed() {
auto r=std::make_shared<Role>(); r->name="on_secondary_fixed";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda14 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 6: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("secondary_fixed_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 2: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_secondary_fixed",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_secondary_fixed_variant() {
auto r=std::make_shared<Role>(); r->name="on_secondary_fixed_variant";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda0 case 27: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 5: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("secondary_fixed_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 28: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_secondary_fixed_variant",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_surface() {
auto r=std::make_shared<Role>(); r->name="on_surface";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda0 case 0: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 0: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] RolePtr dynamicColorSurfaceContainerHigh;


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] Variant variant = dynamicScheme.input.variant;
[[maybe_unused]] bool z = dynamicScheme.input.dark;
[[maybe_unused]] Platform platform3 = dynamicScheme.input.platform;
if (variant == Variant::vibrant) {
return (t_max_c(dynamicScheme.neutral, 0.0, 100.0, 1.1));
}
if (platform3 != platform2) {
catalog_role("surface_container_high", s.effective_spec);
} else if (z) {
catalog_role("surface_bright", s.effective_spec);
} else {
catalog_role("surface_dim", s.effective_spec);
}
if (platform3 == platform2) {
dynamicColorSurfaceContainerHigh = z ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
} else {
dynamicColorSurfaceContainerHigh = catalog_role("surface_container_high", s.effective_spec);
}
return (resolve_tone(*dynamicColorSurfaceContainerHigh,dynamicScheme));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 25: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 17: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme8 = s;
return curve25((dynamicScheme8.input.dark && dynamicScheme8.input.platform == platform2) ? 11.0 : 9.0);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 0: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] double d3 = 1.6;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
[[maybe_unused]] Variant variant5 = dynamicScheme.input.variant;
if (variant5 == variant4) {
return (2.2);
}
if (variant5 == variant3) {
return (1.7);
}
if (variant5 == variant2) {
if (detail::is_yellow(dynamicScheme.neutral.hue())) {
d3 = dynamicScheme.input.dark ? 3.0 : 2.3;
}
return (d3);
}
}
return (1.0);
};
return r;
}
RolePtr role_2025_on_surface_variant() {
auto r=std::make_shared<Role>(); r->name="on_surface_variant";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda2 case 9: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 26: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 11: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme5 = s;
if (dynamicScheme5.input.platform == platform2) {
return dynamicScheme5.input.dark ? curve25(6.0) : curve25(4.5);
}
return curve25(7.0);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 10: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] double d3 = 1.6;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme4 = s;
if (dynamicScheme4.input.platform == platform2) {
[[maybe_unused]] Variant variant8 = dynamicScheme4.input.variant;
if (variant8 == variant4) {
return (2.2);
}
if (variant8 == variant3) {
return (1.7);
}
if (variant8 == variant2) {
if (detail::is_yellow(dynamicScheme4.neutral.hue())) {
d3 = dynamicScheme4.input.dark ? 3.0 : 2.3;
}
return (d3);
}
}
return (1.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_surface_variant",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_tertiary() {
auto r=std::make_shared<Role>(); r->name="on_tertiary";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 7: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 15: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.input.platform == platform ? catalog_role("tertiary", s.effective_spec) : catalog_role("tertiary_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 8: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::phone;
return s.input.platform == platform ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_tertiary",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_tertiary_container() {
auto r=std::make_shared<Role>(); r->name="on_tertiary_container";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda2 case 26: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 12: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("tertiary_container", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 27: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(6.0) : curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_tertiary_container",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_tertiary_fixed() {
auto r=std::make_shared<Role>(); r->name="on_tertiary_fixed";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda0 case 10: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 1: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("tertiary_fixed_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 11: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(7.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_tertiary_fixed",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_on_tertiary_fixed_variant() {
auto r=std::make_shared<Role>(); r->name="on_tertiary_fixed_variant";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda7 case 5: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 14: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("tertiary_fixed_dim", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 6: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("on_tertiary_fixed_variant",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_outline() {
auto r=std::make_shared<Role>(); r->name="outline";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda0 case 24: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 4: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 26: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(3.0) : curve25(4.5);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 25: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] double d = 1.6;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Platform platform2 = Platform::phone;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme9 = s;
if (dynamicScheme9.input.platform == platform2) {
[[maybe_unused]] Variant variant8 = dynamicScheme9.input.variant;
if (variant8 == variant4) {
return (2.2);
}
if (variant8 == variant3) {
return (1.7);
}
if (variant8 == variant2) {
if (detail::is_yellow(dynamicScheme9.neutral.hue())) {
d = dynamicScheme9.input.dark ? 3.0 : 2.3;
}
return (d);
}
}
return (1.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("outline",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_outline_variant() {
auto r=std::make_shared<Role>(); r->name="outline_variant";r->is_background=false;
// ColorSpec2025$$ExternalSyntheticLambda2 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda9 case 10: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 8: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(1.5) : curve25(3.0);
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 7: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] double d3 = 1.6;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme3 = s;
if (dynamicScheme3.input.platform == platform2) {
[[maybe_unused]] Variant variant7 = dynamicScheme3.input.variant;
if (variant7 == variant4) {
return (2.2);
}
if (variant7 == variant3) {
return (1.7);
}
if (variant7 == variant2) {
if (detail::is_yellow(dynamicScheme3.neutral.hue())) {
d3 = dynamicScheme3.input.dark ? 3.0 : 2.3;
}
return (d3);
}
}
return (1.0);
};
r->base=[](const PaletteSet& s) {auto r=catalog_role("outline_variant",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};
return r;
}
RolePtr role_2025_primary() {
auto r=std::make_shared<Role>(); r->name="primary";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double d;


[[maybe_unused]] double d2 = 98.0;

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme2 = s;
[[maybe_unused]] Variant variant6 = dynamicScheme2.input.variant;
[[maybe_unused]] const auto& tonalPalette = dynamicScheme2.primary;
[[maybe_unused]] bool z = dynamicScheme2.input.dark;
[[maybe_unused]] Platform platform3 = dynamicScheme2.input.platform;
if (variant6 == variant4) {
if (platform3 == platform2) {
return (z ? 80.0 : 40.0);
}
return (90.0);
}
if (variant6 == variant3) {
if (platform3 == platform2) {
return z ? (80.0) : (t_max_c(tonalPalette));
}
return (t_max_c(tonalPalette, 0.0, 90.0, 1.0));
}
if (variant6 != variant2) {
if (platform3 == platform2) {
return (t_max_c(tonalPalette, 0.0, is_cyan(tonalPalette.hue()) ? 88.0 : 98.0, 1.0));
}
return (t_max_c(tonalPalette));
}
if (platform3 != platform2) {
return (t_max_c(tonalPalette));
}
if (!detail::is_yellow(tonalPalette.hue())) {
if (is_cyan(tonalPalette.hue())) {
d = 88.0;
} else { d = d2; }
return (t_max_c(tonalPalette, 0.0, d, 1.0));
}
d2 = 25.0;
d = d2;
return (t_max_c(tonalPalette, 0.0, d, 1.0));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 23: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 24: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return Pair{catalog_role("primary_container", s.effective_spec), catalog_role("primary", s.effective_spec), 5.0, TonePolarity::relative_lighter, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 5: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(4.5) : curve25(7.0);
};
return r;
}
RolePtr role_2025_primary_container() {
auto r=std::make_shared<Role>(); r->name="primary_container";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 15: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 16: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double dTMaxC;

[[maybe_unused]] double dTMaxC2;

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme7 = s;
[[maybe_unused]] Platform platform5 = dynamicScheme7.input.platform;
[[maybe_unused]] bool z3 = dynamicScheme7.input.dark;
if (platform5 == platform) {
return (30.0);
}
[[maybe_unused]] Variant variant10 = dynamicScheme7.input.variant;
if (variant10 == variant4) {
return (z3 ? 30.0 : 90.0);
}
if (variant10 == variant3) {
[[maybe_unused]] const auto& tonalPalette3 = dynamicScheme7.primary;
return (z3 ? t_min_c(tonalPalette3, 35.0, 93.0) : t_max_c(tonalPalette3, 0.0, 90.0, 1.0));
}
[[maybe_unused]] const auto& tonalPalette4 = dynamicScheme7.primary;
if (variant10 == variant2) {
if (z3) {
dTMaxC2 = t_max_c(tonalPalette4, 30.0, 93.0, 1.0);
} else {
dTMaxC2 = t_max_c(tonalPalette4, 78.0, is_cyan(tonalPalette4.hue()) ? 88.0 : 90.0, 1.0);
}
return (dTMaxC2);
}
if (z3) {
dTMaxC = t_min_c(tonalPalette4, 66.0, 93.0);
} else {
dTMaxC = t_max_c(tonalPalette4, 66.0, is_cyan(tonalPalette4.hue()) ? 88.0 : 93.0, 1.0);
}
return (dTMaxC);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 29: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 0: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {




[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == Platform::watch) {
return Pair{catalog_role("primary_container", s.effective_spec), catalog_role("primary_dim", s.effective_spec), 10.0, TonePolarity::darker, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 18: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme9 = s;
if (dynamicScheme9.input.platform != platform2 || dynamicScheme9.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_primary_fixed() {
auto r=std::make_shared<Role>(); r->name="primary_fixed";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 0: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 15: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {



[[maybe_unused]] const auto& dynamicScheme = s;
auto dynamicSchemeFrom = from_scheme(dynamicScheme);
return (resolved("primary_container", dynamicSchemeFrom));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 20: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 22: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme7 = s;
if (dynamicScheme7.input.platform != platform2 || dynamicScheme7.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_primary_fixed_dim() {
auto r=std::make_shared<Role>(); r->name="primary_fixed_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 26: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 21: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {



[[maybe_unused]] const auto& dynamicScheme = s;
return (resolved("primary_fixed", dynamicScheme));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 22: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


return Pair{catalog_role("primary_fixed_dim", s.effective_spec), catalog_role("primary_fixed", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::exact};
};
return r;
}
RolePtr role_2025_secondary() {
auto r=std::make_shared<Role>(); r->name="secondary";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 12: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 13: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme6 = s;
[[maybe_unused]] Platform platform4 = dynamicScheme6.input.platform;
[[maybe_unused]] const auto& tonalPalette2 = dynamicScheme6.secondary;
[[maybe_unused]] bool z2 = dynamicScheme6.input.dark;
[[maybe_unused]] Variant variant9 = dynamicScheme6.input.variant;
if (platform4 == platform) {
return (variant9 != variant4 ? t_max_c(tonalPalette2, 0.0, 90.0, 1.0) : 90.0);
}
if (variant9 == variant4) {
return (z2 ? t_min_c(tonalPalette2, 0.0, 98.0) : t_max_c(tonalPalette2));
}
if (variant9 == variant) {
return (t_max_c(tonalPalette2, 0.0, z2 ? 90.0 : 98.0, 1.0));
}
return (z2 ? 80.0 : t_max_c(tonalPalette2));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 27: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 28: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return Pair{catalog_role("secondary_container", s.effective_spec), catalog_role("secondary", s.effective_spec), 5.0, TonePolarity::relative_lighter, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 14: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(4.5) : curve25(7.0);
};
return r;
}
RolePtr role_2025_secondary_container() {
auto r=std::make_shared<Role>(); r->name="secondary_container";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda0 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 8: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant2 = Variant::expressive;
[[maybe_unused]] const auto& dynamicScheme3 = s;
[[maybe_unused]] Platform platform3 = dynamicScheme3.input.platform;
[[maybe_unused]] bool z = dynamicScheme3.input.dark;
if (platform3 == platform) {
return (30.0);
}
[[maybe_unused]] Variant variant6 = dynamicScheme3.input.variant;
if (variant6 == variant) {
[[maybe_unused]] const auto& tonalPalette = dynamicScheme3.secondary;
return (z ? t_min_c(tonalPalette, 30.0, 40.0) : t_max_c(tonalPalette, 84.0, 90.0, 1.0));
}
if (variant6 == variant2) {
return (z ? 15.0 : t_max_c(dynamicScheme3.secondary, 90.0, 95.0, 1.0));
}
return (z ? 25.0 : 90.0);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 5: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 6: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform) {
return Pair{catalog_role("secondary_container", s.effective_spec), catalog_role("secondary_dim", s.effective_spec), 10.0, TonePolarity::darker, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 9: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme4 = s;
if (dynamicScheme4.input.platform != platform2 || dynamicScheme4.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_secondary_fixed() {
auto r=std::make_shared<Role>(); r->name="secondary_fixed";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 13: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 16: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {



[[maybe_unused]] const auto& dynamicScheme = s;
auto dynamicSchemeFrom2 = from_scheme(dynamicScheme);
return (resolved("secondary_container", dynamicSchemeFrom2));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 17: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 14: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme3 = s;
if (dynamicScheme3.input.platform != platform2 || dynamicScheme3.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_secondary_fixed_dim() {
auto r=std::make_shared<Role>(); r->name="secondary_fixed_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda0 case 2: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 1: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {



[[maybe_unused]] const auto& dynamicScheme = s;
return (resolved("secondary_fixed", dynamicScheme));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 2: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


return Pair{catalog_role("secondary_fixed_dim", s.effective_spec), catalog_role("secondary_fixed", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::exact};
};
return r;
}
RolePtr role_2025_surface() {
auto r=std::make_shared<Role>(); r->name="surface";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 18: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 19: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme6 = s;
if (dynamicScheme6.input.platform != platform2) {
return (0.0);
}
if (dynamicScheme6.input.dark) {
return (4.0);
}
if (detail::is_yellow(dynamicScheme6.neutral.hue())) {
return (99.0);
}
return dynamicScheme6.input.variant == variant4 ? (97.0) : (98.0);
};
return r;
}
RolePtr role_2025_surface_bright() {
auto r=std::make_shared<Role>(); r->name="surface_bright";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda0 case 14: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 21: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Variant variant = Variant::vibrant;
[[maybe_unused]] const auto& dynamicScheme8 = s;
if (dynamicScheme8.input.dark) {
return (18.0);
}
if (detail::is_yellow(dynamicScheme8.neutral.hue())) {
return (99.0);
}
return dynamicScheme8.input.variant == variant ? (97.0) : (98.0);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 29: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme10 = s;
if (dynamicScheme10.input.dark) {
[[maybe_unused]] Variant variant9 = dynamicScheme10.input.variant;
if (variant9 == variant4) {
return (2.5);
}
if (variant9 == variant3) {
return (1.7);
}
if (variant9 == variant2) {
return (detail::is_yellow(dynamicScheme10.neutral.hue()) ? 2.7 : 1.75);
}
if (variant9 == variant) {
return (1.36);
}
}
return (1.0);
};
return r;
}
RolePtr role_2025_surface_container() {
auto r=std::make_shared<Role>(); r->name="surface_container";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 27: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 28: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme10 = s;
if (dynamicScheme10.input.platform != platform2) {
return (20.0);
}
if (dynamicScheme10.input.dark) {
return (9.0);
}
if (detail::is_yellow(dynamicScheme10.neutral.hue())) {
return (96.0);
}
return dynamicScheme10.input.variant == variant4 ? (92.0) : (94.0);
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 29: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme11 = s;
if (dynamicScheme11.input.platform == platform2) {
[[maybe_unused]] Variant variant8 = dynamicScheme11.input.variant;
if (variant8 == variant) {
return (1.6);
}
if (variant8 == variant3) {
return (1.4);
}
if (variant8 == variant2) {
return (detail::is_yellow(dynamicScheme11.neutral.hue()) ? 1.6 : 1.3);
}
if (variant8 == variant4) {
return (1.15);
}
}
return (1.0);
};
return r;
}
RolePtr role_2025_surface_container_high() {
auto r=std::make_shared<Role>(); r->name="surface_container_high";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 23: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 24: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme8 = s;
if (dynamicScheme8.input.platform != platform2) {
return (25.0);
}
if (dynamicScheme8.input.dark) {
return (12.0);
}
if (detail::is_yellow(dynamicScheme8.neutral.hue())) {
return (94.0);
}
return dynamicScheme8.input.variant == variant4 ? (90.0) : (92.0);
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 25: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme9 = s;
if (dynamicScheme9.input.platform == platform2) {
[[maybe_unused]] Variant variant7 = dynamicScheme9.input.variant;
if (variant7 == variant) {
return (1.9);
}
if (variant7 == variant3) {
return (1.5);
}
if (variant7 == variant2) {
return (detail::is_yellow(dynamicScheme9.neutral.hue()) ? 1.95 : 1.45);
}
if (variant7 == variant4) {
return (1.22);
}
}
return (1.0);
};
return r;
}
RolePtr role_2025_surface_container_highest() {
auto r=std::make_shared<Role>(); r->name="surface_container_highest";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda7 case 22: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 23: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::expressive;

[[maybe_unused]] Variant variant4 = Variant::vibrant;
[[maybe_unused]] const auto& dynamicScheme5 = s;
if (dynamicScheme5.input.dark) {
return (15.0);
}
if (detail::is_yellow(dynamicScheme5.neutral.hue())) {
return (92.0);
}
return dynamicScheme5.input.variant == variant4 ? (88.0) : (90.0);
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 1: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] Variant variant5 = dynamicScheme.input.variant;
if (variant5 == variant4) {
return (2.2);
}
if (variant5 == variant3) {
return (1.7);
}
if (variant5 == variant2) {
return (detail::is_yellow(dynamicScheme.neutral.hue()) ? 2.3 : 1.6);
}
return variant5 == variant ? (1.29) : (1.0);
};
return r;
}
RolePtr role_2025_surface_container_low() {
auto r=std::make_shared<Role>(); r->name="surface_container_low";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda7 case 11: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 12: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::expressive;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme3 = s;
if (dynamicScheme3.input.platform != platform) {
return (15.0);
}
if (dynamicScheme3.input.dark) {
return (6.0);
}
if (detail::is_yellow(dynamicScheme3.neutral.hue())) {
return (98.0);
}
return dynamicScheme3.input.variant == variant4 ? (95.0) : (96.0);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 13: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::expressive;

[[maybe_unused]] Variant variant2 = Variant::neutral;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::vibrant;

[[maybe_unused]] Platform platform = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme4 = s;
if (dynamicScheme4.input.platform == platform) {
[[maybe_unused]] Variant variant7 = dynamicScheme4.input.variant;
if (variant7 == variant2) {
return (1.3);
}
if (variant7 == variant3) {
return (1.25);
}
if (variant7 == variant) {
return (detail::is_yellow(dynamicScheme4.neutral.hue()) ? 1.3 : 1.15);
}
if (variant7 == variant4) {
return (1.08);
}
}
return (1.0);
};
return r;
}
RolePtr role_2025_surface_container_lowest() {
auto r=std::make_shared<Role>(); r->name="surface_container_lowest";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda7 case 20: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 21: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 0.0 : 100.0);
};
return r;
}
RolePtr role_2025_surface_dim() {
auto r=std::make_shared<Role>(); r->name="surface_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 23: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 29: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Variant variant = Variant::vibrant;
[[maybe_unused]] const auto& dynamicScheme11 = s;
if (dynamicScheme11.input.dark) {
return (4.0);
}
if (detail::is_yellow(dynamicScheme11.neutral.hue())) {
return (90.0);
}
return dynamicScheme11.input.variant == variant ? (85.0) : (87.0);
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 0: chromaMultiplier
r->chroma_multiplier=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::expressive;

[[maybe_unused]] Variant variant2 = Variant::neutral;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::vibrant;
[[maybe_unused]] const auto& dynamicScheme = s;
if (!dynamicScheme.input.dark) {
[[maybe_unused]] Variant variant5 = dynamicScheme.input.variant;
if (variant5 == variant2) {
return (2.5);
}
if (variant5 == variant3) {
return (1.7);
}
if (variant5 == variant) {
return (detail::is_yellow(dynamicScheme.neutral.hue()) ? 2.7 : 1.75);
}
if (variant5 == variant4) {
return (1.36);
}
}
return (1.0);
};
return r;
}
RolePtr role_2025_surface_tint() {
auto r=std::make_shared<Role>(*catalog_role("primary", SpecVersion::spec_2025)); r->name="surface_tint"; return r; }
RolePtr role_2025_surface_variant() {
auto r=std::make_shared<Role>(*catalog_role("surface_container_highest", SpecVersion::spec_2025)); r->name="surface_variant"; return r; }
RolePtr role_2025_tertiary() {
auto r=std::make_shared<Role>(); r->name="tertiary";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double d;


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::vibrant;
[[maybe_unused]] const auto& dynamicScheme = s;
[[maybe_unused]] Platform platform3 = dynamicScheme.input.platform;
[[maybe_unused]] bool z = dynamicScheme.input.dark;
[[maybe_unused]] Variant variant5 = dynamicScheme.input.variant;
if (platform3 == platform) {
[[maybe_unused]] const auto& tonalPalette = dynamicScheme.tertiary;
return (variant5 == variant3 ? t_max_c(tonalPalette, 0.0, 90.0, 1.0) : t_max_c(tonalPalette));
}
if (variant5 != variant2 && variant5 != variant4) {
[[maybe_unused]] const auto& tonalPalette2 = dynamicScheme.tertiary;
return (z ? t_max_c(tonalPalette2, 0.0, 98.0, 1.0) : t_max_c(tonalPalette2));
}
[[maybe_unused]] const auto& tonalPalette3 = dynamicScheme.tertiary;
if (is_cyan(tonalPalette3.hue())) {
d = 88.0;
} else {
d = z ? 98 : 100;
}
return (t_max_c(tonalPalette3, 0.0, d, 1.0));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 11: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 12: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return Pair{catalog_role("tertiary_container", s.effective_spec), catalog_role("tertiary", s.effective_spec), 5.0, TonePolarity::relative_lighter, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 5: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
return s.input.platform == platform2 ? curve25(4.5) : curve25(7.0);
};
return r;
}
RolePtr role_2025_tertiary_container() {
auto r=std::make_shared<Role>(); r->name="tertiary_container";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda14 case 15: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 16: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] double d2;


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Variant variant = Variant::neutral;

[[maybe_unused]] Variant variant2 = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;
[[maybe_unused]] const auto& dynamicScheme4 = s;
[[maybe_unused]] Platform platform5 = dynamicScheme4.input.platform;
[[maybe_unused]] bool z2 = dynamicScheme4.input.dark;
[[maybe_unused]] Variant variant6 = dynamicScheme4.input.variant;
if (platform5 == platform) {
[[maybe_unused]] const auto& tonalPalette5 = dynamicScheme4.tertiary;
return (variant6 == variant3 ? t_max_c(tonalPalette5, 0.0, 90.0, 1.0) : t_max_c(tonalPalette5));
}
if (variant6 == variant) {
[[maybe_unused]] const auto& tonalPalette6 = dynamicScheme4.tertiary;
return (z2 ? t_max_c(tonalPalette6, 0.0, 93.0, 1.0) : t_max_c(tonalPalette6, 0.0, 96.0, 1.0));
}
if (variant6 == variant3) {
return (t_max_c(dynamicScheme4.tertiary, 0.0, z2 ? 93.0 : 100.0, 1.0));
}
[[maybe_unused]] const auto& tonalPalette7 = dynamicScheme4.tertiary;
if (variant6 != variant2) {
return (z2 ? t_max_c(tonalPalette7, 0.0, 93.0, 1.0) : t_max_c(tonalPalette7, 72.0, 100.0, 1.0));
}
if (is_cyan(tonalPalette7.hue())) {
d2 = 88.0;
} else {
d2 = z2 ? 93 : 100;
}
return (t_max_c(tonalPalette7, 75.0, d2, 1.0));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 18: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform2) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 19: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


[[maybe_unused]] Platform platform = Platform::watch;



[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == platform) {
return Pair{catalog_role("tertiary_container", s.effective_spec), catalog_role("tertiary_dim", s.effective_spec), 10.0, TonePolarity::darker, true, DeltaConstraint::farther};
}
return std::nullopt;
};
// ColorSpec2025$$ExternalSyntheticLambda14 case 17: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {


[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme5 = s;
if (dynamicScheme5.input.platform != platform2 || dynamicScheme5.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_tertiary_fixed() {
auto r=std::make_shared<Role>(); r->name="tertiary_fixed";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 24: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 5: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {




[[maybe_unused]] const auto& dynamicScheme = s;
auto dynamicSchemeFrom = from_scheme(dynamicScheme);
return (resolved("tertiary_container", dynamicSchemeFrom));
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 6: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {




[[maybe_unused]] const auto& dynamicScheme = s;
if (dynamicScheme.input.platform == Platform::phone) {
return dynamicScheme.input.dark ? catalog_role("surface_bright", s.effective_spec) : catalog_role("surface_dim", s.effective_spec);
}
return {};
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 25: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

[[maybe_unused]] Platform platform = Platform::watch;

[[maybe_unused]] Platform platform2 = Platform::phone;
[[maybe_unused]] const auto& dynamicScheme10 = s;
if (dynamicScheme10.input.platform != platform2 || dynamicScheme10.input.contrast <= 0.0) {
return std::nullopt;
}
return curve25(1.5);
};
return r;
}
RolePtr role_2025_tertiary_fixed_dim() {
auto r=std::make_shared<Role>(); r->name="tertiary_fixed_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 1: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {




[[maybe_unused]] const auto& dynamicScheme = s;
return (resolved("tertiary_fixed", dynamicScheme));
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 2: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {



return Pair{catalog_role("tertiary_fixed_dim", s.effective_spec), catalog_role("tertiary_fixed", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::exact};
};
return r;
}
RolePtr role_2025_text_primary_inverse() {
auto r=std::make_shared<Role>(*catalog_role("inverse_on_surface", SpecVersion::spec_2025)); r->name="text_primary_inverse"; return r; }
RolePtr role_2025_error_dim() {
auto r=std::make_shared<Role>(); r->name="error_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 20: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 21: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (t_min_c(s.error, 0.0, 100.0));
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 3: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {



return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 4: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {



return Pair{catalog_role("error_dim", s.effective_spec), catalog_role("error", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::farther};
};
// ColorSpec2025$$ExternalSyntheticLambda2 case 22: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
return r;
}
RolePtr role_2025_primary_dim() {
auto r=std::make_shared<Role>(); r->name="primary_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda0 case 12: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.primary;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 13: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme5 = s;
[[maybe_unused]] Variant variant7 = dynamicScheme5.input.variant;
if (variant7 == variant4) {
return (85.0);
}
[[maybe_unused]] const auto& tonalPalette2 = dynamicScheme5.primary;
return variant7 == variant3 ? (t_max_c(tonalPalette2, 0.0, 90.0, 1.0)) : (t_max_c(tonalPalette2));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 7: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 8: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


return Pair{catalog_role("primary_dim", s.effective_spec), catalog_role("primary", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::farther};
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 15: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
return r;
}
RolePtr role_2025_secondary_dim() {
auto r=std::make_shared<Role>(); r->name="secondary_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda0 case 3: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.secondary;
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 4: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] Variant variant = Variant::vibrant;

[[maybe_unused]] Variant variant4 = Variant::neutral;
[[maybe_unused]] const auto& dynamicScheme2 = s;
return dynamicScheme2.input.variant == variant4 ? (85.0) : (t_max_c(dynamicScheme2.secondary, 0.0, 90.0, 1.0));
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 3: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {


return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda1 case 4: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {


return Pair{catalog_role("secondary_dim", s.effective_spec), catalog_role("secondary", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::farther};
};
// ColorSpec2025$$ExternalSyntheticLambda0 case 5: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
return r;
}
RolePtr role_2025_tertiary_dim() {
auto r=std::make_shared<Role>(); r->name="tertiary_dim";r->is_background=true;
// ColorSpec2025$$ExternalSyntheticLambda2 case 28: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 1: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {


[[maybe_unused]] Variant variant = Variant::expressive;

[[maybe_unused]] Variant variant3 = Variant::tonal_spot;
[[maybe_unused]] const auto& dynamicScheme2 = s;
[[maybe_unused]] Variant variant6 = dynamicScheme2.input.variant;
[[maybe_unused]] const auto& tonalPalette = dynamicScheme2.tertiary;
return variant6 == variant3 ? (t_max_c(tonalPalette, 0.0, 90.0, 1.0)) : (t_max_c(tonalPalette));
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 7: background
r->background=[]([[maybe_unused]] const PaletteSet& s)->RolePtr {



return catalog_role("surface_container_high", s.effective_spec);
};
// ColorSpec2025$$ExternalSyntheticLambda51 case 8: toneDeltaPair
r->pair=[]([[maybe_unused]] const PaletteSet& s)->std::optional<Pair> {



return Pair{catalog_role("tertiary_dim", s.effective_spec), catalog_role("tertiary", s.effective_spec), 5.0, TonePolarity::darker, true, DeltaConstraint::farther};
};
// ColorSpec2025$$ExternalSyntheticLambda7 case 2: contrastCurve
r->curve=[]([[maybe_unused]] const PaletteSet& s)->std::optional<ContrastCurve> {

return curve25(4.5);
};
return r;
}
RolePtr role_2025_primary_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="primary_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 13: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.primary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 14: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.primary.key_color().tone);
};
return r;
}
RolePtr role_2025_secondary_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="secondary_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 15: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.secondary;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 16: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.secondary.key_color().tone);
};
return r;
}
RolePtr role_2025_shadow() {
auto r=std::make_shared<Role>(); r->name="shadow";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda3 case 14: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 15: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (0.0);
};
return r;
}
RolePtr role_2025_scrim() {
auto r=std::make_shared<Role>(); r->name="scrim";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 15: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (0.0);
};
return r;
}
RolePtr role_2025_tertiary_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="tertiary_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda3 case 19: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.tertiary;
};
// ColorSpec2021$$ExternalSyntheticLambda3 case 20: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.tertiary.key_color().tone);
};
return r;
}
RolePtr role_2025_neutral_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="neutral_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda1 case 17: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.neutral.key_color().tone);
};
return r;
}
RolePtr role_2025_neutral_variant_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="neutral_variant_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 1: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 2: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.neutral_variant.key_color().tone);
};
return r;
}
RolePtr role_2025_error_palette_key_color() {
auto r=std::make_shared<Role>(); r->name="error_palette_key_color";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 29: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.error;
};
// ColorSpec2021$$ExternalSyntheticLambda1 case 1: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.error.key_color().tone);
};
return r;
}
RolePtr role_2025_control_highlight() {
auto r=std::make_shared<Role>(); r->name="control_highlight";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 7: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 8: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 100.0 : 0.0);
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 9: opacity
r->opacity=[]([[maybe_unused]] const PaletteSet& s)->std::optional<double> {

return (s.input.dark ? 0.2 : 0.12);
};
return r;
}
RolePtr role_2025_text_secondary_and_tertiary_inverse() {
auto r=std::make_shared<Role>(); r->name="text_secondary_and_tertiary_inverse";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 13: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral_variant;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 14: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 30.0 : 80.0);
};
return r;
}
RolePtr role_2025_text_primary_inverse_disable_only() {
auto r=std::make_shared<Role>(); r->name="text_primary_inverse_disable_only";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda6 case 16: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda6 case 17: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 10.0 : 90.0);
};
return r;
}
RolePtr role_2025_text_secondary_and_tertiary_inverse_disabled() {
auto r=std::make_shared<Role>(); r->name="text_secondary_and_tertiary_inverse_disabled";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda0 case 17: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

[[maybe_unused]] const auto& dynamicScheme = s;
return dynamicScheme.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda0 case 18: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

[[maybe_unused]] const auto& dynamicScheme = s;
return (dynamicScheme.input.dark ? 10.0 : 90.0);
};
return r;
}
RolePtr role_2025_text_hint_inverse() {
auto r=std::make_shared<Role>(); r->name="text_hint_inverse";r->is_background=false;
// ColorSpec2021$$ExternalSyntheticLambda13 case 6: palette
r->palette=[]([[maybe_unused]] const PaletteSet& s)->const TonalPalette& {

return s.neutral;
};
// ColorSpec2021$$ExternalSyntheticLambda13 case 7: tone
r->base=[]([[maybe_unused]] const PaletteSet& s)->double {

return (s.input.dark ? 10.0 : 90.0);
};
return r;
}
}
RolePtr catalog_role(std::string_view n,SpecVersion v) {
if(v==SpecVersion::spec_2021) {
if(n=="background")return role_2021_background();
if(n=="control_activated")return role_2021_control_activated();
if(n=="control_normal")return role_2021_control_normal();
if(n=="error")return role_2021_error();
if(n=="error_container")return role_2021_error_container();
if(n=="inverse_on_surface")return role_2021_inverse_on_surface();
if(n=="inverse_primary")return role_2021_inverse_primary();
if(n=="inverse_surface")return role_2021_inverse_surface();
if(n=="on_background")return role_2021_on_background();
if(n=="on_error")return role_2021_on_error();
if(n=="on_error_container")return role_2021_on_error_container();
if(n=="on_primary")return role_2021_on_primary();
if(n=="on_primary_container")return role_2021_on_primary_container();
if(n=="on_primary_fixed")return role_2021_on_primary_fixed();
if(n=="on_primary_fixed_variant")return role_2021_on_primary_fixed_variant();
if(n=="on_secondary")return role_2021_on_secondary();
if(n=="on_secondary_container")return role_2021_on_secondary_container();
if(n=="on_secondary_fixed")return role_2021_on_secondary_fixed();
if(n=="on_secondary_fixed_variant")return role_2021_on_secondary_fixed_variant();
if(n=="on_surface")return role_2021_on_surface();
if(n=="on_surface_variant")return role_2021_on_surface_variant();
if(n=="on_tertiary")return role_2021_on_tertiary();
if(n=="on_tertiary_container")return role_2021_on_tertiary_container();
if(n=="on_tertiary_fixed")return role_2021_on_tertiary_fixed();
if(n=="on_tertiary_fixed_variant")return role_2021_on_tertiary_fixed_variant();
if(n=="outline")return role_2021_outline();
if(n=="outline_variant")return role_2021_outline_variant();
if(n=="primary")return role_2021_primary();
if(n=="primary_container")return role_2021_primary_container();
if(n=="primary_fixed")return role_2021_primary_fixed();
if(n=="primary_fixed_dim")return role_2021_primary_fixed_dim();
if(n=="secondary")return role_2021_secondary();
if(n=="secondary_container")return role_2021_secondary_container();
if(n=="secondary_fixed")return role_2021_secondary_fixed();
if(n=="secondary_fixed_dim")return role_2021_secondary_fixed_dim();
if(n=="surface")return role_2021_surface();
if(n=="surface_bright")return role_2021_surface_bright();
if(n=="surface_container")return role_2021_surface_container();
if(n=="surface_container_high")return role_2021_surface_container_high();
if(n=="surface_container_highest")return role_2021_surface_container_highest();
if(n=="surface_container_low")return role_2021_surface_container_low();
if(n=="surface_container_lowest")return role_2021_surface_container_lowest();
if(n=="surface_dim")return role_2021_surface_dim();
if(n=="surface_tint")return role_2021_surface_tint();
if(n=="surface_variant")return role_2021_surface_variant();
if(n=="tertiary")return role_2021_tertiary();
if(n=="tertiary_container")return role_2021_tertiary_container();
if(n=="tertiary_fixed")return role_2021_tertiary_fixed();
if(n=="tertiary_fixed_dim")return role_2021_tertiary_fixed_dim();
if(n=="text_primary_inverse")return role_2021_text_primary_inverse();
if(n=="primary_palette_key_color")return role_2021_primary_palette_key_color();
if(n=="secondary_palette_key_color")return role_2021_secondary_palette_key_color();
if(n=="shadow")return role_2021_shadow();
if(n=="scrim")return role_2021_scrim();
if(n=="tertiary_palette_key_color")return role_2021_tertiary_palette_key_color();
if(n=="neutral_palette_key_color")return role_2021_neutral_palette_key_color();
if(n=="neutral_variant_palette_key_color")return role_2021_neutral_variant_palette_key_color();
if(n=="error_palette_key_color")return role_2021_error_palette_key_color();
if(n=="control_highlight")return role_2021_control_highlight();
if(n=="text_secondary_and_tertiary_inverse")return role_2021_text_secondary_and_tertiary_inverse();
if(n=="text_primary_inverse_disable_only")return role_2021_text_primary_inverse_disable_only();
if(n=="text_secondary_and_tertiary_inverse_disabled")return role_2021_text_secondary_and_tertiary_inverse_disabled();
if(n=="text_hint_inverse")return role_2021_text_hint_inverse();
}
if(v==SpecVersion::spec_2025) {
if(n=="background")return role_2025_background();
if(n=="control_activated")return role_2025_control_activated();
if(n=="control_normal")return role_2025_control_normal();
if(n=="error")return role_2025_error();
if(n=="error_container")return role_2025_error_container();
if(n=="inverse_on_surface")return role_2025_inverse_on_surface();
if(n=="inverse_primary")return role_2025_inverse_primary();
if(n=="inverse_surface")return role_2025_inverse_surface();
if(n=="on_background")return role_2025_on_background();
if(n=="on_error")return role_2025_on_error();
if(n=="on_error_container")return role_2025_on_error_container();
if(n=="on_primary")return role_2025_on_primary();
if(n=="on_primary_container")return role_2025_on_primary_container();
if(n=="on_primary_fixed")return role_2025_on_primary_fixed();
if(n=="on_primary_fixed_variant")return role_2025_on_primary_fixed_variant();
if(n=="on_secondary")return role_2025_on_secondary();
if(n=="on_secondary_container")return role_2025_on_secondary_container();
if(n=="on_secondary_fixed")return role_2025_on_secondary_fixed();
if(n=="on_secondary_fixed_variant")return role_2025_on_secondary_fixed_variant();
if(n=="on_surface")return role_2025_on_surface();
if(n=="on_surface_variant")return role_2025_on_surface_variant();
if(n=="on_tertiary")return role_2025_on_tertiary();
if(n=="on_tertiary_container")return role_2025_on_tertiary_container();
if(n=="on_tertiary_fixed")return role_2025_on_tertiary_fixed();
if(n=="on_tertiary_fixed_variant")return role_2025_on_tertiary_fixed_variant();
if(n=="outline")return role_2025_outline();
if(n=="outline_variant")return role_2025_outline_variant();
if(n=="primary")return role_2025_primary();
if(n=="primary_container")return role_2025_primary_container();
if(n=="primary_fixed")return role_2025_primary_fixed();
if(n=="primary_fixed_dim")return role_2025_primary_fixed_dim();
if(n=="secondary")return role_2025_secondary();
if(n=="secondary_container")return role_2025_secondary_container();
if(n=="secondary_fixed")return role_2025_secondary_fixed();
if(n=="secondary_fixed_dim")return role_2025_secondary_fixed_dim();
if(n=="surface")return role_2025_surface();
if(n=="surface_bright")return role_2025_surface_bright();
if(n=="surface_container")return role_2025_surface_container();
if(n=="surface_container_high")return role_2025_surface_container_high();
if(n=="surface_container_highest")return role_2025_surface_container_highest();
if(n=="surface_container_low")return role_2025_surface_container_low();
if(n=="surface_container_lowest")return role_2025_surface_container_lowest();
if(n=="surface_dim")return role_2025_surface_dim();
if(n=="surface_tint")return role_2025_surface_tint();
if(n=="surface_variant")return role_2025_surface_variant();
if(n=="tertiary")return role_2025_tertiary();
if(n=="tertiary_container")return role_2025_tertiary_container();
if(n=="tertiary_fixed")return role_2025_tertiary_fixed();
if(n=="tertiary_fixed_dim")return role_2025_tertiary_fixed_dim();
if(n=="text_primary_inverse")return role_2025_text_primary_inverse();
if(n=="error_dim")return role_2025_error_dim();
if(n=="primary_dim")return role_2025_primary_dim();
if(n=="secondary_dim")return role_2025_secondary_dim();
if(n=="tertiary_dim")return role_2025_tertiary_dim();
if(n=="primary_palette_key_color")return role_2025_primary_palette_key_color();
if(n=="secondary_palette_key_color")return role_2025_secondary_palette_key_color();
if(n=="shadow")return role_2025_shadow();
if(n=="scrim")return role_2025_scrim();
if(n=="tertiary_palette_key_color")return role_2025_tertiary_palette_key_color();
if(n=="neutral_palette_key_color")return role_2025_neutral_palette_key_color();
if(n=="neutral_variant_palette_key_color")return role_2025_neutral_variant_palette_key_color();
if(n=="error_palette_key_color")return role_2025_error_palette_key_color();
if(n=="control_highlight")return role_2025_control_highlight();
if(n=="text_secondary_and_tertiary_inverse")return role_2025_text_secondary_and_tertiary_inverse();
if(n=="text_primary_inverse_disable_only")return role_2025_text_primary_inverse_disable_only();
if(n=="text_secondary_and_tertiary_inverse_disabled")return role_2025_text_secondary_and_tertiary_inverse_disabled();
if(n=="text_hint_inverse")return role_2025_text_hint_inverse();
}
throw engine::Unsupported("role unavailable for effective spec");}
std::vector<std::string_view> catalog_names(SpecVersion v) {
if(v==SpecVersion::spec_2021) return {"background","control_activated","control_normal","error","error_container","inverse_on_surface","inverse_primary","inverse_surface","on_background","on_error","on_error_container","on_primary","on_primary_container","on_primary_fixed","on_primary_fixed_variant","on_secondary","on_secondary_container","on_secondary_fixed","on_secondary_fixed_variant","on_surface","on_surface_variant","on_tertiary","on_tertiary_container","on_tertiary_fixed","on_tertiary_fixed_variant","outline","outline_variant","primary","primary_container","primary_fixed","primary_fixed_dim","secondary","secondary_container","secondary_fixed","secondary_fixed_dim","surface","surface_bright","surface_container","surface_container_high","surface_container_highest","surface_container_low","surface_container_lowest","surface_dim","surface_tint","surface_variant","tertiary","tertiary_container","tertiary_fixed","tertiary_fixed_dim","text_primary_inverse","primary_palette_key_color","secondary_palette_key_color","shadow","scrim","tertiary_palette_key_color","neutral_palette_key_color","neutral_variant_palette_key_color","error_palette_key_color","control_highlight","text_secondary_and_tertiary_inverse","text_primary_inverse_disable_only","text_secondary_and_tertiary_inverse_disabled","text_hint_inverse"};
if(v==SpecVersion::spec_2025) return {"background","control_activated","control_normal","error","error_container","inverse_on_surface","inverse_primary","inverse_surface","on_background","on_error","on_error_container","on_primary","on_primary_container","on_primary_fixed","on_primary_fixed_variant","on_secondary","on_secondary_container","on_secondary_fixed","on_secondary_fixed_variant","on_surface","on_surface_variant","on_tertiary","on_tertiary_container","on_tertiary_fixed","on_tertiary_fixed_variant","outline","outline_variant","primary","primary_container","primary_fixed","primary_fixed_dim","secondary","secondary_container","secondary_fixed","secondary_fixed_dim","surface","surface_bright","surface_container","surface_container_high","surface_container_highest","surface_container_low","surface_container_lowest","surface_dim","surface_tint","surface_variant","tertiary","tertiary_container","tertiary_fixed","tertiary_fixed_dim","text_primary_inverse","error_dim","primary_dim","secondary_dim","tertiary_dim","primary_palette_key_color","secondary_palette_key_color","shadow","scrim","tertiary_palette_key_color","neutral_palette_key_color","neutral_variant_palette_key_color","error_palette_key_color","control_highlight","text_secondary_and_tertiary_inverse","text_primary_inverse_disable_only","text_secondary_and_tertiary_inverse_disabled","text_hint_inverse"};
if(v==SpecVersion::spec_2026) return {"background","control_activated","control_normal","error","error_container","inverse_on_surface","inverse_primary","inverse_surface","on_background","on_error","on_error_container","on_primary","on_primary_container","on_primary_fixed","on_primary_fixed_variant","on_secondary","on_secondary_container","on_secondary_fixed","on_secondary_fixed_variant","on_surface","on_surface_variant","on_tertiary","on_tertiary_container","on_tertiary_fixed","on_tertiary_fixed_variant","outline","outline_variant","primary","primary_container","primary_fixed","primary_fixed_dim","secondary","secondary_container","secondary_fixed","secondary_fixed_dim","surface","surface_bright","surface_container","surface_container_high","surface_container_highest","surface_container_low","surface_container_lowest","surface_dim","surface_tint","surface_variant","tertiary","tertiary_container","tertiary_fixed","tertiary_fixed_dim","text_primary_inverse","error_dim","primary_dim","secondary_dim","tertiary_dim","primary_palette_key_color","secondary_palette_key_color","shadow","scrim","tertiary_palette_key_color","neutral_palette_key_color","neutral_variant_palette_key_color","error_palette_key_color","control_highlight","text_secondary_and_tertiary_inverse","text_primary_inverse_disable_only","text_secondary_and_tertiary_inverse_disabled","text_hint_inverse"};
return {};
}
}
