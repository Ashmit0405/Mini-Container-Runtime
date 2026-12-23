#include "minirun/file_utils.hpp"
#include "minirun/unique_fd.hpp"

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <utility>
#include <cstdio>
#include <filesystem>
#include <sys/stat.h>
#include<vector>

namespace minirun {

Result<std::string> read_file(
    const std::string& path,
    std::size_t max_bytes
) {
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);

    if (fd == -1) {
        return Result<std::string>::failure(
            Error::from_errno("open " + path)
        );
    }

    UniqueFd file(fd);

    std::string content;
    char buffer[4096];

    while (true) {
        ssize_t bytes_read = read(
            file.get(),
            buffer,
            sizeof(buffer)
        );

        if (bytes_read == -1) {
            if (errno == EINTR) {
                continue;
            }

            return Result<std::string>::failure(
                Error::from_errno("read " + path)
            );
        }

        if (bytes_read == 0) {
            break;
        }

        if (static_cast<std::size_t>(bytes_read)
            > max_bytes - content.size()) {
            return Result<std::string>::failure(
                Error{
                    EFBIG,
                    "File exceeds maximum allowed size",
                    "read " + path
                }
            );
        }

        content.append(buffer, static_cast<std::size_t>(bytes_read));
    }

    return Result<std::string>::success(std::move(content));
}

Result<void> write_file(
    const std::string& path,
    std::string_view content
) {
    int fd = open(path.c_str(), O_WRONLY | O_CLOEXEC);

    if (fd == -1) {
        return Result<void>::failure(
            Error::from_errno("open " + path)
        );
    }

    UniqueFd file(fd);

    std::size_t total_written = 0;

    while (total_written < content.size()) {
        ssize_t bytes_written = write(
            file.get(),
            content.data() + total_written,
            content.size() - total_written
        );

        if (bytes_written == -1) {
            if (errno == EINTR) {
                continue;
            }

            return Result<void>::failure(
                Error::from_errno("write " + path)
            );
        }

        if (bytes_written == 0) {
            return Result<void>::failure(
                Error{
                    EIO,
                    "Write returned zero bytes",
                    "write " + path
                }
            );
        }

        total_written += static_cast<std::size_t>(bytes_written);
    }

    return Result<void>::success();
}

Result<void> write_file_atomic(
    const std::string& path,
    std::string_view content,
    unsigned int mode
){
    //Temporary filename in the destination directory
    std::string temp_path=path+".tmp.XXXXXX";

    // mkstemp creates the file with a unique name and mode 0600.
    std::vector<char> temp_name(
        temp_path.begin(),
        temp_path.end()
    );
    temp_name.push_back('\0');

    int fd=mkstemp(temp_name.data());

    if(fd==-1){
        return Result<void>::failure(
            Error::from_errno("mkstemp: "+path)
        );
    }
    temp_path=temp_name.data();
    UniqueFd temp_file(fd);

    // Ensure the temporary file is not inherited across exec().
    int flgs= fcntl(fd,F_GETFD);

    if(flgs==-1||fcntl(fd,F_SETFD,flgs|FD_CLOEXEC)==-1){
        Error error=Error::from_errno(
            "fcntl: "+temp_path
        );
        unlink(temp_path.c_str());
        return Result<void>::failure(error);
    }

    if(fchmod(fd,static_cast<mode_t>(mode))==-1){
        Error error= Error::from_errno(
            "fchmod: "+temp_path
        );
        unlink(temp_path.c_str());
        return Result<void>::failure(error);
    }

    //Write the total content
    std::size_t total_written = 0;
    while (total_written < content.size()) {
        ssize_t bytes_written = write(
            fd,
            content.data() + total_written,
            content.size() - total_written
        );

        if (bytes_written == -1) {
            if (errno == EINTR) {
                continue;
            }

            Error error = Error::from_errno(
                "write " + temp_path
            );
            unlink(temp_path.c_str());
            return Result<void>::failure(error);
        }

        if (bytes_written == 0) {
            unlink(temp_path.c_str());

            return Result<void>::failure(
                Error{
                    EIO,
                    "Write returned zero bytes",
                    "write " + temp_path
                }
            );
        }

        total_written += static_cast<std::size_t>(
            bytes_written
        );
    }

    // Flush the temporary file's data and metadata.
    if (fsync(fd) == -1) {
        Error error = Error::from_errno(
            "fsync " + temp_path
        );
        unlink(temp_path.c_str());
        return Result<void>::failure(error);
    }

    // Atomically replace the destination.
    if (::rename(temp_path.c_str(), path.c_str()) == -1) {
        Error error = Error::from_errno(
            "rename " + temp_path + " -> " + path
        );
        unlink(temp_path.c_str());
        return Result<void>::failure(error);
    }

    // The temporary filename no longer exists after rename.
    // Synchronize the parent directory to persist the rename.
    std::filesystem::path parent =
        std::filesystem::path(path).parent_path();

    if (parent.empty()) {
        parent = ".";
    }

    int dir_fd = open(
        parent.c_str(),
        O_RDONLY | O_DIRECTORY | O_CLOEXEC
    );

    if (dir_fd == -1) {
        return Result<void>::failure(
            Error::from_errno("open directory " + parent.string())
        );
    }

    UniqueFd directory(dir_fd);

    if (fsync(dir_fd) == -1) {
        return Result<void>::failure(
            Error::from_errno("fsync directory " + parent.string())
        );
    }

    return Result<void>::success();
}
} // namespace minirun