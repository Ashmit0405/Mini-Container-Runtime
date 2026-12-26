#pragma once

#include <string>

#include "minirun/result.hpp"

namespace minirun {

Result<void> make_mounts_private();
Result<void> bind_mount_rootfs(const std::string& rootfs);
Result<void> pivot_rootfs(const std::string& rootfs);
Result<void> mount_procfs();
Result<void> mount_tmpfs(
    const std::string& target,
    const std::string& options
);
Result<void> mount_dev_tmpfs();
Result<void> bind_minimal_device_nodes();
Result<void> detach_old_root();
Result<void> mount_dev_shm();
Result<void> mount_dev_pts();

}