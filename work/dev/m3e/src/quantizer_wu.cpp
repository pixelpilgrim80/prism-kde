// SPDX-License-Identifier: GPL-3.0-or-later
// Wu color quantizer (P06): 5-bit RGB histogram with int64_t moments.
// Adapted from Google Material Color Utilities cpp/quantize/wu.cc (Apache-2.0).
#include "prism_m3e/seed.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace prism::m3e::wu {
namespace {

using Integer = std::int64_t;
constexpr int kBins = 33;
constexpr std::size_t kSize = static_cast<std::size_t>(kBins) * kBins * kBins;
constexpr unsigned kMaxColors = 256;

struct Box {
  int r0 = 0, r1 = 0, g0 = 0, g1 = 0, b0 = 0, b1 = 0;
  int volume = 0;
};

enum class Axis { Red, Green, Blue };

constexpr std::size_t idx(int r, int g, int b) noexcept {
  return static_cast<std::size_t>((r * kBins + g) * kBins + b);
}

struct Histogram {
  std::vector<Integer> weight = std::vector<Integer>(kSize, 0);
  std::vector<Integer> mr = std::vector<Integer>(kSize, 0);
  std::vector<Integer> mg = std::vector<Integer>(kSize, 0);
  std::vector<Integer> mb = std::vector<Integer>(kSize, 0);
  std::vector<double> m2 = std::vector<double>(kSize, 0.0);

  void add(Argb pixel) noexcept {
    const int r = static_cast<int>(red(pixel));
    const int g = static_cast<int>(green(pixel));
    const int b = static_cast<int>(blue(pixel));
    const std::size_t i = idx((r >> 3) + 1, (g >> 3) + 1, (b >> 3) + 1);
    ++weight[i];
    mr[i] += r;
    mg[i] += g;
    mb[i] += b;
    m2[i] += static_cast<double>(r * r + g * g + b * b);
  }

