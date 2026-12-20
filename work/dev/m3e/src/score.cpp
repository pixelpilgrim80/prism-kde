// SPDX-License-Identifier: GPL-3.0-or-later
// Seed color ranking and angular diversity selection (P06).
// Adapted from Google Material Color Utilities (Apache-2.0).
#include "prism_m3e/seed.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace prism::m3e::score {
namespace {

int degrees(int x) noexcept {
  x %= 360;
  return x < 0 ? x + 360 : x;
}

double separation(double a, double b) noexcept {
  const double d = std::abs(a - b);
  return std::min(d, 360.0 - d);
}

}  // namespace

Result rank(const std::vector<std::pair<Argb, Population>>& input, Options opts) {
  if (opts.desired == 0 || opts.desired > 256)
    throw std::invalid_argument("desired must be 1..256");

  std::vector<std::pair<Argb, Population>> unique;
  unique.reserve(input.size());
  std::unordered_map<Argb, std::size_t> first_index;
  first_index.reserve(input.size());
  for (const auto& entry : input) {
    const auto [it, inserted] = first_index.emplace(entry.first, unique.size());
    if (inserted) unique.push_back(entry);
    else unique[it->second].second = entry.second;
  }

  std::array<double, 360> raw{};
  Population total = 0;
  Result result;
  result.ranking.reserve(unique.size());
  for (const auto& [argb, count] : unique) {
    if (count == 0) continue;
    const Hct h = hct_from_argb(argb);
    result.ranking.push_back({argb, h, count, 0.0, 0.0, false});
    const auto bin = static_cast<std::size_t>(degrees(static_cast<int>(std::floor(h.hue))));
    raw[bin] += static_cast<double>(count);
    if (count > std::numeric_limits<Population>::max() - total)
      throw std::overflow_error("Score total population overflow");
    total += count;
  }
  if (total == 0) {
    result.selected = {opts.fallback};
    result.used_fallback = true;
    return result;
  }

  std::array<double, 360> excited{};
  for (int h = 0; h < 360; ++h) {
    const double ratio = raw[static_cast<std::size_t>(h)] / static_cast<double>(total);
    for (int k = h - 14; k < h + 16; ++k)
      excited[static_cast<std::size_t>(degrees(k))] += ratio;
  }

  for (auto& c : result.ranking) {
    const auto h = static_cast<std::size_t>(degrees(static_cast<int>(std::floor(c.hct.hue + 0.5))));
    const double p = excited[h];
    c.excited_proportion = p;
    c.filtered = opts.filter && (c.hct.chroma < 5.0 || p <= 0.01);
    const double weight = c.hct.chroma < 48.0 ? 0.1 : 0.3;
    c.score = 70.0 * p + (c.hct.chroma - 48.0) * weight;
  }

  std::stable_sort(result.ranking.begin(), result.ranking.end(),
                   [](const Candidate& a, const Candidate& b) { return a.score > b.score; });

  std::vector<Argb> choice;
  for (int threshold = 90; threshold >= 15; --threshold) {
    choice.clear();
    std::vector<double> chosen_hues;
    for (const auto& c : result.ranking) {
      if (c.filtered) continue;
      bool clash = false;
      for (const double h : chosen_hues) {
        if (separation(h, c.hct.hue) < static_cast<double>(threshold)) {
          clash = true;
          break;
        }
      }
      if (!clash) {
        choice.push_back(c.color);
        chosen_hues.push_back(c.hct.hue);
      }
      if (choice.size() >= opts.desired) break;
    }
    if (choice.size() >= opts.desired) break;
  }

  if (choice.empty()) {
    choice.push_back(opts.fallback);
    result.used_fallback = true;
  }
  result.selected = std::move(choice);
  return result;
}

Result rank(const Populations& input, Options opts) {
  return rank(std::vector<std::pair<Argb, Population>>(input.begin(), input.end()), opts);
}

}  // namespace prism::m3e::score
