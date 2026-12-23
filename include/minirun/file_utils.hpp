#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "minirun/result.hpp"

namespace minirun {

Result<std::string> read_file(
    const std::string& path,
    std::size_t max_bytes = 1024 * 1024
);

Result<void> write_file(
    const std::string& path,
    std::string_view content
);

Result<void> write_file_atomic(
    const std::string& path,
    std::string_view content,
    unsigned int mode = 0644
);

} // namespace minirun