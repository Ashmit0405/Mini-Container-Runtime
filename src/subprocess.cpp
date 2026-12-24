#include "minirun/subprocess.hpp"
#include "minirun/unique_fd.hpp"

#include <array>
#include <cerrno>
#include <csignal>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace minirun { 

Result<SubprocessResult> Subprocess::run(
    const std::vector<std::string>& argv
) {
    if (argv.empty() || argv[0].empty()) {
        return Result<SubprocessResult>::failure(
            Error{EINVAL, "Empty command", "Subprocess::run"}
        );
    }

    for (const auto& arg : argv) {
        if (arg.find('\0') != std::string::npos) {
            return Result<SubprocessResult>::failure(
                Error{EINVAL, "Argument contains null byte", "Subprocess::run"}
            );
        }
    }

    // Prepare argv for execvp before fork().
    std::vector<char*> args;
    args.reserve(argv.size() + 1);

    for (const auto& arg : argv) {
        args.push_back(const_cast<char*>(arg.c_str()));
    }

    args.push_back(nullptr);

    // Create stdout and stderr pipes.
    int stdout_pipe[2];
    int stderr_pipe[2];

    if (pipe2(stdout_pipe, O_CLOEXEC) < 0) {
        return Result<SubprocessResult>::failure(
            Error::from_errno("pipe2 stdout")
        );
    }

    UniqueFd stdout_read(stdout_pipe[0]);
    UniqueFd stdout_write(stdout_pipe[1]);

    if (pipe2(stderr_pipe, O_CLOEXEC) < 0) {
        return Result<SubprocessResult>::failure(
            Error::from_errno("pipe2 stderr")
        );
    }

    UniqueFd stderr_read(stderr_pipe[0]);
    UniqueFd stderr_write(stderr_pipe[1]);

    // Create child process.
    pid_t pid = fork();

    if (pid < 0) {
        return Result<SubprocessResult>::failure(
            Error::from_errno("fork")
        );
    }

    if (pid == 0) {
        // CHILD PROCESS

        stdout_read.reset();
        stderr_read.reset();

        if (dup2(stdout_write.get(), STDOUT_FILENO) < 0) {
            _exit(126);
        }

        if (dup2(stderr_write.get(), STDERR_FILENO) < 0) {
            _exit(126);
        }

        stdout_write.reset();
        stderr_write.reset();

        execvp(args[0], args.data());

        // Reached only if execvp fails.
        const int exec_error = errno;

        const char message[] = "minirun: execvp failed\n";
        (void)write(STDERR_FILENO, message, sizeof(message) - 1);

        _exit(exec_error == ENOENT ? 127 : 126);
    }

    // PARENT PROCESS

    stdout_write.reset();
    stderr_write.reset();

    SubprocessResult result{};

    std::array<pollfd, 2> fds{{
        {stdout_read.get(), POLLIN | POLLHUP, 0},
        {stderr_read.get(), POLLIN | POLLHUP, 0}
    }};

    std::array<char, 4096> buffer{};

    while (fds[0].fd >= 0 || fds[1].fd >= 0) {
        int poll_result = poll(fds.data(), fds.size(), -1);

        if (poll_result < 0) {
            if (errno == EINTR) {
                continue;
            }

            const int error = errno;
            (void)kill(pid, SIGKILL);

            while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {
            }

            return Result<SubprocessResult>::failure(
                Error::from_errno("poll", error)
            );
        }

        for (std::size_t i = 0; i < fds.size(); ++i) {
            if (fds[i].fd < 0 || fds[i].revents == 0) {
                continue;
            }

            ssize_t bytes = read(
                fds[i].fd,
                buffer.data(),
                buffer.size()
            );

            if (bytes < 0) {
                if (errno == EINTR) {
                    continue;
                }

                const int error = errno;
                (void)kill(pid, SIGKILL);

                while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {
                }

                return Result<SubprocessResult>::failure(
                    Error::from_errno("read subprocess pipe", error)
                );
            }

            if (bytes == 0) {
                // EOF: child closed this output stream.
                if (i == 0) {
                    stdout_read.reset();
                } else {
                    stderr_read.reset();
                }

                fds[i].fd = -1;
                continue;
            }

            if (i == 0) {
                result.stdout_output.append(
                    buffer.data(),
                    static_cast<std::size_t>(bytes)
                );
            } else {
                result.stderr_output.append(
                    buffer.data(),
                    static_cast<std::size_t>(bytes)
                );
            }
        }
    }

    // Collect child exit status.
    int status = 0;
    pid_t wait_result;

    do {
        wait_result = waitpid(pid, &status, 0);
    } while (wait_result < 0 && errno == EINTR);

    if (wait_result < 0) {
        return Result<SubprocessResult>::failure(
            Error::from_errno("waitpid")
        );
    }

    if (WIFEXITED(status)) {
        result.exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        result.exit_code = 128 + WTERMSIG(status);
    } else {
        result.exit_code = -1;
    }

    return Result<SubprocessResult>::success(std::move(result));
}

} // namespace minirun