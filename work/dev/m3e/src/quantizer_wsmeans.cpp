// SPDX-License-Identifier: GPL-3.0-or-later
// Weighted Sort-Means quantizer in CIE Lab with 64-bit overflow-checked populations (P06).
// Adapted from Google Material Color Utilities (Apache-2.0).
#include "prism_m3e/seed.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace prism::m3e::wsmeans {
namespace {

double dist2(const Lab& x, const Lab& y) noexcept {
  const double dl = x.l - y.l;
  const double da = x.a - y.a;
  const double db = x.b - y.b;
  return dl * dl + da * da + db * db;
}

struct Point {
  Argb rgb = 0;
  Lab lab{};
  Population count = 0;
  int assignment = 0;
};

void checked_add(Population& target, Population increment) {
  if (increment > std::numeric_limits<Population>::max() - target)
    throw std::overflow_error("WSMeans population exceeds uint64_t");
  target += increment;
}

void append_point(std::vector<Point>& points,
                  std::map<Argb, std::size_t>& positions,
                  Argb pixel,
                  Population count) {
  if (!opaque(pixel) || count == 0) return;
  const auto it = positions.find(pixel);
  if (it == positions.end()) {
    positions[pixel] = points.size();
    points.push_back({pixel, to_lab(pixel), count, 0});
  } else {
    checked_add(points[it->second].count, count);
  }
}

QuantizerResult run(std::vector<Point> pts,
                    const std::vector<Argb>& initial_centers,
                    unsigned max_colors,
                    Options opts) {
  QuantizerResult result;
  if (pts.empty() || max_colors == 0) return result;
  if (max_colors > 256 || opts.max_iterations < 1 || opts.max_iterations > 1000 ||
      !std::isfinite(opts.min_delta_e) || opts.min_delta_e < 0.0) {
    throw std::invalid_argument("invalid wsmeans options");
  }
  const std::size_t n = std::min({
      static_cast<std::size_t>(max_colors),
      pts.size(),
      initial_centers.empty() ? pts.size() : initial_centers.size(),
  });
  if (n == 0) return result;

  std::mt19937 prng(opts.seed);
  std::vector<Lab> centroids;
  centroids.reserve(n);
  for (const Argb c : initial_centers) {
    if (centroids.size() >= n) break;
    centroids.push_back(to_lab(c));
  }
  if (centroids.empty()) {
    std::uniform_real_distribution<double> ld(0.0, 100.0);
    std::uniform_real_distribution<double> ab(-100.0, 100.0);
    for (std::size_t i = 0; i < n; ++i)
      centroids.push_back({ld(prng), ab(prng), ab(prng)});
  }

  std::uniform_int_distribution<int> pick(0, static_cast<int>(n - 1));
  for (auto& p : pts) p.assignment = pick(prng);

  std::vector<Population> pops(n, 0);
  std::vector<std::vector<double>> center_dist(n, std::vector<double>(n, 0.0));
  std::vector<std::vector<std::size_t>> ordered(n, std::vector<std::size_t>(n));

  for (int iter = 0; iter < opts.max_iterations; ++iter) {
    for (std::size_t i = 0; i < n; ++i) {
      for (std::size_t j = i + 1; j < n; ++j)
        center_dist[i][j] = center_dist[j][i] = dist2(centroids[i], centroids[j]);
      std::iota(ordered[i].begin(), ordered[i].end(), static_cast<std::size_t>(0));
      std::stable_sort(ordered[i].begin(), ordered[i].end(), [&](std::size_t a, std::size_t b) {
        return center_dist[i][a] < center_dist[i][b];
      });
    }

    bool moved = false;
    for (auto& p : pts) {
      const auto prev = static_cast<std::size_t>(p.assignment);
      const double previous = dist2(p.lab, centroids[prev]);
      double best = previous;
      int which = p.assignment;
      for (const std::size_t j : ordered[prev]) {
        if (center_dist[prev][j] >= 4.0 * previous) continue;
        const double d = dist2(p.lab, centroids[j]);
        if (d < best) {
          best = d;
          which = static_cast<int>(j);
        }
      }
      if (which != p.assignment &&
          std::abs(std::sqrt(previous) - std::sqrt(best)) > opts.min_delta_e) {
        p.assignment = which;
        moved = true;
      }
    }
    if (!moved && iter != 0) break;

    std::vector<Lab> sums(n);
    std::fill(pops.begin(), pops.end(), 0);
    for (const auto& p : pts) {
      const auto i = static_cast<std::size_t>(p.assignment);
      checked_add(pops[i], p.count);
      const auto w = static_cast<double>(p.count);
      sums[i].l += p.lab.l * w;
      sums[i].a += p.lab.a * w;
      sums[i].b += p.lab.b * w;
    }
    for (std::size_t i = 0; i < n; ++i) {
      if (pops[i] == 0) {
        centroids[i] = {};
        continue;
      }
      const auto denom = static_cast<double>(pops[i]);
      centroids[i] = {sums[i].l / denom, sums[i].a / denom, sums[i].b / denom};
    }
  }

  std::fill(pops.begin(), pops.end(), 0);
  for (const auto& p : pts)
    checked_add(pops[static_cast<std::size_t>(p.assignment)], p.count);

  std::vector<Argb> converted(n);
  for (std::size_t i = 0; i < n; ++i) converted[i] = from_lab(centroids[i]);
  for (std::size_t i = 0; i < n; ++i) {
    if (pops[i] > 0) checked_add(result.colors[converted[i]], pops[i]);
  }
  for (const auto& p : pts)
    result.input_to_cluster[p.rgb] = converted[static_cast<std::size_t>(p.assignment)];
  return result;
}

}  // namespace

QuantizerResult quantize(const std::vector<Argb>& pixels,
                         const std::vector<Argb>& initial_centers,
                         unsigned max_colors,
                         Options opts) {
  if (pixels.empty() || max_colors == 0) return {};
  std::vector<Point> points;
  std::map<Argb, std::size_t> positions;
  for (const Argb pixel : pixels) append_point(points, positions, pixel, 1);
  return run(std::move(points), initial_centers, max_colors, opts);
}

QuantizerResult quantize_weighted(const WeightedColors& weighted,
                                  const std::vector<Argb>& initial_centers,
                                  unsigned max_colors,
                                  Options opts) {
  if (weighted.empty() || max_colors == 0) return {};
  std::vector<Point> points;
  std::map<Argb, std::size_t> positions;
  for (const auto& [pixel, count] : weighted) append_point(points, positions, pixel, count);
  return run(std::move(points), initial_centers, max_colors, opts);
}

}  // namespace prism::m3e::wsmeans
