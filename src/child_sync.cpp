
#include "minirun/child_sync.hpp"

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>

namespace minirun {

namespace {

bool write_signal(int fd, char signal, Error& error) {
    while (true) {
        ssize_t n = send(fd, &signal, 1, MSG_NOSIGNAL);

        if (n == 1) {
            return true;
        }

        if (n < 0 && errno == EINTR) {
            continue;
        }

        error = Error{
            n < 0 ? errno : EIO,
            "Failed to write synchronization signal",
            "write_signal"
        };

        return false;
    }
}

bool read_signal(int fd, char expected, Error& error) {
    char received{};

    while (true) {
        ssize_t n = recv(fd, &received, 1, 0);

        if (n == 1) {
            if (received == expected) {
                return true;
            }

            error = Error{
                EPROTO,
                "Unexpected synchronization signal",
                "read_signal"
            };

            return false;
        }

        if (n < 0 && errno == EINTR) {
            continue;
        }

        error = Error{
            n < 0 ? errno : EPIPE,
            "Failed to read synchronization signal",
            "read_signal"
        };

        return false;
    }
}

} // namespace

bool ChildSync::create(ChildSync& sync, Error& error) {
    int ready_pipe[2] = {-1, -1};
    int go_pipe[2] = {-1, -1};

    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC,
               0, ready_pipe) < 0) {
        error = Error::from_errno("socketpair READY");
        return false;
    }

    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC,
                0, go_pipe) < 0) {
        int saved_errno = errno;

        close(ready_pipe[0]);
        close(ready_pipe[1]);

        errno = saved_errno;
        error = Error::from_errno("socketpair GO");
        return false;
    }

    sync.ready_read_.reset(ready_pipe[0]);
    sync.ready_write_.reset(ready_pipe[1]);

    sync.go_read_.reset(go_pipe[0]);
    sync.go_write_.reset(go_pipe[1]);

    return true;
}

bool ChildSync::child_wait_for_go(Error& error) {
    // Child doesn't need these ends.
    ready_read_.reset();
    go_write_.reset();

    // Notify parent.
    if (!write_signal(ready_write_.get(), 'R', error)) {
        return false;
    }

    ready_write_.reset();

    // Wait for parent permission.
    if (!read_signal(go_read_.get(), 'G', error)) {
        return false;
    }

    go_read_.reset();

    return true;
}

bool ChildSync::parent_wait_ready(Error& error) {
    // Parent doesn't need these ends.
    ready_write_.reset();
    go_read_.reset();

    if (!read_signal(ready_read_.get(), 'R', error)) {
        return false;
    }

    ready_read_.reset();

    return true;
}

bool ChildSync::parent_signal_go(Error& error) {
    if (!write_signal(go_write_.get(), 'G', error)) {
        return false;
    }

    go_write_.reset();

    return true;
}

} // namespace minirun
