#pragma once

#include "minirun/result.hpp"

#include <string>
#include <vector>

namespace minirun {

struct SubprocessResult {
    int exit_code;
    std::string stdout_output;
    std::string stderr_output;
};

class Subprocess {
public:
    static Result<SubprocessResult> run(
        const std::vector<std::string>& argv
    );
};

} // namespace minirun