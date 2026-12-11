#include "wallpaper_colors.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>

namespace monet {
namespace {
constexpr auto java_max = std::numeric_limits<std::int32_t>::max();

std::uint32_t checked_bits(std::int64_t value)
{
    if (value < 0 || value > std::numeric_limits<std::uint32_t>::max())
        throw std::out_of_range("expected unsigned 32-bit pattern");
    return static_cast<std::uint32_t>(value);
}

std::uint32_t java_bits(std::int64_t value)
{
    if (value < std::numeric_limits<std::int32_t>::min() || value > java_max)
        throw std::out_of_range("expected signed Java int");
    // Conversion to unsigned is defined modulo 2^32.
    return static_cast<std::uint32_t>(value);
}

int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    throw std::invalid_argument("invalid hexadecimal digit");
}
constexpr char hex_digits[] = "0123456789ABCDEF";

std::string bits_hex(std::uint32_t bits)
{
    std::string result(9, '#');
    for (unsigned i = 0; i < 8; ++i)
        result[8 - i] = hex_digits[(bits >> (i * 4)) & 15];
    return result;
}

// Metadata bytes are hex encoded, avoiding locale, quoting and newline ambiguity.
std::string encode(std::string_view bytes)
{
    if (bytes.empty()) return "-";
    std::string result;
    for (char byte : bytes) {
        const auto c = static_cast<unsigned char>(byte);
        result += hex_digits[c >> 4];
        result += hex_digits[c & 15];
    }
    return result;
}

std::string decode(std::string_view token)
{
    if (token == "-") return {};
    if (token.empty() || token.size() % 2 != 0)
        throw std::invalid_argument("invalid encoded metadata");
    std::string result;
    for (std::size_t i = 0; i < token.size(); i += 2)
        result += static_cast<char>((hex_digit(token[i]) << 4) | hex_digit(token[i + 1]));
    return result;
}

class Reader {
public:
    explicit Reader(std::string_view text) : stream_(std::string(text)), budget_(text.size())
    { stream_.imbue(std::locale::classic()); }
    std::string token()
    {
        std::string value;
        if (!(stream_ >> value)) throw std::invalid_argument("truncated WallpaperColors");
        return value;
    }
    void expect(std::string_view expected)
    {
        if (token() != expected) throw std::invalid_argument("unexpected WallpaperColors field");
    }
    std::uint64_t number()
    {
        const auto value = token();
        std::uint64_t result = 0;
        const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
        if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
            throw std::invalid_argument("invalid unsigned decimal integer");
        return result;
    }
    std::size_t count()
    {
        const auto result = number();
        // No count can legitimately exceed the size of its textual input.
        if (result > budget_) throw std::invalid_argument("unbounded record count");
        return static_cast<std::size_t>(result);
    }
    void finish()
    {
        std::string extra;
        if (stream_ >> extra) throw std::invalid_argument("trailing WallpaperColors data");
    }
private:
    std::istringstream stream_;
    std::size_t budget_;
};
} // namespace

Argb::Argb(std::int64_t value) : value_(checked_bits(value)) {}
Argb Argb::from_android_int(std::int64_t value) { return Argb(java_bits(value)); }
Argb Argb::parse(std::string_view text)
{
    if (text.size() != 9 || text.front() != '#')
        throw std::invalid_argument("expected #AARRGGBB");
    std::uint32_t result = 0;
    for (char c : text.substr(1)) result = (result << 4) | static_cast<std::uint32_t>(hex_digit(c));
    return Argb(result);
}
std::string Argb::hex() const { return bits_hex(value_); }
ColorHints::ColorHints(std::int64_t bits) : bits_(checked_bits(bits)) {}
ColorHints ColorHints::from_android_int(std::int64_t value) { return ColorHints(java_bits(value)); }

WallpaperColors::WallpaperColors(Construction construction, std::vector<ColorPopulation> populations,
                                 std::vector<Argb> main_colors, ColorHints hints,
                                 InputMetadata metadata, std::string main_colors_source)
    : construction_(construction), populations_(std::move(populations)),
      main_colors_(std::move(main_colors)), hints_(hints), metadata_(std::move(metadata)),
      main_colors_source_(std::move(main_colors_source))
{
    if (metadata_.source_id.empty() || metadata_.profile_id.empty() || metadata_.profile_revision.empty()
        || main_colors_source_.empty())
        throw std::invalid_argument("source, profile, revision and mainColors source are required");
    std::set<std::string> parameter_names;
    for (const auto& [name, value] : metadata_.parameters) {
        (void)value;
        if (name.empty() || !parameter_names.insert(name).second)
            throw std::invalid_argument("empty or duplicate parameter name");
    }
    std::set<std::uint32_t> keys;
    for (const auto& entry : populations_) {
        if (entry.population < 0 || entry.population > java_max)
            throw std::out_of_range("population outside nonnegative Java int range");
        if (!keys.insert(entry.color.value()).second)
            throw std::invalid_argument("duplicate distribution key");
        const auto count = static_cast<std::uint64_t>(entry.population);
        if (count > std::numeric_limits<std::uint64_t>::max() - total_population_)
            throw std::overflow_error("total population overflow");
        total_population_ += count;
    }
    for (Argb color : main_colors_)
        if (!keys.contains(color.value()))
            throw std::invalid_argument("main color missing from distribution");
}

