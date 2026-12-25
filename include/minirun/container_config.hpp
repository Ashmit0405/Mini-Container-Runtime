
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace minirun {

struct NamespaceConfig {
    bool user = true;
    bool pid = true;
    bool mount = true;
    bool uts = true;
    bool network = true;
    bool ipc = true;
    bool cgroup = true;

    // Returns namespace flags for clone().
    // SIGCHLD is deliberately excluded.
    int clone_flags() const noexcept;
};

struct ContainerConfig {
    std::string hostname = "minirun";
    std::string rootfs;
    std::vector<std::string> command;

    NamespaceConfig namespaces;

    // Returns an error message if configuration is invalid.
    // Returns nullopt if everything is valid.
    std::optional<std::string> validation_error() const;
};

} // namespace minirun
