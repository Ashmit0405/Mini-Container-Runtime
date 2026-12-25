
#include <cerrno>
#include <cstdio>
#include <set>
#include <string>

#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

#include <ifaddrs.h>
#include <net/if.h>

constexpr size_t STACK_SIZE = 1024 * 1024;

struct ChildArgs {
    int ready_fd;
    int go_fd;
    key_t shm_key;
    const char* mount_dir;
};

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
            perror("write");
            close(fd);
            return false;
        }

        if (n == 0) {
            close(fd);
            return false;
        }

        written += static_cast<size_t>(n);
    }

    close(fd);
    return true;
}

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

        if (n == 0) {
            close(fd);
            return false;
        }

        written += static_cast<size_t>(n);
    }

    close(fd);
    return true;
}

void print_interfaces() {
    struct ifaddrs* interfaces = nullptr;

    if (getifaddrs(&interfaces) < 0) {
        perror("getifaddrs");
        return;
    }

    std::set<std::string> printed;

    printf("\nNetwork interfaces inside child:\n");

    for (auto* current = interfaces;
         current != nullptr;
         current = current->ifa_next) {

        if (!current->ifa_name) continue;

        std::string name = current->ifa_name;

        if (printed.insert(name).second) {
            printf("  %s\n", name.c_str());
        }
    }

    freeifaddrs(interfaces);
}

