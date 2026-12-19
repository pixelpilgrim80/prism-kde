#include <monet/engine.h>
#include <charconv>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const auto text = std::string_view(argv[1]);
    std::uint32_t argb{};
    const auto parsed = std::from_chars(text.data(), text.data()+text.size(), argb, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data()+text.size() || argb>>24 != 255) return 2;
    const auto result = monet::engine::generate_from_seed(argb);
    if (result.seed_argb != argb || result.light.size()!=67 || result.dark.size()!=67 ||
        result.effective_spec!=monet::engine::Spec::v2025) return 3;
    std::cout << "67+67, spec 2025\n";
}
