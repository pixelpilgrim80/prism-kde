#include "wallpaper_colors.h"

#include <functional>
#include <iostream>
#include <limits>
#include <locale>
#include <stdexcept>
#include <string>

using namespace monet;
namespace {
// PROJECT tests check our boundary and interchange choices; SOURCE tests have
// static Ruby evidence cited in reports/phase-3a.md. None is differential Android testing.
void check(bool condition, const char* reason)
{
    if (!condition) throw std::runtime_error(reason);
}
template<class Exception, class Function> void rejects(Function function)
{
    try { function(); }
    catch (const Exception&) { return; }
    throw std::runtime_error("expected exception was not thrown");
}
Argb a(std::int64_t bits = 0xFF102030) { return Argb(bits); }
InputMetadata metadata()
{
    return {"fixture", "ruby-data", "1", {{"input_sha256", "unknown"}, {"low_ram", "unknown"}}};
}
WallpaperColors precalc()
{
    return WallpaperColors::from_precalculated(a(), std::nullopt, std::nullopt, ColorHints(0), metadata());
}
WallpaperColors quantized(std::vector<ColorPopulation> colors, std::vector<Argb> main)
{
    return WallpaperColors::from_quantized_result(std::move(colors), std::move(main),
                                                  ColorHints(0), metadata(), "fixture-main");
}
std::string replace_one(std::string text, const std::string& before, const std::string& after)
{
    const auto offset = text.find(before);
    check(offset != std::string::npos, "invalid test fixture replacement");
    text.replace(offset, before.size(), after);
    return text;
}
void argb() // PROJECT: representation, exact ARGB bits and signed-int bridge.
{
    for (const auto& [bits, hex] : std::vector<std::pair<std::int64_t, std::string>>{
             {0, "#00000000"}, {0xFFFFFFFF, "#FFFFFFFF"}, {0x80000000, "#80000000"},
             {0x00112233, "#00112233"}, {0x7F123456, "#7F123456"}}) {
        check(Argb(bits).hex() == hex, "ARGB channels/alpha changed");
        check(Argb::parse(hex).value() == bits, "ARGB parse differs");
    }
    check(Argb::parse("#aabbccdd").hex() == "#AABBCCDD", "hex case handling");
    check(Argb::from_android_int(-1) == a(0xFFFFFFFF), "signed white bits");
    check(Argb::from_android_int(-2147483648LL) == a(0x80000000), "signed high bit");
    for (const auto& bad : {"", "11223344", "#112233", "#123456789", "#GG000000", " #FFFFFFFF"})
        rejects<std::invalid_argument>([&] { (void)Argb::parse(bad); });
}
void zero() // SOURCE: explicit colors have zero populations, not counts of one.
{
    const auto result = WallpaperColors::from_precalculated(a(), a(5), std::nullopt, ColorHints(0), metadata());
    check(result.total_population() == 0 && !result.has_positive_population(), "zero became positive");
    check(result.population(a()) == 0 && result.population(a(5)) == 0, "zero key dropped");
    check(!result.population(a(6)).has_value(), "missing key confused with zero");
    const auto imported = quantized({{a(2), 0}, {a(1), 0}}, {a(1)});
    check(imported.all_colors()[0].color == a(2), "all-zero distribution reordered");
    check(imported.main_colors() == std::vector<Argb>{a(1)}, "main inferred from zeros");
    const auto empty = quantized({}, {});
    check(empty.main_colors().empty() && empty.all_colors().empty(), "empty snapshot normalized");
    check(WallpaperColors::deserialize(empty.serialize()).serialize() == empty.serialize(), "empty roundtrip");
}
void positive() // PROJECT: import exact supplied result; no quantization or main derivation.
{
    std::vector<ColorPopulation> input{{a(3), 9}, {a(1), 0}, {a(2), 2}};
    const auto result = quantized(input, {a(2), a(3)});
    input[0].population = 123;
    check(result.total_population() == 11 && result.has_positive_population(), "positive sum");
    check(result.all_colors() == std::vector<ColorPopulation>{{a(3), 9}, {a(1), 0}, {a(2), 2}}, "population order/value lost or aliased");
    check(result.main_colors() == std::vector<Argb>{a(2), a(3)}, "main sorted by population");
    check(result.population(a(1)) == 0, "mixed zero removed");
    check(result.construction() == Construction::quantized_result, "construction lost");
}
void duplicates()
{
    // SOURCE: repeated explicit colors survive in mainColors, map has one zero key.
    const auto result = WallpaperColors::from_precalculated(a(), a(), a(), ColorHints(7), metadata());
    check(result.main_colors().size() == 3 && result.all_colors().size() == 1, "explicit duplicates changed");
    check(result.main_colors() == std::vector<Argb>(3, a()), "duplicate order/value");
    check(WallpaperColors::deserialize(result.serialize()).serialize() == result.serialize(), "duplicate roundtrip");
    // PROJECT: duplicate map keys are rejected, never summed or last-wins.
    rejects<std::invalid_argument>([] { (void)quantized({{a(), 0}, {a(), 5}}, {a()}); });
    rejects<std::invalid_argument>([] { (void)quantized({{a(), 5}, {a(), 5}}, {a()}); });
    // Import preserves supplied list even if not a naturally derived Android result.
    check(quantized({{a(), 1}}, {a(), a()}).main_colors().size() == 2, "import list deduplicated");
}
void main_order()
{
    const auto result = WallpaperColors::from_precalculated(a(3), a(1), a(2), ColorHints(0), metadata());
    check(result.main_colors() == std::vector<Argb>{a(3), a(1), a(2)}, "explicit main order");
    check(result.all_colors()[0].color == a(3), "distribution unexpectedly sorted");
    rejects<std::invalid_argument>([] {
        (void)WallpaperColors::from_precalculated(a(), std::nullopt, a(1), ColorHints(0), metadata());
    });
    const auto imported = quantized({{a(0), 1}, {a(1), 1}, {a(2), 1}, {a(3), 1}}, {a(3), a(1), a(0), a(2)});
    check(imported.main_colors() == std::vector<Argb>{a(3), a(1), a(0), a(2)}, "import capped or reordered");
    rejects<std::invalid_argument>([] { (void)quantized({{a(), 1}}, {a(1)}); });
}
void limits()
{
    for (std::int64_t invalid : {-1LL, 4294967296LL, std::numeric_limits<long long>::max()}) {
        rejects<std::out_of_range>([&] { (void)Argb(invalid); });
        rejects<std::out_of_range>([&] { (void)ColorHints(invalid); });
    }
    for (std::int64_t invalid : {-2147483649LL, 2147483648LL}) {
        rejects<std::out_of_range>([&] { (void)Argb::from_android_int(invalid); });
        rejects<std::out_of_range>([&] { (void)ColorHints::from_android_int(invalid); });
    }
    for (std::int64_t invalid : {-1LL, 2147483648LL, std::numeric_limits<long long>::max()})
        rejects<std::out_of_range>([&] { (void)quantized({{a(), invalid}}, {a()}); });
    const auto max = quantized({{a(), 2147483647}}, {a()});
    check(max.total_population() == 2147483647 && max.total_fits_android_int(), "max count");
    const auto large = quantized({{a(), 2147483647}, {a(1), 2147483647}}, {a()});
    check(large.total_population() == 4294967294ULL && !large.total_fits_android_int(), "sum wrapped to Java int");
    check(WallpaperColors::deserialize(large.serialize()).total_population() == 4294967294ULL, "large sum roundtrip");
}
void hints()
{
    // SOURCE names/bits; PROJECT preservation of all unknown bits and explicit hints.
    for (std::int64_t bits : {0LL, 1LL, 2LL, 4LL, 7LL, 0x80000000LL, 0xFFFFFFFFLL}) {
        const ColorHints h(bits);
        const auto result = WallpaperColors::from_precalculated(a(0xFF000000), std::nullopt, std::nullopt, h, metadata());
        check(result.color_hints() == h, "hints derived from dark color");
        check(WallpaperColors::deserialize(result.serialize()).color_hints() == h, "hint bits roundtrip");
    }
    check(ColorHints(7).has(ColorHints::supports_dark_text | ColorHints::from_bitmap), "hint masks");
    check(!ColorHints(1).has(ColorHints::supports_dark_theme), "unrelated hint");
    check(ColorHints::from_android_int(-1).unknown_bits() == 0xFFFFFFF8U, "unknown hint bits lost");
    check(!quantized({{a(), 1}}, {a()}).color_hints().has(ColorHints::from_bitmap), "bitmap bit automatically added");
}
void serialization()
{
    // Handwritten golden record checks the wire independently of its writer.
    const std::string golden =
        "MONET_WALLPAPER_COLORS 1\nconstruction precalculated\nhints #80000005\n"
        "source 78\nprofile 72 31\nmain-source 6578706C696369742D636F6C6F7273\n"
        "parameters 0\npopulations 1\n#00112233 0\nmain 2\n#00112233\n#00112233\nend\n";
    const auto result = WallpaperColors::from_precalculated(a(0x00112233), a(0x00112233), std::nullopt,
                                                           ColorHints(0x80000005), {"x", "r", "1", {}});
    check(result.serialize() == golden, "writer disagrees with golden format");
    const auto decoded = WallpaperColors::deserialize(golden);
    check(decoded.main_colors().size() == 2 && decoded.population(a(0x00112233)) == 0, "golden data");
    check(decoded.metadata() == result.metadata(), "golden metadata");
    check(decoded.color_hints().bits() == 0x80000005U, "golden hints");
    check(decoded.serialize() == golden, "golden re-export");
    const auto imported = WallpaperColors::from_quantized_result({{a(5), 2}, {a(1), 0}}, {a(1), a(5)},
        ColorHints(0x80000007), {"source", "ruby", "rev", {{"dim_amount", "0.25"}}}, "external-oracle");
    const auto copy = WallpaperColors::deserialize(imported.serialize());
    check(copy.all_colors() == imported.all_colors() && copy.main_colors() == imported.main_colors(), "quantized roundtrip");
    check(copy.main_colors_source() == "external-oracle" && copy.metadata() == imported.metadata(), "quantized provenance");
    // Non-classic ambient locale must not affect the wire representation.
    struct Grouped : std::numpunct<char> {
        char do_thousands_sep() const override { return '_'; }
        std::string do_grouping() const override { return "\3"; }
    };
    const auto old = std::locale();
    std::locale::global(std::locale(old, new Grouped));
    const auto serialized = imported.serialize();
    const auto reread = WallpaperColors::deserialize(serialized).serialize();
    std::locale::global(old);
    check(serialized == imported.serialize() && reread == serialized, "locale-dependent format");
}
void malformed()
{
    const auto wire = precalc().serialize();
    for (const auto& bad : {
             std::string{}, wire.substr(0, wire.size() - 5), wire + "extra",
             replace_one(wire, "COLORS 1", "COLORS 2"),
             replace_one(wire, "construction precalculated", "construction guessed"),
             replace_one(wire, "hints #00000000", "hints #100000000"),
             replace_one(wire, "source 66697874757265", "source ZZ"),
             replace_one(wire, "parameters 2", "parameters 18446744073709551615"),
             replace_one(wire, "main 1", "main -1"),
             replace_one(wire, "#FF102030 0", "#FF102030 -1"),
             replace_one(wire, "#FF102030 0", "#FF102030 18446744073709551616"),
             replace_one(wire, "#FF102030 0", "#FF102030 1"),
             replace_one(wire, "#FF102030 0", "#FF102030 0.0")})
        rejects<std::invalid_argument>([&] { (void)WallpaperColors::deserialize(bad); });
    rejects<std::out_of_range>([&] {
        (void)WallpaperColors::deserialize(replace_one(wire, "#FF102030 0", "#FF102030 2147483648"));
    });
    const auto duplicate_wire = replace_one(wire, "populations 1\n#FF102030 0", "populations 2\n#FF102030 0\n#FF102030 0");
    rejects<std::invalid_argument>([&] { (void)WallpaperColors::deserialize(duplicate_wire); });
}
void metadata_test()
{
    auto meta = metadata();
    meta.parameters.emplace_back("binary", std::string("a\0\nb", 4));
    meta.parameters.emplace_back("empty", "");
    meta.parameters.emplace_back("raster", "112x112; alpha=unmodified; color_space=sRGB");
    meta.source_id = "file with spaces/è\nnot read";
    const auto result = WallpaperColors::from_quantized_result({{a(), 0}}, {a()}, ColorHints(0), meta, "captured ordered list");
    check(WallpaperColors::deserialize(result.serialize()).metadata() == meta, "metadata bytes/order lost");
    meta.parameters.emplace_back("empty", "duplicate");
    rejects<std::invalid_argument>([&] {
        (void)WallpaperColors::from_precalculated(a(), {}, {}, ColorHints(0), meta);
    });
    for (int field = 0; field < 4; ++field) {
        auto invalid = metadata();
        if (field == 0) invalid.source_id.clear();
        if (field == 1) invalid.profile_id.clear();
        if (field == 2) invalid.profile_revision.clear();
        if (field == 3) invalid.parameters.emplace_back("", "value");
        rejects<std::invalid_argument>([&] {
            (void)WallpaperColors::from_precalculated(a(), {}, {}, ColorHints(0), invalid);
        });
    }
    rejects<std::invalid_argument>([] {
        (void)WallpaperColors::from_quantized_result({}, {}, ColorHints(0), metadata(), "");
    });
}
} // namespace
int main(int argc, char** argv)
{
    const std::vector<std::pair<std::string, std::function<void()>>> tests{
        {"argb", argb}, {"zero", zero}, {"positive", positive}, {"duplicates", duplicates},
        {"main_order", main_order}, {"limits", limits}, {"hints", hints},
        {"serialization", serialization}, {"malformed", malformed}, {"metadata", metadata_test}};
    try {
        if (argc != 2) throw std::runtime_error("pass one test case name");
        for (const auto& [name, run] : tests) if (name == argv[1]) {
            run();
            std::cout << "PASS " << name << " (local contract; no Android differential comparison)\n";
            return 0;
        }
        throw std::runtime_error("unknown test case");
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
