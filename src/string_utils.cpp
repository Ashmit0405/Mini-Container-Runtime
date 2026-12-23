#include "minirun/string_utils.hpp"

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

} // namespace minirun