  void compute_moments() noexcept {
    for (int r = 1; r < kBins; ++r) {
      std::array<Integer, static_cast<std::size_t>(kBins)> aw{}, ar{}, ag{}, ab{};
      std::array<double, static_cast<std::size_t>(kBins)> a2{};
      for (int g = 1; g < kBins; ++g) {
        Integer lw = 0, lr = 0, lg = 0, lb = 0;
        double l2 = 0.0;
        for (int b = 1; b < kBins; ++b) {
          const auto bu = static_cast<std::size_t>(b);
          const std::size_t i = idx(r, g, b);
          lw += weight[i];
          lr += mr[i];
          lg += mg[i];
          lb += mb[i];
          l2 += m2[i];
          aw[bu] += lw;
          ar[bu] += lr;
          ag[bu] += lg;
          ab[bu] += lb;
          a2[bu] += l2;
          const std::size_t prev = idx(r - 1, g, b);
          weight[i] = weight[prev] + aw[bu];
          mr[i] = mr[prev] + ar[bu];
          mg[i] = mg[prev] + ag[bu];
          mb[i] = mb[prev] + ab[bu];
          m2[i] = m2[prev] + a2[bu];
        }
      }
    }
  }
};

template <typename T>
T volume(const Box& c, const std::vector<T>& v) noexcept {
  return v[idx(c.r1, c.g1, c.b1)] - v[idx(c.r1, c.g1, c.b0)]
       - v[idx(c.r1, c.g0, c.b1)] + v[idx(c.r1, c.g0, c.b0)]
       - v[idx(c.r0, c.g1, c.b1)] + v[idx(c.r0, c.g1, c.b0)]
       + v[idx(c.r0, c.g0, c.b1)] - v[idx(c.r0, c.g0, c.b0)];
}

struct Choice {
  double score = 0.0;
  int cut = -1;
};

Choice maximize(const Box& c, Axis axis, const Histogram& h) noexcept {
  Choice best;
  const Integer wr = volume(c, h.mr);
  const Integer wg = volume(c, h.mg);
  const Integer wb = volume(c, h.mb);
  const Integer ww = volume(c, h.weight);
  const int first = axis == Axis::Red ? c.r0 : axis == Axis::Green ? c.g0 : c.b0;
  const int last = axis == Axis::Red ? c.r1 : axis == Axis::Green ? c.g1 : c.b1;
  for (int p = first + 1; p < last; ++p) {
    Box a = c;
    if (axis == Axis::Red) a.r1 = p;
    else if (axis == Axis::Green) a.g1 = p;
    else a.b1 = p;
    const Integer w1 = volume(a, h.weight);
    const Integer w2 = ww - w1;
    if (w1 == 0 || w2 == 0) continue;
    const Integer r1 = volume(a, h.mr);
    const Integer g1 = volume(a, h.mg);
    const Integer b1 = volume(a, h.mb);
    const Integer r2 = wr - r1;
    const Integer g2 = wg - g1;
    const Integer b2 = wb - b1;
    const double s1 = (static_cast<double>(r1) * static_cast<double>(r1) +
                       static_cast<double>(g1) * static_cast<double>(g1) +
                       static_cast<double>(b1) * static_cast<double>(b1)) /
                      static_cast<double>(w1);
    const double s2 = (static_cast<double>(r2) * static_cast<double>(r2) +
                       static_cast<double>(g2) * static_cast<double>(g2) +
                       static_cast<double>(b2) * static_cast<double>(b2)) /
                      static_cast<double>(w2);
    const double sc = s1 + s2;
    if (sc > best.score) best = {sc, p};
  }
  return best;
}

bool cut(Box& left, Box& right, const Histogram& h) noexcept {
  const auto r = maximize(left, Axis::Red, h);
  const auto g = maximize(left, Axis::Green, h);
  const auto b = maximize(left, Axis::Blue, h);
  Axis axis = Axis::Red;
  int position = -1;
  if (r.score >= g.score && r.score >= b.score) {
    axis = Axis::Red;
    position = r.cut;
  } else if (g.score >= r.score && g.score >= b.score) {
    axis = Axis::Green;
    position = g.cut;
  } else {
    axis = Axis::Blue;
    position = b.cut;
  }
  if (position < 0) return false;
  right = left;
  if (axis == Axis::Red) {
    left.r1 = position;
    right.r0 = position;
  } else if (axis == Axis::Green) {
    left.g1 = position;
    right.g0 = position;
  } else {
    left.b1 = position;
    right.b0 = position;
  }
  const auto box_vol = [](const Box& c) {
    return (c.r1 - c.r0) * (c.g1 - c.g0) * (c.b1 - c.b0);
  };
  left.volume = box_vol(left);
  right.volume = box_vol(right);
  return true;
}

double variance(const Box& c, const Histogram& h) noexcept {
  const double w = static_cast<double>(volume(c, h.weight));
  if (w <= 0.0) return 0.0;
  const double r = static_cast<double>(volume(c, h.mr));
  const double g = static_cast<double>(volume(c, h.mg));
  const double b = static_cast<double>(volume(c, h.mb));
  return volume(c, h.m2) - (r * r + g * g + b * b) / w;
}

}  // namespace

std::vector<Argb> quantize(const std::vector<Argb>& pixels, unsigned max_colors) {
  if (pixels.empty() || max_colors == 0 || max_colors > kMaxColors) return {};
  Histogram h;
  for (const Argb pixel : pixels) h.add(pixel);
  h.compute_moments();
  std::vector<Box> boxes(max_colors);
  std::vector<double> vars(max_colors, 0.0);
  boxes[0].r1 = boxes[0].g1 = boxes[0].b1 = kBins - 1;
  unsigned actual = max_colors;
  unsigned next = 0;
  for (unsigned i = 1; i < actual; ++i) {
    if (cut(boxes[next], boxes[i], h)) {
      vars[next] = boxes[next].volume > 1 ? variance(boxes[next], h) : 0.0;
      vars[i] = boxes[i].volume > 1 ? variance(boxes[i], h) : 0.0;
    } else {
      vars[next] = 0.0;
      --i;
    }
    next = 0;
    double largest = vars[0];
    for (unsigned j = 1; j <= i; ++j) {
      if (vars[j] > largest) {
        largest = vars[j];
        next = j;
      }
    }
    if (largest <= 0.0) {
      actual = i + 1;
      break;
    }
  }
  std::vector<Argb> output;
  output.reserve(actual);
  for (unsigned i = 0; i < actual; ++i) {
    const Integer w = volume(boxes[i], h.weight);
    if (w > 0) {
      output.push_back(rgb(static_cast<unsigned>(volume(boxes[i], h.mr) / w),
                           static_cast<unsigned>(volume(boxes[i], h.mg) / w),
                           static_cast<unsigned>(volume(boxes[i], h.mb) / w)));
    }
  }
  return output;
}

}  // namespace prism::m3e::wu
