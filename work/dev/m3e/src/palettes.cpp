// SPDX-License-Identifier: GPL-3.0-or-later
// Material 3 Expressive (SPEC_2025: Neutral, TonalSpot, Expressive, Vibrant)
// and CMF 2026 (SPEC_2026) palette targets, HCT solver, and TonalPalette.
// Adapted from Google Material Color Utilities (Apache-2.0) main @ e7dd2e6b54aa
// (including 1a34bd2d696a yellow tone 99).
#include "prism_m3e/engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <stdexcept>

namespace prism::m3e {
namespace {

using Vec = std::array<double, 3>;
using Matrix = std::array<Vec, 3>;

constexpr double kPi = 3.14159265358979323846264338327950288;

constexpr Matrix kScaledDiscountFromLinRgb{{
    {0.001200833568784504, 0.002389694492170889, 0.0002795742885861124},
    {0.0005891086651375999, 0.0029785502573438758, 0.0003270666104008398},
    {0.00010146692491640572, 0.0005364214359186694, 0.0032979401770712076},
}};

constexpr Matrix kLinRgbFromScaledDiscount{{
    {1373.2198709594231, -1100.4251190754821, -7.278681089101213},
    {-271.815969077903, 559.6580465940733, -32.46047482791194},
    {1.9622899599665666, -57.173814538844006, 308.7233197812385},
}};

constexpr Vec kYCoeff{{0.2126, 0.7152, 0.0722}};

struct SolverVc {
  double n = 0.0, aw = 0.0, nbb = 0.0, ncb = 0.0, c = 0.0, nc = 0.0, z = 0.0;
};

SolverVc compute_solver_vc() noexcept {
  constexpr std::array<double, 3> white{95.047, 100.0, 108.883};
  constexpr double m[3][3] = {
      {0.401288, 0.650173, -0.051461},
      {-0.250268, 1.204414, 0.045854},
      {-0.002079, 0.048952, 0.953127},
  };
  double rw[3] = {};
  for (int i = 0; i < 3; ++i)
    rw[i] = white[0] * m[i][0] + white[1] * m[i][1] + white[2] * m[i][2];
  const double y50 = y_from_lstar(50.0);
  const double adapting = (200.0 / kPi) * y50 / 100.0;
  const double f = 1.0;
  const double c = 0.69;
  const double d = std::clamp(f * (1.0 - std::exp((-adapting - 42.0) / 92.0) / 3.6), 0.0, 1.0);
  double rgbd[3] = {};
  for (int i = 0; i < 3; ++i) rgbd[i] = d * (100.0 / rw[i]) + 1.0 - d;
  const double k = 1.0 / (5.0 * adapting + 1.0);
  const double k4 = k * k * k * k;
  const double k4f = 1.0 - k4;
  const double fl = k4 * adapting + 0.1 * k4f * k4f * std::cbrt(5.0 * adapting);
  const double n = y50 / 100.0;
  const double z = 1.48 + std::sqrt(n);
  const double nbb = 0.725 / std::pow(n, 0.2);
  const double ncb = nbb;
  double ar[3] = {};
  for (int i = 0; i < 3; ++i) {
    const double fac = std::pow(fl * rgbd[i] * rw[i] / 100.0, 0.42);
    ar[i] = 400.0 * fac / (fac + 27.13);
  }
  const double aw = (2.0 * ar[0] + ar[1] + 0.05 * ar[2]) * nbb;
  return {n, aw, nbb, ncb, c, f, z};
}

const SolverVc& solver_vc() noexcept {
  static const SolverVc vc = compute_solver_vc();
  return vc;
}

Vec mat_mul(const Vec& v, const Matrix& m) noexcept {
  Vec o{};
  for (std::size_t j = 0; j < 3; ++j)
    o[j] = v[0] * m[j][0] + v[1] * m[j][1] + v[2] * m[j][2];
  return o;
}

double true_delinearize(double v) noexcept {
  const double n = v / 100.0;
  return 255.0 * (n <= 0.0031308 ? n * 12.92 : 1.055 * std::pow(n, 1.0 / 2.4) - 0.055);
}

unsigned delinearize(double v) noexcept {
  const int rounded = static_cast<int>(std::floor(true_delinearize(v) + 0.5));
  return static_cast<unsigned>(std::clamp(rounded, 0, 255));
}

Argb argb_from_linrgb(const Vec& lin) noexcept {
  return rgb(delinearize(lin[0]), delinearize(lin[1]), delinearize(lin[2]));
}

Argb argb_from_lstar(double tone) noexcept {
  const unsigned x = delinearize(y_from_lstar(tone));
  return rgb(x, x, x);
}

double signed_power_adapt(double v) noexcept {
  const double a = std::pow(std::abs(v), 0.42);
  return std::copysign(400.0 * a / (a + 27.13), v);
}

double hue_of(const Vec& lin) noexcept {
  const auto s = mat_mul(lin, kScaledDiscountFromLinRgb);
  const double r = signed_power_adapt(s[0]);
  const double g = signed_power_adapt(s[1]);
  const double b = signed_power_adapt(s[2]);
  const double a = (11.0 * r - 12.0 * g + b) / 11.0;
  const double y = (r + g - 2.0 * b) / 9.0;
  return std::atan2(y, a);
}

double sanitize_radians(double angle) noexcept {
  const double v = std::fmod(angle + 8.0 * kPi, 2.0 * kPi);
  return v < 0.0 ? v + 2.0 * kPi : v;
}

bool cyclic(double a, double b, double c) noexcept {
  return sanitize_radians(b - a) < sanitize_radians(c - a);
}

bool bounded(double v) noexcept { return 0.0 <= v && v <= 100.0; }

std::optional<Vec> nth_vertex(double y, int n) noexcept {
  const double ca = n % 4 <= 1 ? 0.0 : 100.0;
  const double cb = n % 2 == 0 ? 0.0 : 100.0;
  if (n < 4) {
    const double r = (y - ca * kYCoeff[1] - cb * kYCoeff[2]) / kYCoeff[0];
    if (bounded(r)) return Vec{r, ca, cb};
  } else if (n < 8) {
    const double g = (y - cb * kYCoeff[0] - ca * kYCoeff[2]) / kYCoeff[1];
    if (bounded(g)) return Vec{cb, g, ca};
  } else {
    const double b = (y - ca * kYCoeff[0] - cb * kYCoeff[1]) / kYCoeff[2];
    if (bounded(b)) return Vec{ca, cb, b};
  }
  return std::nullopt;
}

std::array<Vec, 2> bisect_segment(double y, double target) {
  Vec left{}, right{};
  double lh = 0.0, rh = 0.0;
  bool initialized = false, uncut = true;
  for (int n = 0; n < 12; ++n) {
    const auto pt = nth_vertex(y, n);
    if (!pt) continue;
    const double h = hue_of(*pt);
    if (!initialized) {
      left = right = *pt;
      lh = rh = h;
      initialized = true;
    } else if (uncut || cyclic(lh, h, rh)) {
      uncut = false;
      if (cyclic(lh, target, h)) {
        right = *pt;
        rh = h;
      } else {
        left = *pt;
        lh = h;
      }
    }
  }
  if (!initialized) throw std::runtime_error("invalid luminance slice");
  return {left, right};
}

const std::array<double, 255>& critical_planes() noexcept {
  static const auto result = [] {
    std::array<double, 255> v{};
    for (std::size_t i = 0; i < 255; ++i) {
      const double n = (static_cast<double>(i) + 0.5) / 255.0;
      v[i] = 100.0 * (n <= 0.040449936 ? n / 12.92 : std::pow((n + 0.055) / 1.055, 2.4));
    }
    return v;
  }();
  return result;
}

Vec set_coordinate(const Vec& a, double coordinate, const Vec& b, std::size_t axis) noexcept {
  const double t = (coordinate - a[axis]) / (b[axis] - a[axis]);
  return {a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), a[2] + t * (b[2] - a[2])};
}

Vec bisect_limit(double y, double target) {
  auto segment = bisect_segment(y, target);
  Vec left = segment[0];
  Vec right = segment[1];
  double lh = hue_of(left);
  for (std::size_t axis = 0; axis < 3; ++axis) {
    if (left[axis] == right[axis]) continue;
    int lp = left[axis] < right[axis]
                 ? static_cast<int>(std::floor(true_delinearize(left[axis]) - 0.5))
                 : static_cast<int>(std::ceil(true_delinearize(left[axis]) - 0.5));
    int rp = left[axis] < right[axis]
                 ? static_cast<int>(std::ceil(true_delinearize(right[axis]) - 0.5))
                 : static_cast<int>(std::floor(true_delinearize(right[axis]) - 0.5));
    for (int iter = 0; iter < 8 && std::abs(rp - lp) > 1; ++iter) {
      const int mp = static_cast<int>(std::floor((lp + rp) / 2.0));
      if (mp < 0 || mp >= 255) throw std::runtime_error("critical plane index out of bounds");
      const auto mid = set_coordinate(left, critical_planes()[static_cast<std::size_t>(mp)],
                                      right, axis);
      if (cyclic(lh, target, hue_of(mid))) {
        right = mid;
        rp = mp;
      } else {
        left = mid;
        lh = hue_of(mid);
        lp = mp;
      }
    }
  }
  return {(left[0] + right[0]) / 2.0, (left[1] + right[1]) / 2.0, (left[2] + right[2]) / 2.0};
}

double inv_adapt(double adapted) noexcept {
  const double a = std::abs(adapted);
  return std::copysign(std::pow(std::max(0.0, 27.13 * a / (400.0 - a)), 1.0 / 0.42), adapted);
}

Argb find_result_by_j(double hue, double chroma, double y) noexcept {
  double j = std::sqrt(y) * 11.0;
  const auto& vc = solver_vc();
  const double t_inner = 1.0 / std::pow(1.64 - std::pow(0.29, vc.n), 0.73);
  const double eh = 0.25 * (std::cos(hue + 2.0) + 3.8);
  const double p1 = eh * (50000.0 / 13.0) * vc.nc * vc.ncb;
  const double hs = std::sin(hue);
  const double hc = std::cos(hue);
  for (int iter = 0; iter < 5; ++iter) {
    const double jn = j / 100.0;
    const double alpha = (chroma == 0.0 || j == 0.0) ? 0.0 : chroma / std::sqrt(jn);
    const double t = std::pow(alpha * t_inner, 1.0 / 0.9);
    const double ac = vc.aw * std::pow(jn, 1.0 / vc.c / vc.z);
    const double p2 = ac / vc.nbb;
    const double gamma = 23.0 * (p2 + 0.305) * t / (23.0 * p1 + 11.0 * t * hc + 108.0 * t * hs);
    const double a = gamma * hc;
    const double b = gamma * hs;
    const double ra = (460.0 * p2 + 451.0 * a + 288.0 * b) / 1403.0;
    const double ga = (460.0 * p2 - 891.0 * a - 261.0 * b) / 1403.0;
    const double ba = (460.0 * p2 - 220.0 * a - 6300.0 * b) / 1403.0;
    const auto lin = mat_mul({inv_adapt(ra), inv_adapt(ga), inv_adapt(ba)},
                             kLinRgbFromScaledDiscount);
    if (lin[0] < 0.0 || lin[1] < 0.0 || lin[2] < 0.0) return 0;
    const double fnj = kYCoeff[0] * lin[0] + kYCoeff[1] * lin[1] + kYCoeff[2] * lin[2];
    if (fnj <= 0.0 || !std::isfinite(fnj)) return 0;
    if (iter == 4 || std::abs(fnj - y) < 0.002) {
      if (lin[0] > 100.01 || lin[1] > 100.01 || lin[2] > 100.01) return 0;
      return argb_from_linrgb(lin);
    }
    j -= (fnj - y) * j / (2.0 * fnj);
  }
  return 0;
}

template <std::size_t N>
double piecewise(double hue,
                 const std::array<double, N>& xs,
                 const std::array<double, N - 1>& ys) noexcept {
  for (std::size_t i = 0; i < N - 1; ++i) {
    if (hue >= xs[i] && hue < xs[i + 1]) return norm_degrees(ys[i]);
  }
  return hue;
}

template <std::size_t N>
double rotated(double hue,
               const std::array<double, N>& xs,
               const std::array<double, N - 1>& rotations) noexcept {
  return norm_degrees(hue + piecewise(hue, xs, rotations));
}

constexpr bool is_watch_blue(double hue) noexcept { return hue >= 250.0 && hue <= 270.0; }

double expressive_neutral_hue(double hue, Platform platform) noexcept {
  if (platform == Platform::Watch) {
    constexpr std::array<double, 9> xs{0, 21, 51, 121, 151, 191, 271, 321, 360};
    constexpr std::array<double, 8> rs{0, 0, 0, 0, 0, 0, 10, 0};
    return rotated(hue, xs, rs);
  }
  constexpr std::array<double, 7> xs{0, 71, 124, 253, 278, 300, 360};
  constexpr std::array<double, 6> rs{10, 0, 10, 0, 10, 0};
  return rotated(hue, xs, rs);
}

double expressive_neutral_chroma(double hue, bool dark, Platform platform) noexcept {
  const double nh = expressive_neutral_hue(hue, platform);
  if (platform == Platform::Phone) {
    if (dark) return is_yellow(nh) ? 6.0 : 14.0;
    return 18.0;
  }
  return 12.0;
}

double vibrant_neutral_hue(double hue, Platform platform) noexcept {
  if (platform == Platform::Watch) {
    constexpr std::array<double, 9> xs{0, 41, 61, 101, 131, 181, 251, 301, 360};
    constexpr std::array<double, 8> rs{-14, 0, 355, 357, 0, 3, 10, 331};
    return rotated(hue, xs, rs);
  }
  constexpr std::array<double, 6> xs{0, 38, 105, 140, 333, 360};
  constexpr std::array<double, 5> rs{-14, 10, -14, 10, -14};
  return rotated(hue, xs, rs);
}

double vibrant_neutral_chroma(double hue, Platform platform) noexcept {
  if (platform == Platform::Phone) return 28.0;
  return is_watch_blue(hue) ? 28.0 : 20.0;
}

}  // namespace

