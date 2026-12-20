// SPDX-License-Identifier: GPL-3.0-or-later
// sRGB <-> XYZ <-> Lab <-> HCT color space conversions (C++20).
// Adapted from Google Material Color Utilities (Apache-2.0).
#include "prism_m3e/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace prism::m3e {
namespace {

constexpr double kPi = 3.14159265358979323846264338327950288;
constexpr double kXw = 95.047;
constexpr double kYw = 100.0;
constexpr double kZw = 108.883;
constexpr double kLabE = 216.0 / 24389.0;
constexpr double kLabK = 24389.0 / 27.0;

unsigned delinear_channel(double v) {
  if (!std::isfinite(v))
    throw std::domain_error("non-finite linear RGB channel from Lab");
  const double x = v / 100.0;
  const double out = x <= 0.0031308 ? x * 12.92 : 1.055 * std::pow(x, 1.0 / 2.4) - 0.055;
  if (!std::isfinite(out))
    throw std::domain_error("non-finite encoded RGB channel from Lab");
  const double rounded = std::floor(out * 255.0 + 0.5);
  return static_cast<unsigned>(std::clamp(rounded, 0.0, 255.0));
}

std::array<double, 3> xyz_from_argb(Argb c) noexcept {
  const double r = linear_channel(red(c));
  const double g = linear_channel(green(c));
  const double b = linear_channel(blue(c));
  return {
      0.41233895 * r + 0.35762064 * g + 0.18051042 * b,
      0.2126 * r + 0.7152 * g + 0.0722 * b,
      0.01932141 * r + 0.11916382 * g + 0.95034478 * b,
  };
}

struct ViewingConditions {
  double n = 0.0;
  double aw = 0.0;
  double nbb = 0.0;
  double ncb = 0.0;
  double c = 0.0;
  double nc = 0.0;
  double fl = 0.0;
  double flroot = 0.0;
  double z = 0.0;
  std::array<double, 3> rgb_d{};
};

ViewingConditions compute_default_vc() noexcept {
  const double la = (200.0 / kPi) * y_from_lstar(50.0) / 100.0;
  const double rw = 0.401288 * kXw + 0.650173 * kYw - 0.051461 * kZw;
  const double gw = -0.250268 * kXw + 1.204414 * kYw + 0.045854 * kZw;
  const double bw = -0.002079 * kXw + 0.048952 * kYw + 0.953127 * kZw;
  const double f = 1.0;
  const double c = 0.69;
  const double nc = f;
  const double d = std::clamp(f * (1.0 - std::exp((-la - 42.0) / 92.0) / 3.6), 0.0, 1.0);
  const std::array<double, 3> rgbd{
      d * 100.0 / rw + 1.0 - d,
      d * 100.0 / gw + 1.0 - d,
      d * 100.0 / bw + 1.0 - d,
  };
  const double k = 1.0 / (5.0 * la + 1.0);
  const double k4 = k * k * k * k;
  const double fl = k4 * la + 0.1 * (1.0 - k4) * (1.0 - k4) * std::cbrt(5.0 * la);
  const double n = y_from_lstar(50.0) / 100.0;
  const double z = 1.48 + std::sqrt(n);
  const double nbb = 0.725 / std::pow(n, 0.2);
  const double ncb = nbb;
  const std::array<double, 3> w{rw, gw, bw};
  std::array<double, 3> a{};
  for (std::size_t i = 0; i < 3; ++i) {
    const double factor = std::pow(fl * rgbd[i] * w[i] / 100.0, 0.42);
    a[i] = 400.0 * factor / (factor + 27.13);
  }
  const double aw = (2.0 * a[0] + a[1] + 0.05 * a[2]) * nbb;
  return {n, aw, nbb, ncb, c, nc, fl, std::pow(fl, 0.25), z, rgbd};
}

const ViewingConditions& default_vc() noexcept {
  static const ViewingConditions v = compute_default_vc();
  return v;
}

}  // namespace

double norm_degrees(double h) noexcept {
  h = std::fmod(h, 360.0);
  return h < 0.0 ? h + 360.0 : h;
}

double linear_channel(unsigned u8) noexcept {
  const double n = static_cast<double>(u8) / 255.0;
  return (n <= 0.040449936 ? n / 12.92 : std::pow((n + 0.055) / 1.055, 2.4)) * 100.0;
}

double lab_f(double t) noexcept {
  return t > kLabE ? std::cbrt(t) : (kLabK * t + 16.0) / 116.0;
}

double lab_inv_f(double ft) noexcept {
  const double cube = ft * ft * ft;
  return cube > kLabE ? cube : (116.0 * ft - 16.0) / kLabK;
}

double y_from_lstar(double tone) noexcept {
  return 100.0 * lab_inv_f((tone + 16.0) / 116.0);
}

