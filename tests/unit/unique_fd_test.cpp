#include <cassert>
#include <cerrno>
#include <fcntl.h>
#include <utility>
#include <unistd.h>

#include "minirun/unique_fd.hpp"

int main() {
    int raw_fd = open("/dev/null", O_RDONLY);
    assert(raw_fd >= 0);

    // Take ownership.
    minirun::UniqueFd first(raw_fd);

    assert(first);
    assert(first.get() == raw_fd);

    // Move ownership.
    minirun::UniqueFd second(std::move(first));

    assert(!first);
    assert(second);
    assert(second.get() == raw_fd);

    // Verify descriptor is still open.
    assert(fcntl(raw_fd, F_GETFD) != -1);

    // Release ownership.
    int released_fd = second.release();

    assert(released_fd == raw_fd);
    assert(!second);

    // Released descriptor remains open.
    assert(fcntl(released_fd, F_GETFD) != -1);

    assert(close(released_fd) == 0);

    errno = 0;
    assert(fcntl(released_fd, F_GETFD) == -1);
    assert(errno == EBADF);

    // Test automatic cleanup.
    int another_fd = open("/dev/null", O_RDONLY);
    assert(another_fd >= 0);

    {
        minirun::UniqueFd automatic_fd(another_fd);
        assert(automatic_fd);
    }

    errno = 0;
    assert(fcntl(another_fd, F_GETFD) == -1);
    assert(errno == EBADF);

    return 0;
}