// SPDX-License-Identifier: GPL-3.0-or-later
// Seed extraction pipeline (P06): Wu -> WSMeans (64-bit safe) -> Celebi -> Score.
// Adapted from Google Material Color Utilities (Apache-2.0).
#pragma once

#include "prism_m3e/types.hpp"

#include <utility>
#include <vector>

namespace prism::m3e {

struct QuantizerResult {
  Populations colors;
  std::map<Argb, Argb> input_to_cluster;
};

namespace wu {
// Return RGB centroids in partition order. max_colors: 1..256.
std::vector<Argb> quantize(const std::vector<Argb>& pixels, unsigned max_colors);
}  // namespace wu

namespace wsmeans {
struct Options {
  std::uint32_t seed = 42688u;  // Deterministic local mt19937 seed.
  int max_iterations = 100;
  double min_delta_e = 3.0;
};

using WeightedColors = std::vector<std::pair<Argb, Population>>;

QuantizerResult quantize_weighted(const WeightedColors& weighted,
                                  const std::vector<Argb>& initial_centers,
                                  unsigned max_colors,
                                  Options options = {});

QuantizerResult quantize(const std::vector<Argb>& pixels,
                         const std::vector<Argb>& initial_centers,
                         unsigned max_colors,
                         Options options = {});
}  // namespace wsmeans

namespace celebi {
QuantizerResult quantize(const std::vector<Argb>& pixels,
                         unsigned max_colors,
                         wsmeans::Options options = {});
}  // namespace celebi

namespace score {
struct Options {
  unsigned desired = 4;
  bool filter = true;
  Argb fallback = 0xff4285f4u;
};

struct Candidate {
  Argb color = 0;
  Hct hct{};
  Population population = 0;
  double excited_proportion = 0.0;
  double score = 0.0;
  bool filtered = false;
};

struct Result {
  std::vector<Argb> selected;
  std::vector<Candidate> ranking;
  bool used_fallback = false;
};

// Ordered input preserves first-insertion position; duplicate keys replace
// their population (last value wins); final zero-count entries are omitted.
Result rank(const std::vector<std::pair<Argb, Population>>& input, Options opts = {});
Result rank(const Populations& input, Options opts = {});
}  // namespace score

}  // namespace prism::m3e
