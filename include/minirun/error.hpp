#pragma once

#include <cerrno>
#include <string>
#include <system_error>

namespace minirun {

struct Error {
    int code;
    std::string message;
    std::string where;

    static Error from_errno(
        std::string where,
        int error_number = errno
    ) {
        return {
            error_number,
            std::error_code(
                error_number,
                std::generic_category()
            ).message(),
            std::move(where)
        };
    }
};

}