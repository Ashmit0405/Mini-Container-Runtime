#include "minirun/cli.hpp"
#include "minirun/version.hpp"
#include "minirun/check.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

void print_help() {
    std::cout <<
        "minirun - A lightweight Linux container runtime\n\n"
        "Usage:\n"
        "  minirun [OPTIONS] COMMAND [ARGS...]\n\n"
        "Global options:\n"
        "  -h, --help       Show this help message\n"
        "  -V, --version    Show version information\n\n"
        "Commands:\n"
        "  check             Check runtime environment\n"
        "  run               Create and run a container\n"
        "  list              List containers\n"
        "  stop              Stop a container\n"
        "  remove            Remove a container\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::vector<std::string> args;

    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    auto parsed = minirun::parse_cli(args);

    if (!parsed) {
        std::cerr << "Error: " << parsed.error().message << '\n';
        return 1;
    }

    const auto& options = parsed.value();

    if (options.show_help) {
        print_help();
        return 0;
    }

    if (options.show_version) {
        std::cout << "minirun " << minirun::version() << '\n';
        return 0;
    }

    if (options.command == "check") {
        auto results = minirun::run_environment_checks();

        minirun::print_check_results(results);

        for (const auto& result : results) {
            if (result.status == minirun::CheckStatus::FAILED) {
                return 1;
            }
        }

        return 0;
    }
    std::cerr << "Error: Unknown command: "
              << options.command << '\n';

    std::cerr << "Run 'minirun --help' for usage information.\n";

    return 2;
}