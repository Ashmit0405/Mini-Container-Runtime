#include "minirun/check.hpp"
#include "minirun/file_utils.hpp"
#include "minirun/string_utils.hpp"
#include "minirun/subprocess.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sstream>
#include <sys/vfs.h>
#include <linux/magic.h>

namespace minirun {
namespace {
    CheckResult check_namespace_creation(
        const std::string& name,
        const std::vector<std::string>& arguments
    ) {
        auto result = Subprocess::run(arguments);

        if (!result) {
            return {
                name + " namespace creation",
                CheckStatus::WARNING,
                "Unable to execute namespace test: " +
                    result.error().message
            };
        }

        if (result.value().exit_code == 0) {
            return {
                name + " namespace creation",
                CheckStatus::OK,
                "Successfully created namespace"
            };
        }

        std::string message =
            "Namespace creation failed (exit code " +
            std::to_string(result.value().exit_code) + ")";

        if (!result.value().stderr_output.empty()) {
            message += ": " + result.value().stderr_output;
        }

        return {
            name + " namespace creation",
            CheckStatus::WARNING,
            message
        };
    }

} // namespace
std::vector<CheckResult> run_environment_checks() {
    std::vector<CheckResult> results;

    // 1. Check Linux kernel information.
    struct utsname system_info {};

    if (uname(&system_info) == 0) {
        results.push_back({
            "Linux kernel",
            CheckStatus::OK,
            std::string(system_info.sysname) + " " +
                system_info.release + " (" +
                system_info.machine + ")"
        });
    } else {
        results.push_back({
            "Linux kernel",
            CheckStatus::FAILED,
            "Unable to retrieve kernel information"
        });
    }

    // 2. Check namespace entries.
    const std::vector<std::string> namespaces = {
        "pid",
        "mnt",
        "net",
        "user",
        "ipc",
        "uts",
        "cgroup"
    };

    for (const auto& ns : namespaces) {
        const std::string path = "/proc/self/ns/" + ns;

        struct stat info {};

        if (stat(path.c_str(), &info) == 0) {
            results.push_back({
                ns + " namespace",
                CheckStatus::OK,
                "Namespace entry is visible"
            });
        } else {
            results.push_back({
                ns + " namespace",
                CheckStatus::WARNING,
                "Namespace entry is unavailable"
            });
        }
    }

    // 3. Check actual namespace creation capability.

    results.push_back(check_namespace_creation(
        "mount",
        {"unshare", "--mount", "--", "/usr/bin/true"}
    ));

    results.push_back(check_namespace_creation(
        "pid",
        {"unshare", "--pid", "--fork", "--", "/usr/bin/true"}
    ));

    results.push_back(check_namespace_creation(
        "network",
        {"unshare", "--net", "--", "/usr/bin/true"}
    ));

    results.push_back(check_namespace_creation(
        "user",
        {"unshare", "--user", "--map-root-user", "--", "/usr/bin/true"}
    ));

    results.push_back(check_namespace_creation(
        "uts",
        {"unshare", "--uts", "--", "/usr/bin/true"}
    ));

    results.push_back(check_namespace_creation(
        "ipc",
        {"unshare", "--ipc", "--", "/usr/bin/true"}
    ));

    // 4. Check whether cgroup v2 is mounted.
    const std::string cgroup_path = "/sys/fs/cgroup";

    struct statfs fs_info {};

    if (statfs(cgroup_path.c_str(), &fs_info) == 0 &&
        static_cast<unsigned long>(fs_info.f_type) ==
            static_cast<unsigned long>(CGROUP2_SUPER_MAGIC)) {

        results.push_back({
            "cgroup v2",
            CheckStatus::OK,
            "Unified cgroup v2 filesystem detected"
        });

        // 5. Read available controllers.
        auto controllers_result = read_file(
            cgroup_path + "/cgroup.controllers"
        );

        if (controllers_result) {
            std::istringstream stream(controllers_result.value());

            std::vector<std::string> controllers;
            std::string controller;

            while (stream >> controller) {
                controllers.push_back(controller);
            }

            const std::vector<std::string> required = {
                "memory",
                "cpu",
                "pids"
            };

            for (const auto& controller : required) {
                const bool available = std::find(
                    controllers.begin(),
                    controllers.end(),
                    controller
                ) != controllers.end();

                results.push_back({
                    controller + " controller",
                    available ? CheckStatus::OK : CheckStatus::WARNING,
                    available
                        ? "Controller available"
                        : "Controller unavailable"
                });
            }
        } else {
            results.push_back({
                "cgroup controllers",
                CheckStatus::WARNING,
                "Unable to read cgroup.controllers"
            });
        }

    } else {
        results.push_back({
            "cgroup v2",
            CheckStatus::FAILED,
            "cgroup v2 filesystem not detected at /sys/fs/cgroup"
        });
    }
    return results;
}

void print_check_results(
    const std::vector<CheckResult>& results
) {
    std::cout << "\nminirun environment check\n\n";

    for (const auto& result : results) {
        std::string status;

        switch (result.status) {
            case CheckStatus::OK:
                status = "[OK]";
                break;

            case CheckStatus::WARNING:
                status = "[WARN]";
                break;

            case CheckStatus::FAILED:
                status = "[FAIL]";
                break;
        }

        std::cout << status << " "
                  << result.name << ": "
                  << result.message << '\n';
    }

    std::cout << "\nEnvironment checks completed.\n";
}

} // namespace minirun