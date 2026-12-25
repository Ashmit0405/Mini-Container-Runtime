#pragma once

#include "minirun/error.hpp"
#include "minirun/unique_fd.hpp"

namespace minirun {

class ChildSync {
private:
    UniqueFd ready_read_;
    UniqueFd ready_write_;

    UniqueFd go_read_;
    UniqueFd go_write_;

public:
    ChildSync() = default;

    ChildSync(const ChildSync&) = delete;
    ChildSync& operator=(const ChildSync&) = delete;

    // Create both synchronization pipes.
    static bool create(ChildSync& sync, Error& error);

    // Called by child process.
    bool child_wait_for_go(Error& error);

    // Called by parent process.
    bool parent_wait_ready(Error& error);
    bool parent_signal_go(Error& error);
};

} // namespace minirun