// SPDX-License-Identifier: GPL-3.0-or-later
#include "prism_m3e/seed.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << "CHECK FAILED at line " << __LINE__ << ": " #cond << '\n';  \
      std::exit(1);                                                            \
    }                                                                          \
  } while (false)

using namespace prism::m3e;

int main() {
  // 1. Color space & hex safety
  CHECK(parse_hex("#4285F4") == 0xff4285f4u);
  CHECK(to_hex_rgb(0xff4285f4u) == "#4285F4");
  bool threw = false;
  try {
    (void)from_lab({std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0});
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  CHECK(threw);

  // 2. Celebi filters translucent pixels and clusters opaque colors deterministically
  std::vector<Argb> pixels;
  for (int i = 0; i < 400; ++i) pixels.push_back(0xff1e64dc);  // vivid blue
  for (int i = 0; i < 300; ++i) pixels.push_back(0xffd85028);  // vivid orange-red
  for (int i = 0; i < 200; ++i) pixels.push_back(0xff28b45a);  // vivid green
  for (int i = 0; i < 500; ++i) pixels.push_back(0x80ff00ff);  // translucent -> must be ignored
  const auto q = celebi::quantize(pixels, 128);
  Population total = 0;
  for (const auto& [argb, count] : q.colors) {
    CHECK(opaque(argb));
    total += count;
  }
  CHECK(total == 900);

  // 3. Score ranks multiple distinct seeds S1, S2, S3
  const auto ranked = score::rank(q.colors, {.desired = 4, .filter = true, .fallback = 0xff4285f4u});
  CHECK(!ranked.used_fallback);
  CHECK(ranked.selected.size() == 3);

  // 4. Score duplicate contract (last value wins, first insertion position preserved, zero omitted)
  const std::vector<std::pair<Argb, Population>> ordered_in = {
      {0xff0000ffu, 100},
      {0xffff0000u, 100},
      {0xff0000ffu, 0},  // zero final population -> omitted
  };
  const auto r_dup = score::rank(ordered_in);
  CHECK(!r_dup.used_fallback);
  CHECK(r_dup.selected.size() == 1 && r_dup.selected[0] == 0xffff0000u);

  // 5. Fallback on empty / achromatic-only input
  const auto r_empty = score::rank(Populations{});
  CHECK(r_empty.used_fallback && r_empty.selected.size() == 1 && r_empty.selected[0] == 0xff4285f4u);

  const auto r_gray = score::rank(Populations{{0xff808080u, 5000}});
  CHECK(r_gray.used_fallback && r_gray.selected.size() == 1 && r_gray.selected[0] == 0xff4285f4u);

  // 6. 64-bit wide populations & overflow detection
  const Population huge = 5000000000ULL;
  const auto qw = wsmeans::quantize_weighted({{0xff1e64dc, huge}, {0xffd85028, huge}},
                                             {0xff1e64dc, 0xffd85028}, 16);
  Population qw_total = 0;
  for (const auto& [_, cnt] : qw.colors) qw_total += cnt;
  CHECK(qw_total == 2 * huge);

  threw = false;
  try {
    (void)wsmeans::quantize_weighted(
        {{0xff1e64dc, std::numeric_limits<Population>::max()}, {0xff1e64dc, 1}},
        {0xff1e64dc}, 4);
  } catch (const std::overflow_error&) {
    threw = true;
  }
  CHECK(threw);

  std::cout << "test_seed_p06: PASS\n";
  return 0;
}
