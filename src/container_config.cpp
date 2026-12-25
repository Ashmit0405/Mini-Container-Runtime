
#include "minirun/container_config.hpp"

#include <sched.h>
namespace minirun {

int NamespaceConfig::clone_flags() const noexcept {
    int flags = 0;

    if (user)    flags |= CLONE_NEWUSER;
    if (pid)     flags |= CLONE_NEWPID;
    if (mount)   flags |= CLONE_NEWNS;
    if (uts)     flags |= CLONE_NEWUTS;
    if (network) flags |= CLONE_NEWNET;
    if (ipc)     flags |= CLONE_NEWIPC;
    if (cgroup)  flags |= CLONE_NEWCGROUP;

    return flags;
}

std::optional<std::string>
ContainerConfig::validation_error() const {

    if (hostname.empty()) {
        return "Hostname cannot be empty";
    }

    if (hostname.size() > 64) {
        return "Hostname cannot exceed 64 characters";
    }

    if (rootfs.empty()) {
        return "Root filesystem path cannot be empty";
    }

    if (command.empty()) {
        return "Container command cannot be empty";
    }

    if (command[0].empty()) {
        return "Container executable cannot be empty";
    }

    return std::nullopt;
}

} // namespace minirun
