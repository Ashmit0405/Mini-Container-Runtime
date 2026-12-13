#pragma once

#include <string_view>

namespace minirun {

[[nodiscard]] std::string_view version() noexcept;

}  // namespace minirun