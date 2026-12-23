#include <cassert>

#include "minirun/error.hpp"
#include "minirun/result.hpp"

int main() {
    // Successful Result<int>.
    auto success = minirun::Result<int>::success(42);

    assert(success.has_value());
    assert(success.value() == 42);

    // Failed Result<int>.
    minirun::Error test_error{
        2,
        "No such file or directory",
        "open rootfs"
    };

    auto failure = minirun::Result<int>::failure(test_error);

    assert(!failure.has_value());
    assert(failure.error().code == 2);
    assert(failure.error().where == "open rootfs");

    // Successful Result<void>.
    auto void_success = minirun::Result<void>::success();

    assert(void_success.has_value());

    // Failed Result<void>.
    auto void_failure = minirun::Result<void>::failure(test_error);

    assert(!void_failure.has_value());

    return 0;
}