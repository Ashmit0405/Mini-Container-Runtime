
#include <cerrno>
#include <cstdio>
#include <string>

#include <fcntl.h>
#include <sched.h>
#include <sys/wait.h>
#include <unistd.h>

bool write_file(const std::string& path, const std::string& value) {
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

std::string read_file(const std::string& path) {
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);

    if (fd < 0) {
        perror(("open " + path).c_str());
        return {};
    }

    std::string result;
    char buffer[256];

    while (true) {
        ssize_t n = read(fd, buffer, sizeof(buffer));

        if (n < 0) {
            if (errno == EINTR) continue;
            perror(("read " + path).c_str());
            close(fd);
            return {};
        }

        if (n == 0) break;

        result.append(buffer, static_cast<size_t>(n));
    }

    close(fd);
    return result;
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

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        // Child
        close(ready_pipe[0]);
        close(go_pipe[1]);

        if (unshare(CLONE_NEWUSER) < 0) {
            perror("unshare");
            _exit(1);
        }

        // Tell parent that namespace creation succeeded.
        char ready = 'R';
        if (write(ready_pipe[1], &ready, 1) != 1) {
            _exit(1);
        }

        close(ready_pipe[1]);

        // Wait until parent configures UID/GID mappings.
        char go;
        if (read(go_pipe[0], &go, 1) != 1) {
            _exit(1);
        }

        close(go_pipe[0]);

        printf("Inside user namespace:\n");
        printf("UID: %u\n", getuid());
        printf("GID: %u\n", getgid());
        fflush(stdout);

        _exit(0);
    }

    // Parent
    close(ready_pipe[1]);
    close(go_pipe[0]);

    char ready;
    if (read(ready_pipe[0], &ready, 1) != 1) {
        fprintf(stderr, "Child failed to create user namespace\n");
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        return 1;
    }

    close(ready_pipe[0]);

    std::string child_path = "/proc/" + std::to_string(pid);

    // setgroups must be disabled before writing gid_map
    // for an unprivileged user namespace.
    if (!write_file(child_path + "/setgroups", "deny")) {
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        return 1;
    }

    std::string uid_mapping =
        "0 " + std::to_string(host_uid) + " 1";

    std::string gid_mapping =
        "0 " + std::to_string(host_gid) + " 1";

    if (!write_file(child_path + "/uid_map", uid_mapping)) {
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        return 1;
    }

    if (!write_file(child_path + "/gid_map", gid_mapping)) {
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        return 1;
    }
    printf("\n--- Kernel namespace mappings ---\n");

    printf("uid_map:\n%s",
        read_file(child_path + "/uid_map").c_str());

    printf("gid_map:\n%s",
        read_file(child_path + "/gid_map").c_str());

    printf("setgroups:\n%s",
        read_file(child_path + "/setgroups").c_str());
    printf("Parent configured UID/GID mappings.\n");

    // Allow child to continue.
    char go = 'G';
    if (write(go_pipe[1], &go, 1) != 1) {
        perror("signal child");
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        return 1;
    }

    close(go_pipe[1]);

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }

    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
