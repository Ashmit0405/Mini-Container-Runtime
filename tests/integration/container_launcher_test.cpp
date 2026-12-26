#include "minirun/container_config.hpp"
#include "minirun/container_launcher.hpp"
#include "minirun/mount_utils.hpp"
#include "minirun/rootfs_utils.hpp"
#include "minirun/file_utils.hpp"

#include <filesystem>
#include <string>
#include <cstdlib>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <iostream>
#include <cstdio>
#include <sys/mount.h>

namespace fs = std::filesystem;

namespace {
    int verify_child(void* context) {
        if (getuid() != 0) {
            return 90;
        }

        if (getpid() != 1) {
            return 91;
        }

        auto private_result = minirun::make_mounts_private();

        if (!private_result) {
            return 92;
        }

        auto* rootfs = static_cast<std::string*>(context);

        if (rootfs == nullptr) {
            return 93;
        }

        auto bind_result = minirun::bind_mount_rootfs(*rootfs);

        if (!bind_result) {
            return 94;
        }

        std::cerr << "Rootfs: " << *rootfs << '\n';

        std::cerr << "Mount information before pivot_root:\n";

        auto mounts = minirun::read_file("/proc/self/mountinfo");
        if (mounts) {
            std::cerr << mounts.value() << '\n';
        } else {
            std::cerr << "Could not read mountinfo\n";
        }

        auto pivot_result = minirun::pivot_rootfs(*rootfs);

        if (!pivot_result) {
            return 95;
        }

        // The test rootfs is empty, so this host file must not be visible.
        if (access("/etc/passwd", F_OK) == 0) {
            return 97;
        }

        auto proc_result = minirun::mount_procfs();
        if (!proc_result) {
            return 98;
        }

        // PID 1 must be visible inside the container's procfs.
        if (access("/proc/1/status", R_OK) != 0) {
            return 99;
        }

        // The current process must be visible too.
        if (access("/proc/self/status", R_OK) != 0) {
            return 100;
        }

        // Mount a memory-backed filesystem at /tmp.
        auto tmp_result = minirun::mount_tmpfs(
            "/tmp",
            "size=64m,mode=1777"
        );

        if (!tmp_result) {
            return 101;
        }

        // Verify directory permissions.
        struct stat tmp_status {};

        if (stat("/tmp", &tmp_status) < 0) {
            return 102;
        }

        if (!S_ISDIR(tmp_status.st_mode)) {
            return 103;
        }

        if ((tmp_status.st_mode & 07777) != 01777) {
            return 104;
        }

        // Verify that we can create a temporary file.
        char temp_file[] = "/tmp/minirun-test-XXXXXX";

        int fd = mkstemp(temp_file);

        if (fd < 0) {
            return 105;
        }

        close(fd);
        unlink(temp_file);

        auto dev_result = minirun::mount_dev_tmpfs();

        if (!dev_result) {
            return 106;
        }

        // Bind essential existing character devices.
        auto nodes_result = minirun::bind_minimal_device_nodes();
        if (!nodes_result) {
            const auto& error = nodes_result.error();

            write(
                STDERR_FILENO,
                error.message.c_str(),
                error.message.size()
            );

            write(STDERR_FILENO, "\n", 1);

            char code_buffer[64];

            int length = snprintf(
                code_buffer,
                sizeof(code_buffer),
                "Error code: %d\n",
                error.code
            );

            if (length > 0) {
                write(STDERR_FILENO, code_buffer, length);
            }

            write(
                STDERR_FILENO,
                error.where.c_str(),
                error.where.size()
            );

            write(STDERR_FILENO, "\n", 1);

            return 107;
        }

        int null_fd=open("/dev/null",O_WRONLY);

        if(null_fd<0){
            return 108;
        }

        const char data[]="discard this";
        if(write(null_fd,data,sizeof(data))!=sizeof(data)){
            close(null_fd);
            return 109;
        }
        close(null_fd);

        int zero_fd=open("/dev/zero",O_RDONLY);

        if(zero_fd<0){
            return 110;
        }

        char buffer[16];

        if(read(zero_fd,buffer,sizeof(buffer))!=sizeof(buffer)){
            close(zero_fd);
            return 111;
        }
        close(zero_fd);

        for(char byte: buffer){
            if(byte!=0) return 112;
        }

        auto detach_result = minirun::detach_old_root();

        if (!detach_result) {
            std::cerr << "detach_old_root failed: "
                    << detach_result.error().message << '\n';
            return 113;
        }

        if (access("/.old_root", F_OK) == 0) {
            return 114;
        }

        auto shm_result = minirun::mount_dev_shm();

        if (!shm_result) {
            return 115;
        }

        auto pts_result = minirun::mount_dev_pts();

        if (!pts_result) {
            std::cerr << "mount_dev_pts failed: "
                    << pts_result.error().message << '\n';
            return 116;
        }

        struct stat ptmx_status {};

        if (lstat("/dev/ptmx", &ptmx_status) < 0) {
            return 117;
        }

        if (!S_ISLNK(ptmx_status.st_mode)) {
            return 118;
        }

        // Allocate a new pseudo-terminal master.
        int master_fd = posix_openpt(
            O_RDWR | O_NOCTTY | O_CLOEXEC
        );

        if (master_fd < 0) {
            return 119;
        }

        // Set permissions on the corresponding slave.
        if (grantpt(master_fd) < 0) {
            close(master_fd);
            return 120;
        }

        // Unlock the slave so it can be opened.
        if (unlockpt(master_fd) < 0) {
            close(master_fd);
            return 121;
        }

        // Get the slave device path.
        char slave_path[128];

        if (ptsname_r(master_fd, slave_path, sizeof(slave_path)) != 0) {
            close(master_fd);
            return 122;
        }

        // Open the slave.
        int slave_fd = open(
            slave_path,
            O_RDWR | O_NOCTTY | O_CLOEXEC
        );

        if (slave_fd < 0) {
            close(master_fd);
            return 123;
        }

        // Both ends were successfully allocated.
        close(slave_fd);
        close(master_fd);

        struct stat busybox_status {};

        if (stat("/bin/busybox", &busybox_status) < 0) {
            return 124;
        }

        if (!S_ISREG(busybox_status.st_mode)) {
            return 125;
        }

        if (access("/bin/busybox", X_OK) != 0) {
            return 126;
        }

        return 23;
    }
}
int main() {
    char template_path[] = "/tmp/minirun-launcher-XXXXXX";

    char* created = mkdtemp(template_path);

    if (created == nullptr) {
        return 1;
    }

    std::string rootfs(created);

    auto prepare_result = minirun::prepare_rootfs_layout(rootfs);

    if (!prepare_result) {
        fs::remove_all(rootfs);
        return 2;
    }

    // Copy the statically linked BusyBox binary into the container rootfs.
    const std::string busybox_source = "/usr/bin/busybox";
    const std::string busybox_target = rootfs + "/bin/busybox";

    try {
        fs::copy_file(
            busybox_source,
            busybox_target,
            fs::copy_options::overwrite_existing
        );

        fs::permissions(
            busybox_target,
            fs::perms::owner_exec |
            fs::perms::owner_read |
            fs::perms::owner_write |
            fs::perms::group_exec |
            fs::perms::group_read |
            fs::perms::others_exec |
            fs::perms::others_read
        );
    }
    catch (const fs::filesystem_error& e) {
        std::cerr << "Failed to prepare BusyBox: "
                << e.what() << '\n';

        fs::remove_all(rootfs);
        return 5;
    }

    minirun::ContainerConfig config;

    config.hostname = "launcher-test";
    config.rootfs = rootfs;
    config.command = {"/bin/true"};

    config.namespaces.mount = true;
    config.namespaces.cgroup = false;

    auto result = minirun::ContainerLauncher::run(
        config,
        verify_child,
        &rootfs
    );

    fs::remove_all(rootfs);

    if (!result) {
        return 3;
    }
    printf("Result: %d\n",result.value());
    return result.value() == 23 ? 0 : 4;
}