SpecVersion effective_spec(Variant variant, SpecVersion requested) {
  if (variant == Variant::Cmf) {
    if (requested != SpecVersion::Spec2026)
      throw std::invalid_argument("CMF requires SPEC_2026");
    return SpecVersion::Spec2026;
  }
  // Neutral, TonalSpot, Expressive, Vibrant fall back SPEC_2026 -> SPEC_2025
  // per DynamicScheme.maybeFallbackSpecVersion.
  return SpecVersion::Spec2025;
}

double cmf_error_hue(double p, double t) noexcept {
  if (p <= 8.0) return t <= 24.0 ? 28.0 : t <= 32.0 ? 16.0 : 20.0;
  if (p <= 16.0) return t <= 24.0 ? 32.0 : t <= 32.0 ? 20.0 : 24.0;
  if (p <= 20.0) return t <= 28.0 ? 32.0 : t <= 32.0 ? 24.0 : 28.0;
  if (p <= 28.0) return t <= 24.0 ? 32.0 : 16.0;
  if (p <= 32.0) return t <= 20.0 ? 24.0 : t <= 28.0 ? 16.0 : 20.0;
  if (p <= 40.0) return (t > 20.0 && t <= 28.0) ? 16.0 : 24.0;
  if (p <= 152.0) return (t > 24.0 && t <= 36.0) ? 20.0 : 32.0;
  if (p <= 272.0) return (t > 20.0 && t <= 28.0) ? 16.0 : 24.0;
  return (t > 12.0 && t <= 28.0) ? 32.0 : 16.0;
}

