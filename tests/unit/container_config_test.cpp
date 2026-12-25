
#include "minirun/container_config.hpp"

#include <cassert>
#include <sched.h>

int main() {
    // Test default namespace flags.
    minirun::NamespaceConfig namespaces;

    int flags = namespaces.clone_flags();

    assert(flags & CLONE_NEWUSER);
    assert(flags & CLONE_NEWPID);
    assert(flags & CLONE_NEWNS);
    assert(flags & CLONE_NEWUTS);
    assert(flags & CLONE_NEWNET);
    assert(flags & CLONE_NEWIPC);
    assert(flags & CLONE_NEWCGROUP);

    // Test disabling selected namespaces.
    namespaces.network = false;
    namespaces.ipc = false;

    flags = namespaces.clone_flags();

    assert(!(flags & CLONE_NEWNET));
    assert(!(flags & CLONE_NEWIPC));
    assert(flags & CLONE_NEWUSER);

    // Test valid configuration.
    minirun::ContainerConfig config;

    config.hostname = "web-server";
    config.rootfs = "/tmp/rootfs";
    config.command = {"/bin/sh"};

    assert(!config.validation_error().has_value());

    // Test empty hostname.
    config.hostname = "";

    assert(config.validation_error().has_value());

    // Test empty rootfs.
    config.hostname = "web-server";
    config.rootfs = "";

    assert(config.validation_error().has_value());

    // Test empty command.
    config.rootfs = "/tmp/rootfs";
    config.command.clear();

    assert(config.validation_error().has_value());

    // Test empty executable.
    config.command = {""};

    assert(config.validation_error().has_value());

    return 0;
}
