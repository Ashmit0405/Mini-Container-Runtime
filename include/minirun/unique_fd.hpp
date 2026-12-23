
#pragma once

#include <unistd.h>

#include <utility>

namespace minirun {

class UniqueFd {
public:
    // Default: no descriptor owned.
    UniqueFd() noexcept = default;

    // Take ownership of an existing descriptor.
    explicit UniqueFd(int fd) noexcept
        : fd_(fd) {}

    // Close the owned descriptor automatically.
    ~UniqueFd() noexcept {
        reset();
    }

    // File descriptors must have unique ownership.
    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;

    /* Transfer ownership when moving, as an alternative for copying as copying would lead to bugs where one object when copied to another, then their fd's would also point to the same memory.
     * This is can bugs in cases where we once destroy an object then it closes its descriptor but the same will not be true for its copy as when it goes for closing the descriptor then it finds nothing.
    */
    UniqueFd(UniqueFd&& other) noexcept
        : fd_(other.release()) {}

    UniqueFd& operator=(UniqueFd&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }

        return *this;
    }

    // Get the underlying descriptor without transferring ownership.
    [[nodiscard]]
    int get() const noexcept {
        return fd_;
    }

    // Check whether we own a valid descriptor.
    [[nodiscard]]
    explicit operator bool() const noexcept {
        return fd_ >= 0;
    }

    // Relinquish ownership without closing.
    [[nodiscard]]
    int release() noexcept {
        int old_fd = fd_;
        fd_ = -1;
        return old_fd;
    }

    // Close the current descriptor and optionally take another.
    void reset(int new_fd = -1) noexcept {
        if (fd_ != new_fd) {
            if (fd_ >= 0) {
                // Do not retry close() after EINTR on Linux:
                // the descriptor number may already have been reused.
                ::close(fd_);
            }

            fd_ = new_fd;
        }
    }

private:
    int fd_ = -1;
};

}  // namespace minirun