PaletteTargets cmf_palettes(const Hct& first, const std::optional<Hct>& second) noexcept {
  const bool unique = second && first.argb != second->argb;
  const double third_h = unique ? second->hue : first.hue;
  const double third_c = unique ? second->chroma : first.chroma * 0.75;
  return {{
      {"primary", first.hue, first.chroma},
      {"secondary", first.hue, first.chroma * 0.5},
      {"tertiary", third_h, third_c},
      {"neutral", first.hue, first.chroma * 0.2},
      {"neutral_variant", first.hue, first.chroma * 0.2},
      {"error", cmf_error_hue(first.hue, third_h), std::max(50.0, first.chroma)},
  }};
}

PaletteTargets spec2025_palettes(Variant variant, const Hct& seed, bool dark, Platform platform) {
  if (variant == Variant::Cmf)
    throw std::invalid_argument("CMF uses SPEC_2026 palettes, not SPEC_2025");

  const double hue = seed.hue;
  const bool phone = platform == Platform::Phone;
  constexpr std::array<double, 9> error_stops{0, 3, 13, 23, 33, 43, 153, 273, 360};
  constexpr std::array<double, 8> errors{12, 22, 32, 12, 22, 32, 22, 12};
  const double err_h = piecewise(hue, error_stops, errors);

  switch (variant) {
    case Variant::Neutral: {
      const double p_c = phone ? (is_blue(hue) ? 12.0 : 8.0) : (is_watch_blue(hue) ? 16.0 : 12.0);
      const double s_c = phone ? (is_blue(hue) ? 6.0 : 4.0) : (is_watch_blue(hue) ? 10.0 : 6.0);
      double t_h = 0.0;
      if (phone) {
        constexpr std::array<double, 8> xs{0, 38, 105, 161, 204, 278, 333, 360};
        constexpr std::array<double, 7> rs{-32, 26, 10, -39, 24, -15, -32};
        t_h = rotated(hue, xs, rs);
      } else {
        constexpr std::array<double, 9> xs{0, 41, 61, 101, 131, 181, 250, 270, 360};
        constexpr std::array<double, 8> rs{25, 25, 26, 25, -39, 25, 28, 25};
        t_h = rotated(hue, xs, rs);
      }
      const double n_c = phone ? 1.4 : 6.0;
      const double nv_c = phone ? n_c * 2.2 : n_c;
      return {{
          {"primary", hue, p_c},
          {"secondary", hue, s_c},
          {"tertiary", t_h, phone ? 20.0 : 36.0},
          {"neutral", hue, n_c},
          {"neutral_variant", hue, nv_c},
          {"error", err_h, phone ? 50.0 : 40.0},
      }};
    }
    case Variant::TonalSpot: {
      double t_h = 0.0;
      if (phone) {
        constexpr std::array<double, 6> xs{0, 20, 71, 161, 333, 360};
        constexpr std::array<double, 5> rs{-40, 48, -32, 40, -32};
        t_h = rotated(hue, xs, rs);
      } else {
        constexpr std::array<double, 6> xs{0, 40, 101, 210, 301, 360};
        constexpr std::array<double, 5> rs{-32, 32, -32, 32, -32};
        t_h = rotated(hue, xs, rs);
      }
      const double n_c = phone ? 5.0 : 10.0;
      const double nv_c = phone ? n_c * 1.7 : n_c;
      return {{
          {"primary", hue, (phone && dark) ? 26.0 : 32.0},
          {"secondary", hue, 16.0},
          {"tertiary", t_h, phone ? 28.0 : 32.0},
          {"neutral", hue, n_c},
          {"neutral_variant", hue, nv_c},
          {"error", err_h, phone ? 60.0 : 48.0},
      }};
    }
    case Variant::Expressive: {
      double s_h = 0.0, t_h = 0.0;
      if (phone) {
        constexpr std::array<double, 9> xs{0, 105, 140, 204, 253, 278, 300, 333, 360};
        constexpr std::array<double, 8> sr{-160, 155, -100, 96, -96, -156, -165, -160};
        constexpr std::array<double, 8> tr{-165, 160, -105, 101, -101, -160, -170, -165};
        s_h = rotated(hue, xs, sr);
        t_h = rotated(hue, xs, tr);
      } else {
        constexpr std::array<double, 9> xs{0, 21, 51, 121, 151, 191, 271, 321, 360};
        constexpr std::array<double, 8> sr{204, 175, 155, 150, 204, 260, 204, 204};
        constexpr std::array<double, 8> tr{200, 200, 160, 169, 200, 220, 200, 200};
        s_h = rotated(hue, xs, sr);
        t_h = rotated(hue, xs, tr);
      }
      const double n_h = expressive_neutral_hue(hue, platform);
      const double n_c = expressive_neutral_chroma(hue, dark, platform);
      const double nv_c = phone ? n_c * (is_yellow(n_h) ? 1.6 : 2.3) : n_c;
      return {{
          {"primary", hue, phone ? (dark ? 36.0 : 48.0) : 40.0},
          {"secondary", s_h, phone ? (dark ? 16.0 : 24.0) : 24.0},
          {"tertiary", t_h, 48.0},
          {"neutral", n_h, n_c},
          {"neutral_variant", n_h, nv_c},
          {"error", err_h, phone ? 64.0 : 48.0},
      }};
    }
    case Variant::Vibrant: {
      double s_h = 0.0, t_h = 0.0;
      if (phone) {
        constexpr std::array<double, 6> sxs{0, 38, 105, 140, 333, 360};
        constexpr std::array<double, 5> srs{-14, 10, -14, 10, -14};
        constexpr std::array<double, 9> txs{0, 38, 71, 105, 140, 161, 253, 333, 360};
        constexpr std::array<double, 8> trs{-72, 35, 24, -24, 62, 50, 62, -72};
        s_h = rotated(hue, sxs, srs);
        t_h = rotated(hue, txs, trs);
      } else {
        constexpr std::array<double, 9> xs{0, 41, 61, 101, 131, 181, 251, 301, 360};
        constexpr std::array<double, 8> srs{-14, 0, 355, 357, 0, 3, 10, 331};
        constexpr std::array<double, 8> trs{-72, 55, 45, 50, 55, 50, 62, 303};
        s_h = rotated(hue, xs, srs);
        t_h = rotated(hue, xs, trs);
      }
      const double n_h = vibrant_neutral_hue(hue, platform);
      const double n_c = vibrant_neutral_chroma(hue, platform);
      const double nv_c = phone ? n_c * 1.29 : n_c;
      return {{
          {"primary", hue, phone ? 74.0 : 48.0},
          {"secondary", s_h, phone ? 56.0 : 36.0},
          {"tertiary", t_h, phone ? 56.0 : 48.0},
          {"neutral", n_h, n_c},
          {"neutral_variant", n_h, nv_c},
          {"error", err_h, phone ? 80.0 : 48.0},
      }};
    }
    case Variant::Cmf:
      break;
  }
  throw std::invalid_argument("unsupported SPEC_2025 variant");
}

