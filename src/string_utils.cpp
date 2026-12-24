#include "minirun/string_utils.hpp"

#include <charconv>
#include <cerrno>
#include <cstdint>
#include <limits>
#include <system_error>

namespace minirun {

std::vector<std::string> split(
    std::string_view input,
    char delimiter
) {
    std::vector<std::string> tokens;

    std::size_t start = 0;

    while (true) {
        std::size_t pos = input.find(delimiter, start);

        if (pos == std::string_view::npos) {
            tokens.emplace_back(input.substr(start));
            break;
        }

        tokens.emplace_back(input.substr(start, pos - start));
        start = pos + 1;
    }

    return tokens;
}

Result<std::uint64_t> parse_size(std::string_view input) {
    if (input.empty()) {
        return Result<std::uint64_t>::failure(
            Error{EINVAL, "Size cannot be empty", "parse_size"}
        );
    }

    std::uint64_t multiplier = 1;

    char suffix = input.back();

    if (suffix < '0' || suffix > '9') {
        switch (suffix) {
            case 'B':
            case 'b':
                multiplier = 1;
                break;
            case 'K':
            case 'k':
                multiplier = 1024ULL;
                break;
            case 'M':
            case 'm':
                multiplier = 1024ULL * 1024;
                break;
            case 'G':
            case 'g':
                multiplier = 1024ULL * 1024 * 1024;
                break;
            case 'T':
            case 't':
                multiplier = 1024ULL * 1024 * 1024 * 1024;
                break;
            default:
                return Result<std::uint64_t>::failure(
                    Error{EINVAL, "Invalid size suffix", "parse_size"}
                );
        }

        input.remove_suffix(1);
    }

    if (input.empty()) {
        return Result<std::uint64_t>::failure(
            Error{EINVAL, "Missing numeric value", "parse_size"}
        );
    }

    std::uint64_t value = 0;

    auto [ptr, ec] = std::from_chars(
        input.data(),
        input.data() + input.size(),
        value
    );

    if (ec == std::errc::result_out_of_range) {
        return Result<std::uint64_t>::failure(
            Error{ERANGE, "Size value is too large", "parse_size"}
        );
    }

    if (ec != std::errc{} || ptr != input.data() + input.size()) {
        return Result<std::uint64_t>::failure(
            Error{EINVAL, "Invalid numeric size", "parse_size"}
        );
    }

    if (value > std::numeric_limits<std::uint64_t>::max() / multiplier) {
        return Result<std::uint64_t>::failure(
            Error{ERANGE, "Size multiplication overflow", "parse_size"}
        );
    }

    return Result<std::uint64_t>::success(value * multiplier);
}

} // namespace minirun