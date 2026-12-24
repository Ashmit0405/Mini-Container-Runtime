#include "minirun/cli.hpp"

#include <utility>

namespace minirun {

Result<CliOptions> parse_cli(
    const std::vector<std::string>& args
) {
    CliOptions options;

    if (args.empty()) {
        options.show_help = true;
        return Result<CliOptions>::success(std::move(options));
    }

    const std::string& first = args[0];

    if (first == "--help" || first == "-h") {
        options.show_help = true;
        return Result<CliOptions>::success(std::move(options));
    }

    if (first == "--version" || first == "-V") {
        options.show_version = true;
        return Result<CliOptions>::success(std::move(options));
    }

    options.command = first;

    for (std::size_t i = 1; i < args.size(); ++i) {
        options.arguments.push_back(args[i]);
    }

    return Result<CliOptions>::success(std::move(options));
}

} // namespace minirun