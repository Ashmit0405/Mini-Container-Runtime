#include <cerrno>
#include <cstdio>
#include <string>

#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>

constexpr size_t STACK_SIZE = 1024 * 1024;

struct ChildArgs {
    int ready_fd;
    int go_fd;
    key_t shm_key;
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

int child_function(void* arg) {
    auto* args = static_cast<ChildArgs*>(arg);

    // Notify parent that child has started.
    char ready = 'R';

    if (write(args->ready_fd, &ready, 1) != 1) {
        return 1;
    }

    close(args->ready_fd);

    // Wait for parent to configure UID/GID mappings.
    char go;

    if (read(args->go_fd, &go, 1) != 1) {
        close(args->go_fd);
        return 1;
    }

    close(args->go_fd);

    printf("Child entered its new IPC namespace.\n");

    // Try to access the shared-memory segment
    // created by the parent in the host IPC namespace.
    int shmid = shmget(args->shm_key, 1, 0600);

    if (shmid >= 0) {
        printf("FAIL: Child can access host shared memory!\n");
        return 1;
    }

    if (errno == ENOENT) {
        printf("SUCCESS: Host shared-memory segment is invisible.\n");
        return 0;
    }

    perror("shmget in child");
    return 1;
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

    // Create a key based on this process ID.
    key_t key = static_cast<key_t>(
        0x4D520000 | (getpid() & 0xFFFF)
    );

    // Create shared memory in the HOST IPC namespace.
    int host_shmid = shmget(
        key,
        4096,
        IPC_CREAT | IPC_EXCL | 0600
    );

    if (host_shmid < 0) {
        perror("shmget in parent");
        return 1;
    }

    printf("Parent created shared-memory segment.\n");
    printf("Shared-memory ID: %d\n", host_shmid);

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
        key
    };

    void* stack_top =
        static_cast<char*>(stack) + STACK_SIZE;

    pid_t pid = clone(
        child_function,
        stack_top,
        CLONE_NEWUSER | CLONE_NEWIPC | SIGCHLD,
        &args
    );

    if (pid < 0) {
        perror("clone");
        munmap(stack, STACK_SIZE);
        shmctl(host_shmid, IPC_RMID, nullptr);
        return 1;
    }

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

    // Remove the shared-memory segment from the host.
    if (shmctl(host_shmid, IPC_RMID, nullptr) < 0) {
        perror("shmctl IPC_RMID");
        munmap(stack, STACK_SIZE);
        return 1;
    }

    munmap(stack, STACK_SIZE);

    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        printf("SUCCESS: IPC namespace isolation verified.\n");
        return 0;
    }

    printf("FAIL: IPC namespace experiment failed.\n");
    return 1;
}