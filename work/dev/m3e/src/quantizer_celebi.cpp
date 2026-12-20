// SPDX-License-Identifier: GPL-3.0-or-later
// Celebi quantizer composition: opaque filter -> Wu -> WSMeans (P06).
// Adapted from Google Material Color Utilities cpp/quantize/celebi.cc (Apache-2.0).
#include "prism_m3e/seed.hpp"

#include <stdexcept>

namespace prism::m3e::celebi {

QuantizerResult quantize(const std::vector<Argb>& pixels,
                         unsigned max_colors,
                         wsmeans::Options opts) {
  if (max_colors == 0 || pixels.empty()) return {};
  if (max_colors > 256) throw std::invalid_argument("max_colors must be <= 256");
  std::vector<Argb> filtered;
  filtered.reserve(pixels.size());
  for (const Argb x : pixels) {
    if (opaque(x)) filtered.push_back(x);
  }
  if (filtered.empty()) return {};
  const auto centers = wu::quantize(filtered, max_colors);
  return wsmeans::quantize(filtered, centers, max_colors, opts);
}

}  // namespace prism::m3e::celebi
