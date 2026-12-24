#pragma once

#include <string>
#include <vector>

namespace minirun {

enum class CheckStatus {
    OK,
    WARNING,
    FAILED
};

struct CheckResult {
    std::string name;
    CheckStatus status;
    std::string message;
};

std::vector<CheckResult> run_environment_checks();

void print_check_results(
    const std::vector<CheckResult>& results
);

} // namespace minirun