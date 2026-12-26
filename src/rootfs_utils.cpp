#include "minirun/rootfs_utils.hpp"

#include "minirun/error.hpp"

#include <array>
#include <filesystem>
#include <string>
#include <cerrno>

namespace minirun {

namespace fs = std::filesystem;

Result<void> prepare_rootfs_layout(const std::string& rootfs) {
    if (rootfs.empty()) {
        return Result<void>::failure(Error{
            EINVAL,
            "Rootfs path cannot be empty",
            "prepare_rootfs_layout"
        });
    }

    fs::path root_path(rootfs);

    if (!root_path.is_absolute()) {
        return Result<void>::failure(Error{
            EINVAL,
            "Rootfs path must be absolute",
            "prepare_rootfs_layout"
        });
    }

    std::error_code ec;

    auto canonical_root = fs::canonical(root_path, ec);

    if (ec) {
        return Result<void>::failure(Error{
            ec.value(),
            "Unable to resolve rootfs path: " + ec.message(),
            "prepare_rootfs_layout"
        });
    }

    if (canonical_root == canonical_root.root_path()) {
        return Result<void>::failure(Error{
            EINVAL,
            "Host root cannot be used as container rootfs",
            "prepare_rootfs_layout"
        });
    }

    auto root_status = fs::symlink_status(root_path, ec);

    if (ec || fs::is_symlink(root_status) ||
        !fs::is_directory(root_status)) {
        return Result<void>::failure(Error{
            ec ? ec.value() : ENOTDIR,
            "Rootfs must be an existing directory, not a symlink",
            "prepare_rootfs_layout"
        });
    }

    const std::array<std::string, 10> directories = {
        "bin", "dev", "etc", "lib", "proc",
        "root", "run", "sys", "tmp", ".old_root"
    };

    for (const auto& directory : directories) {
        fs::path path = root_path / directory;

        ec.clear();
        auto status = fs::symlink_status(path, ec);

        if (!ec && fs::exists(status)) {
            if (fs::is_symlink(status) || !fs::is_directory(status)) {
                return Result<void>::failure(Error{
                    ENOTDIR,
                    "Invalid rootfs directory: " + path.string(),
                    "prepare_rootfs_layout"
                });
            }
        } else {
            ec.clear();

            if (!fs::create_directory(path, ec) || ec) {
                return Result<void>::failure(Error{
                    ec ? ec.value() : EIO,
                    "Unable to create directory: " + path.string(),
                    "prepare_rootfs_layout"
                });
            }
        }
    }

    // Linux convention: /tmp should be writable by all users.
    ec.clear();

    fs::permissions(
        root_path / "tmp",
        fs::perms::owner_all |
        fs::perms::group_all |
        fs::perms::others_all |
        fs::perms::sticky_bit,
        fs::perm_options::replace,
        ec
    );

    if (ec) {
        return Result<void>::failure(Error{
            ec.value(),
            "Unable to set permissions on rootfs/tmp: " + ec.message(),
            "prepare_rootfs_layout"
        });
    }

    return Result<void>::success();
}

}