PaletteTargets expressive_palettes(const Hct& seed, bool dark, Platform platform) noexcept {
  return spec2025_palettes(Variant::Expressive, seed, dark, platform);
}

PaletteTargets palettes_for(Variant variant,
                            const Hct& first,
                            const std::optional<Hct>& second,
                            bool dark,
                            Platform platform) {
  if (variant == Variant::Cmf) return cmf_palettes(first, second);
  return spec2025_palettes(variant, first, dark, platform);
}

Argb harmonize(Argb design_color, Argb source_color) {
  const Hct from = hct_from_argb(design_color);
  const Hct to = hct_from_argb(source_color);
  const double diff = 180.0 - std::abs(std::abs(from.hue - to.hue) - 180.0);
  const double rotation = std::min(diff * 0.5, 15.0);
  const double direction = norm_degrees(to.hue - from.hue) <= 180.0 ? 1.0 : -1.0;
  const double output_hue = norm_degrees(from.hue + rotation * direction);
  return solve_to_argb(output_hue, from.chroma, from.tone);
}

FunctionalTargets functional_palettes(Variant variant,
                                      const Hct& first,
                                      const std::optional<Hct>& second,
                                      bool dark,
                                      Platform platform) {
  const PaletteTargets main = palettes_for(variant, first, second, dark, platform);
  const PaletteSpec& err = main[5];  // Seed-derived error vector p_R = (H_err, C_err)
  // Exact triadic vector law in the 2D HCT chromatic plane (zero arbitrary colors/angles):
  //   p_G = R(+120 deg) * p_R   => (H_err + 120, C_err)
  //   p_Y = p_R + p_G           => (H_err +  60, C_err), with ||p_R + p_G|| == C_err
  const PaletteSpec pos{"positive", norm_degrees(err.hue + 120.0), err.chroma};
  const PaletteSpec warn{"warning", norm_degrees(err.hue + 60.0), err.chroma};
  return {{pos, warn, err}};
}

