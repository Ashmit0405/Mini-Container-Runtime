#include "minirun/check.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace minirun;

void test_environment_checks_return_results() {
    auto results = run_environment_checks();

    assert(!results.empty());
}

void test_check_results_have_names() {
    auto results = run_environment_checks();

    for (const auto& result : results) {
        assert(!result.name.empty());
    }
}

void test_check_results_have_valid_status() {
    auto results = run_environment_checks();

    for (const auto& result : results) {
        assert(
            result.status == CheckStatus::OK ||
            result.status == CheckStatus::WARNING ||
            result.status == CheckStatus::FAILED
        );
    }
}

void test_kernel_check_exists() {
    auto results = run_environment_checks();

    bool found = false;

    for (const auto& result : results) {
        if (result.name == "Linux kernel") {
            found = true;
            break;
        }
    }

    assert(found);
}

void test_cgroup_check_exists() {
    auto results = run_environment_checks();

    bool found = false;

    for (const auto& result : results) {
        if (result.name == "cgroup v2") {
            found = true;
            break;
        }
    }

    assert(found);
}

int main() {
    test_environment_checks_return_results();
    test_check_results_have_names();
    test_check_results_have_valid_status();
    test_kernel_check_exists();
    test_cgroup_check_exists();
}