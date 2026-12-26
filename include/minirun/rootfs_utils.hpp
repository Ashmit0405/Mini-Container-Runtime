#pragma once

#include <string>

#include "minirun/result.hpp"

namespace minirun {

Result<void> prepare_rootfs_layout(const std::string& rootfs);

}