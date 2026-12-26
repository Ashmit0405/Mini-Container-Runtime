#include "minirun/rootfs_utils.hpp"

#include <array>
#include <cassert>
#include <filesystem>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

int main() {
    char template_path[] = "/tmp/minirun-rootfs-XXXXXX";

    char* created = mkdtemp(template_path);
    assert(created != nullptr);

    std::string rootfs(created);

    // Prepare the directory structure.
    auto result = minirun::prepare_rootfs_layout(rootfs);
    assert(result.has_value());

    // Verify all expected directories.
    const std::array<std::string, 9> directories = {
        "bin", "dev", "etc", "lib", "proc",
        "root", "run", "sys", "tmp"
    };

    for (const auto& directory : directories) {
        assert(fs::is_directory(fs::path(rootfs) / directory));
    }

    // Reject relative paths.
    auto relative_result =
        minirun::prepare_rootfs_layout("relative/rootfs");

    assert(!relative_result.has_value());

    // Reject host root.
    auto host_root_result =
        minirun::prepare_rootfs_layout("/");

    assert(!host_root_result.has_value());

    // Clean up test directory.
    fs::remove_all(rootfs);

    return 0;
}