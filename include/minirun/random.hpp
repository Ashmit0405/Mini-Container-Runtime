#pragma once

#include "minirun/result.hpp"

#include <cstddef>
#include <string>

namespace minirun {

Result<std::string> random_hex(std::size_t byte_count);

} // namespace minirun