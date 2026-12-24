#include "minirun/cli.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace minirun;

void test_empty_arguments() {
    auto result = parse_cli({});

    assert(result.has_value());
    assert(result.value().show_help);
    assert(!result.value().show_version);
}

void test_long_help() {
    auto result = parse_cli({"--help"});

    assert(result.has_value());
    assert(result.value().show_help);
}

void test_short_help() {
    auto result = parse_cli({"-h"});

    assert(result.has_value());
    assert(result.value().show_help);
}

void test_long_version() {
    auto result = parse_cli({"--version"});

    assert(result.has_value());
    assert(result.value().show_version);
}

void test_short_version() {
    auto result = parse_cli({"-V"});

    assert(result.has_value());
    assert(result.value().show_version);
}

void test_normal_command() {
    auto result = parse_cli({"check"});

    assert(result.has_value());
    assert(result.value().command == "check");
    assert(result.value().arguments.empty());
}

void test_command_with_arguments() {
    auto result = parse_cli({
        "run", "--memory", "512m", "/bin/sh"
    });

    assert(result.has_value());

    assert(result.value().command == "run");

    assert((result.value().arguments ==
        std::vector<std::string>{
            "--memory", "512m", "/bin/sh"
        }));
}

void test_unknown_command_preserved() {
    auto result = parse_cli({"unknown-command"});

    assert(result.has_value());
    assert(result.value().command == "unknown-command");
}

int main() {
    test_empty_arguments();
    test_long_help();
    test_short_help();
    test_long_version();
    test_short_version();
    test_normal_command();
    test_command_with_arguments();
    test_unknown_command_preserved();
}