Lab to_lab(Argb color) noexcept {
  const auto x = xyz_from_argb(color);
  const double fx = lab_f(x[0] / kXw);
  const double fy = lab_f(x[1] / kYw);
  const double fz = lab_f(x[2] / kZw);
  return {116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz)};
}

Argb from_lab(const Lab& v) {
  if (!std::isfinite(v.l) || !std::isfinite(v.a) || !std::isfinite(v.b))
    throw std::invalid_argument("Lab coordinates must be finite");
  const double fy = (v.l + 16.0) / 116.0;
  const double fx = fy + v.a / 500.0;
  const double fz = fy - v.b / 200.0;
  const double x = lab_inv_f(fx) * kXw;
  const double y = lab_inv_f(fy) * kYw;
  const double z = lab_inv_f(fz) * kZw;
  const double r = 3.2413774792388685 * x - 1.5376652402851851 * y - 0.49885366846268053 * z;
  const double g = -0.9691452513005321 * x + 1.8758853451067872 * y + 0.04156585616912061 * z;
  const double b = 0.05562093689691305 * x - 0.20395524564742123 * y + 1.0571799111220335 * z;
  return rgb(delinear_channel(r), delinear_channel(g), delinear_channel(b));
}

Hct hct_from_argb(Argb color) {
  const auto p = xyz_from_argb(color);
  const auto& v = default_vc();
  const double rc = 0.401288 * p[0] + 0.650173 * p[1] - 0.051461 * p[2];
  const double gc = -0.250268 * p[0] + 1.204414 * p[1] + 0.045854 * p[2];
  const double bc = -0.002079 * p[0] + 0.048952 * p[1] + 0.953127 * p[2];
  const double rd = v.rgb_d[0] * rc;
  const double gd = v.rgb_d[1] * gc;
  const double bd = v.rgb_d[2] * bc;
  const auto adapt = [&](double x) {
    const double a = std::pow(v.fl * std::abs(x) / 100.0, 0.42);
    return std::copysign(400.0 * a / (a + 27.13), x);
  };
  const double ra = adapt(rd);
  const double ga = adapt(gd);
  const double ba = adapt(bd);
  const double a = (11.0 * ra - 12.0 * ga + ba) / 11.0;
  const double b = (ra + ga - 2.0 * ba) / 9.0;
  const double u = (20.0 * ra + 20.0 * ga + 21.0 * ba) / 20.0;
  const double p2 = (40.0 * ra + 20.0 * ga + ba) / 20.0;
  const double hue = norm_degrees(std::atan2(b, a) * (180.0 / kPi));
  const double ac = p2 * v.nbb;
  const double j = 100.0 * std::pow(ac / v.aw, v.c * v.z);
  const double hprime = hue < 20.14 ? hue + 360.0 : hue;
  const double ehue = 0.25 * (std::cos(hprime * (kPi / 180.0) + 2.0) + 3.8);
  const double p1 = (50000.0 / 13.0) * ehue * v.nc * v.ncb;
  const double t = p1 * std::hypot(a, b) / (u + 0.305);
  const double alpha = std::pow(t, 0.9) * std::pow(1.64 - std::pow(0.29, v.n), 0.73);
  const double chroma = alpha * std::sqrt(j / 100.0);
  const double tone = 116.0 * lab_f(p[1] / 100.0) - 16.0;
  if (!(std::isfinite(hue) && std::isfinite(chroma) && std::isfinite(tone)))
    throw std::runtime_error("non-finite HCT conversion");
  return {color, hue, chroma, tone};
}

std::string to_hex_rgb(Argb color) {
  std::ostringstream s;
  s << '#' << std::uppercase << std::hex << std::setfill('0') << std::setw(6)
    << (color & 0xffffffu);
  return s.str();
}

std::string to_hex_argb(Argb color) {
  std::ostringstream s;
  s << '#' << std::uppercase << std::hex << std::setfill('0') << std::setw(8) << color;
  return s.str();
}

Argb parse_hex(std::string_view value) {
  if (!value.empty() && value.front() == '#') value.remove_prefix(1);
  if (value.size() != 6 && value.size() != 8)
    throw std::invalid_argument("expected #RRGGBB or #AARRGGBB");
  Argb n = 0;
  for (const char c : value) {
    unsigned digit = 0;
    if (c >= '0' && c <= '9') digit = static_cast<unsigned>(c - '0');
    else if (c >= 'a' && c <= 'f') digit = static_cast<unsigned>(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned>(c - 'A' + 10);
    else throw std::invalid_argument("non-hex character in color");
    n = (n << 4u) | digit;
  }
  return value.size() == 6 ? (0xff000000u | n) : n;
}

}  // namespace prism::m3e
