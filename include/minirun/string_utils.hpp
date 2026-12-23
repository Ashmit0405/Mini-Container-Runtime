#pragma once

#include "minirun/result.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace minirun {

std::vector<std::string> split(
    std::string_view input,
    char delimiter
);

Result<std::uint64_t> parse_size(
    std::string_view input
);

} // namespace minirun