WallpaperColors WallpaperColors::from_precalculated(
    Argb primary, std::optional<Argb> secondary, std::optional<Argb> tertiary,
    ColorHints hints, InputMetadata metadata)
{
    if (tertiary && !secondary) throw std::invalid_argument("tertiary requires secondary");
    std::vector<Argb> main{primary};
    if (secondary) main.push_back(*secondary);
    if (tertiary) main.push_back(*tertiary);
    std::vector<ColorPopulation> populations;
    for (Argb color : main) {
        if (std::none_of(populations.begin(), populations.end(), [color](const auto& entry) {
                return entry.color == color;
            }))
            populations.push_back({color, 0});
    }
    return WallpaperColors(Construction::precalculated, std::move(populations), std::move(main),
                           hints, std::move(metadata), "explicit-colors");
}

WallpaperColors WallpaperColors::from_quantized_result(
    std::vector<ColorPopulation> populations, std::vector<Argb> main_colors,
    ColorHints hints, InputMetadata metadata, std::string main_colors_source)
{
    return WallpaperColors(Construction::quantized_result, std::move(populations), std::move(main_colors),
                           hints, std::move(metadata), std::move(main_colors_source));
}

std::optional<std::int64_t> WallpaperColors::population(Argb color) const noexcept
{
    for (const auto& entry : populations_) if (entry.color == color) return entry.population;
    return std::nullopt;
}
bool WallpaperColors::total_fits_android_int() const noexcept
{
    return total_population_ <= static_cast<std::uint64_t>(java_max);
}

std::string WallpaperColors::serialize() const
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "MONET_WALLPAPER_COLORS 1\nconstruction "
        << (construction_ == Construction::precalculated ? "precalculated" : "quantized-result")
        << "\nhints " << bits_hex(hints_.bits())
        << "\nsource " << encode(metadata_.source_id)
        << "\nprofile " << encode(metadata_.profile_id) << ' ' << encode(metadata_.profile_revision)
        << "\nmain-source " << encode(main_colors_source_)
        << "\nparameters " << metadata_.parameters.size() << '\n';
    for (const auto& [key, value] : metadata_.parameters)
        out << encode(key) << ' ' << encode(value) << '\n';
    out << "populations " << populations_.size() << '\n';
    for (const auto& entry : populations_) out << entry.color.hex() << ' ' << entry.population << '\n';
    out << "main " << main_colors_.size() << '\n';
    for (Argb color : main_colors_) out << color.hex() << '\n';
    out << "end\n";
    return out.str();
}

WallpaperColors WallpaperColors::deserialize(std::string_view text)
{
    Reader in(text);
    in.expect("MONET_WALLPAPER_COLORS");
    in.expect("1");
    in.expect("construction");
    const auto construction = in.token();
    if (construction != "precalculated" && construction != "quantized-result")
        throw std::invalid_argument("unsupported construction");
    in.expect("hints");
    const ColorHints hints(Argb::parse(in.token()).value());
    InputMetadata metadata;
    in.expect("source");
    metadata.source_id = decode(in.token());
    in.expect("profile");
    metadata.profile_id = decode(in.token());
    metadata.profile_revision = decode(in.token());
    in.expect("main-source");
    auto main_source = decode(in.token());
    in.expect("parameters");
    const auto parameter_count = in.count();
    for (std::size_t i = 0; i < parameter_count; ++i) {
        auto key = decode(in.token());
        auto value = decode(in.token());
        metadata.parameters.emplace_back(std::move(key), std::move(value));
    }
    in.expect("populations");
    std::vector<ColorPopulation> populations;
    const auto population_count = in.count();
    for (std::size_t i = 0; i < population_count; ++i) {
        const auto color = Argb::parse(in.token());
        const auto count = in.number();
        if (count > static_cast<std::uint64_t>(java_max))
            throw std::out_of_range("population outside nonnegative Java int range");
        populations.push_back({color, static_cast<std::int64_t>(count)});
    }
    in.expect("main");
    std::vector<Argb> main;
    const auto main_count = in.count();
    for (std::size_t i = 0; i < main_count; ++i) main.push_back(Argb::parse(in.token()));
    in.expect("end");
    in.finish();
    if (construction == "precalculated") {
        if (main.empty() || main.size() > 3 || main_source != "explicit-colors")
            throw std::invalid_argument("invalid precalculated record");
        auto result = from_precalculated(main[0], main.size() > 1 ? std::optional(main[1]) : std::nullopt,
                                        main.size() > 2 ? std::optional(main[2]) : std::nullopt,
                                        hints, std::move(metadata));
        if (result.all_colors() != populations)
            throw std::invalid_argument("inconsistent precalculated distribution");
        return result;
    }
    return from_quantized_result(std::move(populations), std::move(main), hints,
                                 std::move(metadata), std::move(main_source));
}
} // namespace monet
