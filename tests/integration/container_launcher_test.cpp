
#include "minirun/container_config.hpp"
#include "minirun/container_launcher.hpp"

#include <unistd.h>

namespace {

int verify_child(void*) {
    // UID should be mapped to root inside the user namespace.
    if (getuid() != 0) {
        return 90;
    }

    // First process in a new PID namespace must be PID 1.
    if (getpid() != 1) {
        return 91;
    }

    return 23;
}

}

int main() {
    minirun::ContainerConfig config;

    config.hostname = "launcher-test";
    config.rootfs = "/tmp";
    config.command = {"/bin/true"};

    // Deferred until cgroup placement is implemented.
    config.namespaces.cgroup = false;

    auto result = minirun::ContainerLauncher::run(
        config,
        verify_child
    );

    if (!result) {
        return 1;
    }

    // A nonzero child exit code is still a successful launcher result.
    return result.value() == 23 ? 0 : 2;
}
