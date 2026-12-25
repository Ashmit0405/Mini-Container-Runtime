
#pragma once

#include "minirun/container_config.hpp"
#include "minirun/result.hpp"

namespace minirun {

// Function executed inside the newly created child process.
// The returned integer becomes the child's exit code.
using ChildEntry = int (*)(void*);

class ContainerLauncher {
public:
    // Creates an isolated child, configures UID/GID mappings,
    // executes child_entry, and waits for its completion.
    //
    // Returns the child's exit code on success.
    // Returns an Error if process creation or setup fails.
    static Result<int> run(
        const ContainerConfig& config,
        ChildEntry child_entry,
        void* child_context = nullptr
    );
};

} // namespace minirun