Argb solve_to_argb(double hue, double chroma, double tone) {
  if (!std::isfinite(hue) || !std::isfinite(chroma) || !std::isfinite(tone))
    throw std::invalid_argument("HCT must be finite");
  if (chroma < 0.0)
    throw std::invalid_argument("negative chroma is invalid");
  if (chroma < 0.0001 || tone < 0.0001 || tone > 99.9999)
    return argb_from_lstar(tone);
  const double radians = norm_degrees(hue) * (kPi / 180.0);
  const double y = y_from_lstar(tone);
  if (const Argb exact = find_result_by_j(radians, chroma, y); exact != 0)
    return exact;
  return argb_from_linrgb(bisect_limit(y, radians));
}

TonalPalette::TonalPalette(double hue, double chroma) : hue_(hue), chroma_(chroma) {
  key_ = compute_key_color();
}

double TonalPalette::max_chroma_at(int t, std::map<int, double>& cache) const {
  if (const auto it = cache.find(t); it != cache.end()) return it->second;
  const double result = hct_from_argb(solve_to_argb(hue_, 200.0, static_cast<double>(t))).chroma;
  cache[t] = result;
  return result;
}

Hct TonalPalette::compute_key_color() const {
  int lo = 0;
  int hi = 100;
  std::map<int, double> cache;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    const bool ascending = max_chroma_at(mid, cache) < max_chroma_at(mid + 1, cache);
    const bool sufficient = max_chroma_at(mid, cache) >= chroma_ - 0.01;
    if (sufficient) {
      if (std::abs(lo - 50) < std::abs(hi - 50)) {
        hi = mid;
      } else {
        if (lo == mid)
          return hct_from_argb(solve_to_argb(hue_, chroma_, static_cast<double>(lo)));
        lo = mid;
      }
    } else {
      if (ascending) lo = mid + 1;
      else hi = mid;
    }
  }
  return hct_from_argb(solve_to_argb(hue_, chroma_, static_cast<double>(lo)));
}

Argb TonalPalette::tone(int t) {
  if (t < 0 || t > 100) throw std::invalid_argument("tone must be in [0, 100]");
  if (const auto it = cache_.find(t); it != cache_.end()) return it->second;
  Argb argb = 0;
  if (t == 99 && is_yellow(hue_)) {
    const Argb a = tone(98);
    const Argb b = tone(100);
    const unsigned r = (red(a) + red(b) + 1u) / 2u;
    const unsigned g = (green(a) + green(b) + 1u) / 2u;
    const unsigned bl = (blue(a) + blue(b) + 1u) / 2u;
    argb = rgb(r, g, bl);
  } else {
    argb = solve_to_argb(hue_, chroma_, static_cast<double>(t));
  }
  return cache_[t] = argb;
}

Hct TonalPalette::get_hct(double t) {
  // Commit 1a34bd2d696a: yellow hues at exact tone 99 use tone(99) average.
  if (t == 99.0 && is_yellow(hue_))
    return hct_from_argb(tone(99));
  return hct_from_argb(solve_to_argb(hue_, chroma_, t));
}

}  // namespace prism::m3e
