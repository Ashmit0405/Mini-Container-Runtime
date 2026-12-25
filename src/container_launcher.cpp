#include "minirun/container_launcher.hpp"
#include "minirun/child_sync.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <string>

#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace minirun {

namespace {

constexpr size_t CHILD_STACK_SIZE = 1024 * 1024;

class ChildStack {
private:
    void* base_ = MAP_FAILED;

public:
    ChildStack() {
        base_ = mmap(
            nullptr,
            CHILD_STACK_SIZE,
            PROT_READ | PROT_WRITE,
            MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK,
            -1,
            0
        );
    }

    ~ChildStack() {
        if (base_ != MAP_FAILED) {
            munmap(base_, CHILD_STACK_SIZE);
        }
    }

    ChildStack(const ChildStack&) = delete;
    ChildStack& operator=(const ChildStack&) = delete;

    bool valid() const noexcept {
        return base_ != MAP_FAILED;
    }

    void* top() const noexcept {
        if (!valid()) {
            return nullptr;
        }

        return static_cast<char*>(base_) + CHILD_STACK_SIZE;
    }
};

struct ChildContext {
    ChildSync* sync;
    ChildEntry entry;
    void* user_context;
};

int child_trampoline(void* raw_context) {
    auto* context = static_cast<ChildContext*>(raw_context);

    Error error{};

    // Child must wait until parent configures its identity mappings.
    if (!context->sync->child_wait_for_go(error)) {
        constexpr char message[] =
            "minirun: child synchronization failed\n";

        write(STDERR_FILENO, message, sizeof(message) - 1);
        return 125;
    }

    // Execute the caller-provided child setup function.
    return context->entry(context->user_context);
}

bool write_proc_file(
    const std::string& path,
    const std::string& content,
    Error& error
) {
    int fd = open(path.c_str(), O_WRONLY | O_CLOEXEC);

    if (fd < 0) {
        error = Error::from_errno("open " + path);
        return false;
    }

    size_t written = 0;

    while (written < content.size()) {
        ssize_t n = write(
            fd,
            content.data() + written,
            content.size() - written
        );

        if (n < 0 && errno == EINTR) {
            continue;
        }

        if (n <= 0) {
            int saved_errno = n < 0 ? errno : EIO;
            close(fd);

            error = Error{
                saved_errno,
                "Failed to write process mapping",
                path
            };

            return false;
        }

        written += static_cast<size_t>(n);
    }

    if (close(fd) < 0) {
        error = Error::from_errno("close " + path);
        return false;
    }

    return true;
}

bool configure_uid_gid_maps(
    pid_t child_pid,
    uid_t host_uid,
    gid_t host_gid,
    Error& error
) {
    const std::string proc_path =
        "/proc/" + std::to_string(child_pid);

    // An unprivileged user must disable setgroups before gid_map.
    if (!write_proc_file(
            proc_path + "/setgroups",
            "deny",
            error)) {
        return false;
    }

    const std::string uid_mapping =
        "0 " + std::to_string(host_uid) + " 1\n";

    if (!write_proc_file(
            proc_path + "/uid_map",
            uid_mapping,
            error)) {
        return false;
    }

    const std::string gid_mapping =
        "0 " + std::to_string(host_gid) + " 1\n";

    if (!write_proc_file(
            proc_path + "/gid_map",
            gid_mapping,
            error)) {
        return false;
    }

    return true;
}

void terminate_and_reap(pid_t pid) {
    if (kill(pid, SIGKILL) < 0 && errno != ESRCH) {
        // Preserve the original setup error.
    }

    int status = 0;

    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) {
            continue;
        }

        break;
    }
}

bool wait_for_child(pid_t pid, int& status, Error& error) {
    while (true) {
        pid_t result = waitpid(pid, &status, 0);

        if (result == pid) {
            return true;
        }

        if (result < 0 && errno == EINTR) {
            continue;
        }

        error = Error::from_errno("waitpid");
        return false;
    }
}

} // namespace

Result<int> ContainerLauncher::run(
    const ContainerConfig& config,
    ChildEntry child_entry,
    void* child_context
) {
    if (child_entry == nullptr) {
        return Result<int>:: failure(
            Error{
                EINVAL,
                "Child entry function cannot be null",
                "ContainerLauncher::run"
            }
        );
    }

    // Cgroup namespace creation is deferred until cgroup placement
    // is implemented.
    if (config.namespaces.cgroup) {
        return Result<int>:: failure( 
            Error{
                EOPNOTSUPP,
                "Cgroup namespace is not yet supported by ContainerLauncher",
                "ContainerLauncher::run"
            }
        );
    }

    ChildStack stack;

    if (!stack.valid()) {
        return Result<int>:: failure(
            Error::from_errno("mmap child stack")
        );
    }

    ChildSync sync;
    Error error{};

    if (!ChildSync::create(sync, error)) {
        return Result<int>::failure(error);
    }

    ChildContext context{
        &sync,
        child_entry,
        child_context
    };

    const int flags =
        config.namespaces.clone_flags() | SIGCHLD;

    const uid_t host_uid = getuid();
    const gid_t host_gid = getgid();

    pid_t child_pid = clone(
        child_trampoline,
        stack.top(),
        flags,
        &context
    );

    if (child_pid < 0) {
        return Result<int>:: failure(
            Error::from_errno("clone")
        );
    }

    // Wait until child has entered its namespaces and is blocked.
    if (!sync.parent_wait_ready(error)) {
        terminate_and_reap(child_pid);
        return Result<int>::failure(error);
    }

    // Configure mappings only when a new user namespace exists.
    if (config.namespaces.user) {
        if (!configure_uid_gid_maps(
                child_pid,
                host_uid,
                host_gid,
                error)) {
            terminate_and_reap(child_pid);
            return Result<int>::failure(error);
        }
    }

    // Allow child to continue.
    if (!sync.parent_signal_go(error)) {
        terminate_and_reap(child_pid);
        return Result<int>::failure(error);
    }

    int status = 0;

    if (!wait_for_child(child_pid, status, error)) {
        return Result<int>::failure(error);
    }

    if (WIFEXITED(status)) {
        return Result<int>::success(WEXITSTATUS(status));
    }

    if (WIFSIGNALED(status)) {
        return Result<int>::success(128 + WTERMSIG(status));
    }

    return Result<int>:: failure( 
        Error{
            ECHILD,
            "Child terminated in an unexpected state",
            "ContainerLauncher::run"
        }
    );
}

} // namespace minirun
