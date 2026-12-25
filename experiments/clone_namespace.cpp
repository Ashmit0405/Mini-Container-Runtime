
#include <cerrno>
#include <cstdio>
#include <string>
#include <sys/mount.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

constexpr size_t STACK_SIZE = 1024 * 1024;

struct ChildArgs {
    int ready_fd;
    int go_fd;
    const char* mount_dir;
};

bool create_file(const std::string& path,
                 const std::string& content) {
    int fd = open(
        path.c_str(),
        O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
        0644
    );

    if (fd < 0) {
        perror(("create " + path).c_str());
        return false;
    }

    size_t written = 0;

    while (written < content.size()) {
        ssize_t n = write(
            fd,
            content.data() + written,
            content.size() - written
        );

        if (n < 0) {
            if (errno == EINTR) continue;

            perror("write");
            close(fd);
            return false;
        }

        written += static_cast<size_t>(n);
    }

    close(fd);
    return true;
}

bool write_file(const std::string& path,
                const std::string& value) {
    int fd = open(path.c_str(), O_WRONLY | O_CLOEXEC);

    if (fd < 0) {
        perror(("open " + path).c_str());
        return false;
    }

    size_t written = 0;

    while (written < value.size()) {
        ssize_t n = write(
            fd,
            value.data() + written,
            value.size() - written
        );

        if (n < 0) {
            if (errno == EINTR) continue;
            perror(("write " + path).c_str());
            close(fd);
            return false;
        }

        written += static_cast<size_t>(n);
    }

    close(fd);
    return true;
}

int child_function(void* arg) {
    auto* args = static_cast<ChildArgs*>(arg);

    // Tell parent that the child has started.
    char ready = 'R';

    if (write(args->ready_fd, &ready, 1) != 1) {
        return 1;
    }

    close(args->ready_fd);

    // Wait until parent configures UID/GID mappings.
    char go;

    if (read(args->go_fd, &go, 1) != 1) {
        close(args->go_fd);
        return 1;
    }

    close(args->go_fd);

    // Make mount propagation private.
    if (mount(nullptr, "/", nullptr,
            MS_REC | MS_PRIVATE, nullptr) < 0) {
        perror("mount propagation");
        return 1;
    }

    // Mount a temporary filesystem.
    if (mount("tmpfs", args->mount_dir, "tmpfs",
            MS_NOSUID | MS_NODEV, "size=1m") < 0) {
        perror("mount tmpfs");
        return 1;
    }

    printf("Successfully mounted tmpfs inside child namespace\n");

    // Create a file inside the new filesystem.
    std::string marker =
        std::string(args->mount_dir) + "/inside.txt";

    if (!create_file(marker, "Created inside mount namespace\n")) {
        return 1;
    }

    printf("Created inside.txt inside child namespace\n");

    printf("Child running inside a new user namespace\n");
    printf("UID: %u\n", getuid());
    printf("GID: %u\n", getgid());
    printf("PID inside: %u\n", getpid());
    fflush(stdout);

    return 0;
}

int main() {
    int ready_pipe[2];
    int go_pipe[2];

    if (pipe(ready_pipe) < 0 || pipe(go_pipe) < 0) {
        perror("pipe");
        return 1;
    }

    uid_t host_uid = getuid();
    gid_t host_gid = getgid();

    // Allocate a separate stack for the child.
    void* stack = mmap(
        nullptr,
        STACK_SIZE,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK,
        -1,
        0
    );

    if (stack == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    const char* mount_dir = "/tmp/minirun-mount-test";

    if (mkdir(mount_dir, 0755) < 0 && errno != EEXIST) {
        perror("mkdir");
        return 1;
    }

    std::string marker =
        std::string(mount_dir) + "/inside.txt";

    unlink(marker.c_str());

    ChildArgs args{
        ready_pipe[1],
        go_pipe[0],
        mount_dir
    };

    // clone() expects the top of the stack on downward-growing
    // architectures such as x86_64.
    void* stack_top =
        static_cast<char*>(stack) + STACK_SIZE;

    pid_t pid = clone(
        child_function,
        stack_top,
        CLONE_NEWUSER | SIGCHLD | CLONE_NEWPID | CLONE_NEWNS,
        &args
    );
    printf("PID seen from the host namespace: %u\n",pid);
    if (pid < 0) {
        perror("clone");
        munmap(stack, STACK_SIZE);
        return 1;
    }

    // Parent closes its unused pipe ends.
    close(ready_pipe[1]);
    close(go_pipe[0]);

    char ready;

    if (read(ready_pipe[0], &ready, 1) != 1) {
        fprintf(stderr, "Child failed to start\n");
        close(ready_pipe[0]);
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        munmap(stack, STACK_SIZE);
        return 1;
    }

    close(ready_pipe[0]);

    std::string child_path = "/proc/" + std::to_string(pid);

    // Configure mappings from the parent.
    bool success =
        write_file(child_path + "/setgroups", "deny") &&
        write_file(
            child_path + "/uid_map",
            "0 " + std::to_string(host_uid) + " 1"
        ) &&
        write_file(
            child_path + "/gid_map",
            "0 " + std::to_string(host_gid) + " 1"
        );

    if (!success) {
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        munmap(stack, STACK_SIZE);
        return 1;
    }

    printf("Parent configured UID/GID mappings.\n");

    char go = 'G';

    if (write(go_pipe[1], &go, 1) != 1) {
        perror("signal child");
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        munmap(stack, STACK_SIZE);
        return 1;
    }

    close(go_pipe[1]);

    int status = 0;

    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        munmap(stack, STACK_SIZE);
        return 1;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        if (access(marker.c_str(), F_OK) == 0) {
            printf("FAIL: Parent can see child's inside.txt\n");
            return 1;
        }

        if (errno == ENOENT) {
            printf("SUCCESS: Parent cannot see child's inside.txt\n");
        } else {
            perror("access marker");
            return 1;
        }
    } else {
        printf("FAIL: Child did not complete successfully\n");
        return 1;
    }
    munmap(stack, STACK_SIZE);

    if (WIFEXITED(status)) {
        printf("Child exit status: %d\n", WEXITSTATUS(status));
        return WEXITSTATUS(status);
    }

    return 1;
}