int child_function(void* arg) {
    auto* args = static_cast<ChildArgs*>(arg);

    // 1. Notify parent that all namespaces were created.
    char ready = 'R';

    if (write(args->ready_fd, &ready, 1) != 1) {
        return 1;
    }

    close(args->ready_fd);

    // 2. Wait for UID/GID mappings.
    char go;

    if (read(args->go_fd, &go, 1) != 1) {
        close(args->go_fd);
        return 1;
    }

    close(args->go_fd);

    printf("\n========== CHILD ENVIRONMENT ==========\n");

    // 3. User namespace verification.
    printf("UID: %u\n", getuid());
    printf("GID: %u\n", getgid());

    // 4. PID namespace verification.
    printf("PID inside namespace: %d\n", getpid());

    // 5. UTS namespace verification.
    const char* hostname = "minirun-container";

    if (sethostname(hostname, std::string(hostname).size()) < 0) {
        perror("sethostname");
        return 1;
    }

    char current_hostname[256] = {};

    if (gethostname(current_hostname,
                    sizeof(current_hostname)) < 0) {
        perror("gethostname");
        return 1;
    }

    printf("Hostname: %s\n", current_hostname);

    // 6. Mount namespace verification.
    if (mount(nullptr, "/", nullptr,
              MS_REC | MS_PRIVATE, nullptr) < 0) {
        perror("mount propagation");
        return 1;
    }

    if (mount("tmpfs", args->mount_dir, "tmpfs",
              MS_NOSUID | MS_NODEV, "size=1m") < 0) {
        perror("mount tmpfs");
        return 1;
    }

    std::string marker =
        std::string(args->mount_dir) + "/inside.txt";

    if (!create_file(marker, "Created inside container\n")) {
        return 1;
    }

    printf("Mount namespace: tmpfs mounted successfully\n");

    // 7. Network namespace verification.
    print_interfaces();

    // 8. IPC namespace verification.
    errno = 0;

    int shmid = shmget(args->shm_key, 1, 0600);

    if (shmid >= 0) {
        printf("FAIL: Host shared memory is visible\n");
        return 1;
    }

    if (errno != ENOENT) {
        perror("shmget");
        return 1;
    }

    printf("IPC namespace: Host shared memory is invisible\n");

    // 9. Cgroup namespace verification.
    int cgroup_fd = open(
        "/proc/self/cgroup",
        O_RDONLY | O_CLOEXEC
    );

    if (cgroup_fd < 0) {
        perror("open /proc/self/cgroup");
        return 1;
    }

    char buffer[512];
    ssize_t n;

    printf("Cgroup namespace view:\n");

    while ((n = read(cgroup_fd, buffer, sizeof(buffer))) > 0) {
        if (write(STDOUT_FILENO, buffer,
                  static_cast<size_t>(n)) < 0) {
            perror("write stdout");
            close(cgroup_fd);
            return 1;
        }
    }

    close(cgroup_fd);

    if (n < 0) {
        perror("read cgroup");
        return 1;
    }

    printf("\nAll child namespace checks completed.\n");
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

    char original_hostname[256] = {};

    if (gethostname(original_hostname,
                    sizeof(original_hostname)) < 0) {
        perror("gethostname");
        return 1;
    }

    printf("Host hostname: %s\n", original_hostname);

    std::string mount_dir = "/tmp/minirun-all-test";
    std::string marker = mount_dir + "/inside.txt";

    if (mkdir(mount_dir.c_str(), 0755) < 0 &&
        errno != EEXIST) {
        perror("mkdir");
        return 1;
    }

    unlink(marker.c_str());

    key_t key = static_cast<key_t>(
        0x4D520000 | (getpid() & 0xFFFF)
    );

    // Create shared memory in the host IPC namespace.
    int host_shmid = shmget(
        key,
        4096,
        IPC_CREAT | IPC_EXCL | 0600
    );

    if (host_shmid < 0) {
        perror("host shmget");
        return 1;
    }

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
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

    ChildArgs args{
        ready_pipe[1],
        go_pipe[0],
        key,
        mount_dir.c_str()
    };

    void* stack_top =
        static_cast<char*>(stack) + STACK_SIZE;

    // Create all seven namespaces in one operation.
    int flags =
        CLONE_NEWUSER |
        CLONE_NEWPID |
        CLONE_NEWNS |
        CLONE_NEWUTS |
        CLONE_NEWNET |
        CLONE_NEWIPC |
        CLONE_NEWCGROUP |
        SIGCHLD;

    pid_t pid = clone(
        child_function,
        stack_top,
        flags,
        &args
    );

    if (pid < 0) {
        perror("clone");
        munmap(stack, STACK_SIZE);
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

    printf("Child PID in host namespace: %d\n", pid);

    close(ready_pipe[1]);
    close(go_pipe[0]);

    char ready;

    if (read(ready_pipe[0], &ready, 1) != 1) {
        fprintf(stderr, "Child failed to start\n");
        close(ready_pipe[0]);
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        munmap(stack, STACK_SIZE);
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

    close(ready_pipe[0]);

    std::string child_path = "/proc/" + std::to_string(pid);

    // Configure identity mappings.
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
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

    printf("Parent configured UID/GID mappings.\n");

    char go = 'G';

    if (write(go_pipe[1], &go, 1) != 1) {
        perror("signal child");
        close(go_pipe[1]);
        waitpid(pid, nullptr, 0);
        munmap(stack, STACK_SIZE);
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

    close(go_pipe[1]);

    int status = 0;

    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        munmap(stack, STACK_SIZE);
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

    bool child_ok =
        WIFEXITED(status) && WEXITSTATUS(status) == 0;

    // Verify that the host hostname was not changed.
    char hostname_after[256] = {};

    if (gethostname(hostname_after,
                    sizeof(hostname_after)) < 0) {
        perror("gethostname");
        child_ok = false;
    }

    bool hostname_ok =
        std::string(original_hostname) ==
        std::string(hostname_after);

    printf("\n========== PARENT VERIFICATION ==========\n");

    printf("Host hostname unchanged: %s\n",
           hostname_ok ? "YES" : "NO");

    // Verify that child mount is invisible to parent.
    bool mount_isolated = false;

    if (access(marker.c_str(), F_OK) < 0 &&
        errno == ENOENT) {
        mount_isolated = true;
    }

    printf("Child mount invisible to parent: %s\n",
           mount_isolated ? "YES" : "NO");

    // Clean up host shared memory.
    bool shm_cleanup =
        shmctl(host_shmid, IPC_RMID, nullptr) == 0;

    if (!shm_cleanup) {
        perror("shmctl");
    }

    munmap(stack, STACK_SIZE);

    if (child_ok && hostname_ok &&
        mount_isolated && shm_cleanup) {
        printf("\nSUCCESS: Combined namespace experiment passed.\n");
        return 0;
    }

    printf("\nFAIL: One or more namespace checks failed.\n");
    return 1;
}
