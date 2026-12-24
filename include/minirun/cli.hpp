#pragma once

#include "minirun/result.hpp"

#include <string>
#include <vector>

namespace minirun {

struct CliOptions {
    bool show_help = false;
    bool show_version = false;

    std::string command;
    std::vector<std::string> arguments;
};

Result<CliOptions> parse_cli(
    const std::vector<std::string>& args
);

} // namespace minirun