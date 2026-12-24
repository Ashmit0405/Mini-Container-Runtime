#include "minirun/subprocess.hpp"

#include <cassert>
#include <string>

using namespace minirun;

void test_echo() {
    auto result = Subprocess::run({
        "/usr/bin/echo",
        "Hello from minirun"
    });

    assert(result.has_value());
    assert(result.value().exit_code == 0);
    assert(result.value().stdout_output == "Hello from minirun\n");
    assert(result.value().stderr_output.empty());
}

void test_stderr() {
    auto result = Subprocess::run({
        "/bin/sh",
        "-c",
        "echo error-message >&2"
    });

    assert(result.has_value());
    assert(result.value().exit_code == 0);
    assert(result.value().stderr_output == "error-message\n");
}

void test_nonzero_exit() {
    auto result = Subprocess::run({
        "/bin/sh",
        "-c",
        "exit 42"
    });

    assert(result.has_value());
    assert(result.value().exit_code == 42);
}

void test_invalid_command() {
    auto result = Subprocess::run({
        "/this/program/does/not/exist"
    });

    assert(result.has_value());
    assert(result.value().exit_code == 127);
}

void test_empty_command() {
    auto result = Subprocess::run({});

    assert(!result.has_value());
}

void test_large_output() {
    auto result = Subprocess::run({
        "/usr/bin/python3",
        "-c",
        "import sys; sys.stdout.write('A'*1000000); "
        "sys.stderr.write('B'*1000000)"
    });

    assert(result.has_value());
    assert(result.value().exit_code == 0);

    assert(result.value().stdout_output.size() == 1000000);
    assert(result.value().stderr_output.size() == 1000000);
}

int main() {
    test_echo();
    test_stderr();
    test_nonzero_exit();
    test_invalid_command();
    test_empty_command();
    test_large_output();
}