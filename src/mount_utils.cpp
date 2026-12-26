#include "minirun/mount_utils.hpp"
#include "minirun/error.hpp"

#include <cerrno>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <string>
#include <sys/sysmacros.h>
#include <array>
#include <fcntl.h>

namespace minirun {
    Result<void> bind_mount_rootfs(const std::string& rootfs) {
        if (rootfs.empty() || rootfs.front() != '/') {
            return Result<void>::failure(Error{
                EINVAL,
                "Rootfs path must be absolute",
                "bind_mount_rootfs"
            });
        }

        struct stat st {};

        if (stat(rootfs.c_str(), &st) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat rootfs")
            );
        }

        if (!S_ISDIR(st.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "Rootfs must be a directory",
                "bind_mount_rootfs"
            });
        }

        if (rootfs == "/") {
            return Result<void>::failure(Error{
                EINVAL,
                "Cannot bind mount host root as container rootfs",
                "bind_mount_rootfs"
            });
        }

        if (mount(
                rootfs.c_str(),
                rootfs.c_str(),
                nullptr,
                MS_BIND | MS_REC,
                nullptr
            ) < 0) {
            return Result<void>::failure(
                Error::from_errno("bind mount rootfs")
            );
        }

        return Result<void>::success();
    }

    Result<void> make_mounts_private() {
        if (mount(
                nullptr,
                "/",
                nullptr,
                MS_REC | MS_PRIVATE,
                nullptr
            ) < 0) {

            return Result<void>::failure(
                Error::from_errno("make mount propagation private")
            );
        }

        return Result<void>::success();
    }

    
    Result<void> pivot_rootfs(const std::string& rootfs) {
        if (rootfs.empty() || rootfs.front() != '/' || rootfs == "/") {
            return Result<void>::failure(Error{
                EINVAL,
                "Invalid container rootfs path",
                "pivot_rootfs"
            });
        }

        const std::string put_old = rootfs + "/.old_root";

        struct stat root_status {};
        struct stat old_status {};

        if (stat(rootfs.c_str(), &root_status) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat new root")
            );
        }

        if (!S_ISDIR(root_status.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "New root must be a directory",
                "pivot_rootfs"
            });
        }

        if (stat(put_old.c_str(), &old_status) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat old root directory")
            );
        }

        if (!S_ISDIR(old_status.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "Old root destination must be a directory",
                "pivot_rootfs"
            });
        }

        // Move the old root to rootfs/.old_root
        // and make rootfs the new filesystem root.
        if (syscall(
                SYS_pivot_root,
                rootfs.c_str(),
                put_old.c_str()
            ) < 0) {

            return Result<void>::failure(
                Error::from_errno("pivot_root")
            );
        }

        // Change working directory to the new root.
        if (chdir("/") < 0) {
            return Result<void>::failure(
                Error::from_errno("chdir after pivot_root")
            );
        }

        return Result<void>::success();
    }

    Result<void> mount_procfs() {
        struct stat st {};

        if (stat("/proc", &st) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat /proc")
            );
        }

        if (!S_ISDIR(st.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "/proc must be a directory",
                "mount_procfs"
            });
        }

        if (mount(
                "proc",
                "/proc",
                "proc",
                MS_NOSUID | MS_NODEV | MS_NOEXEC,
                nullptr
            ) < 0) {
            return Result<void>::failure(
                Error::from_errno("mount procfs")
            );
        }

        return Result<void>::success();
    }

    Result<void> mount_tmpfs(
        const std::string& target,
        const std::string& options
    ) {
        if (target.empty() || target.front() != '/') {
            return Result<void>::failure(Error{
                EINVAL,
                "Tmpfs target must be an absolute path",
                "mount_tmpfs"
            });
        }

        struct stat st {};

        if (stat(target.c_str(), &st) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat tmpfs target")
            );
        }

        if (!S_ISDIR(st.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "Tmpfs target must be a directory",
                "mount_tmpfs"
            });
        }

        if (mount(
                "tmpfs",
                target.c_str(),
                "tmpfs",
                MS_NOSUID | MS_NODEV,
                options.empty() ? nullptr : options.c_str()
            ) < 0) {
            return Result<void>::failure(
                Error::from_errno("mount tmpfs at " + target)
            );
        }

        return Result<void>::success();
    }

    Result<void> mount_dev_tmpfs() {
        struct stat st {};

        if (stat("/dev", &st) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat /dev")
            );
        }

        if (!S_ISDIR(st.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "/dev must be a directory",
                "mount_dev_tmpfs"
            });
        }

        if (mount(
                "tmpfs",
                "/dev",
                "tmpfs",
                MS_NOSUID,
                "size=16m,mode=755"
            ) < 0) {
            return Result<void>::failure(
                Error::from_errno("mount tmpfs at /dev")
            );
        }

        return Result<void>::success();
    }

    Result<void> bind_minimal_device_nodes() {
        constexpr std::array<const char*, 5> devices = {
            "null",
            "zero",
            "full",
            "random",
            "urandom"
        };

        for (const char* name : devices) {
            const std::string source =
                std::string("/.old_root/dev/") + name;

            const std::string target =
                std::string("/dev/") + name;

            // Verify that the host source is a character device.
            struct stat source_status {};

            if (lstat(source.c_str(), &source_status) < 0) {
                return Result<void>::failure(
                    Error::from_errno("lstat " + source)
                );
            }

            if (!S_ISCHR(source_status.st_mode)) {
                return Result<void>::failure(Error{
                    ENODEV,
                    "Source is not a character device: " + source,
                    "bind_minimal_device_nodes"
                });
            }

            // Create an ordinary placeholder file in the fresh /dev tmpfs.
            int fd = open(
                target.c_str(),
                O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC,
                0600
            );

            if (fd < 0) {
                return Result<void>::failure(
                    Error::from_errno("create device placeholder " + target)
                );
            }

            if (close(fd) < 0) {
                return Result<void>::failure(
                    Error::from_errno("close device placeholder " + target)
                );
            }

            // Bind-mount the existing host device onto the placeholder.
            if (mount(
                    source.c_str(),
                    target.c_str(),
                    nullptr,
                    MS_BIND,
                    nullptr
                ) < 0) {
                return Result<void>::failure(
                    Error::from_errno(std::string("bind mount device ")+ name)
                );
            }
        }

        if (mkdir("/dev/pts", 0755) < 0) {
            return Result<void>::failure(
                Error::from_errno("mkdir /dev/pts")
            );
        }

        if (mkdir("/dev/shm", 01777) < 0) {
            return Result<void>::failure(
                Error::from_errno("mkdir /dev/shm")
            );
        }

        return Result<void>::success();
    }

    Result<void> detach_old_root(){
        // Detach the previous root filesystem.
        if (umount2("/.old_root", MNT_DETACH) < 0) {
            return Result<void>::failure(
                Error::from_errno("detach old root")
            );
        }

        // Remove the now-unused directory.
        if (rmdir("/.old_root") < 0) {
            return Result<void>::failure(
                Error::from_errno("remove old root directory")
            );
        }

        return Result<void>::success();
    }

    Result<void> mount_dev_shm() {
        struct stat st {};

        if (stat("/dev/shm", &st) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat /dev/shm")
            );
        }

        if (!S_ISDIR(st.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "/dev/shm must be a directory",
                "mount_dev_shm"
            });
        }

        if (mount(
                "tmpfs",
                "/dev/shm",
                "tmpfs",
                MS_NOSUID | MS_NODEV,
                "size=64m,mode=1777"
            ) < 0) {
            return Result<void>::failure(
                Error::from_errno("mount tmpfs at /dev/shm")
            );
        }

        return Result<void>::success();
    }

    Result<void> mount_dev_pts() {
        struct stat st {};

        if (stat("/dev/pts", &st) < 0) {
            return Result<void>::failure(
                Error::from_errno("stat /dev/pts")
            );
        }

        if (!S_ISDIR(st.st_mode)) {
            return Result<void>::failure(Error{
                ENOTDIR,
                "/dev/pts must be a directory",
                "mount_dev_pts"
            });
        }

        if (mount(
                "devpts",
                "/dev/pts",
                "devpts",
                MS_NOSUID | MS_NOEXEC,
                "newinstance,ptmxmode=0666,mode=0620"
            ) < 0) {
            return Result<void>::failure(
                Error::from_errno("mount devpts")
            );
        }

        // Make /dev/ptmx point to this devpts instance.
        if (symlink("pts/ptmx", "/dev/ptmx") < 0) {
            return Result<void>::failure(
                Error::from_errno("create /dev/ptmx symlink")
            );
        }

        return Result<void>::success();
    }
}