#include <cassert>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <sys/stat.h>
#include <iostream>

#include "minirun/file_utils.hpp"

std::string create_temp_file() {
    char path[] = "/tmp/minirun-test-XXXXXX";

    int fd = mkstemp(path);

    if (fd == -1) {
        std::abort();
    }

    close(fd);
    return path;
}

void test_read_file() {
    const std::string path = create_temp_file();

    {
        std::ofstream file(path);
        file << "Hello, Mini-Container!";
    }

    auto result = minirun::read_file(path);

    assert(result.has_value());
    assert(result.value() == "Hello, Mini-Container!");

    // Maximum-size limit.
    auto limited = minirun::read_file(path, 5);

    assert(!limited.has_value());
    assert(limited.error().code == EFBIG);

    // Missing file.
    auto missing = minirun::read_file(
        "/tmp/minirun-file-that-does-not-exist"
    );

    assert(!missing.has_value());
    assert(missing.error().code == ENOENT);

    // Empty file.
    const std::string empty_path = create_temp_file();

    auto empty = minirun::read_file(empty_path);

    assert(empty.has_value());
    assert(empty.value().empty());

    std::filesystem::remove(path);
    std::filesystem::remove(empty_path);
}

void test_write_file() {
    const std::string path = create_temp_file();

    auto result = minirun::write_file(
        path,
        "Mini-Container Runtime"
    );

    assert(result.has_value());

    // Verify the written contents.
    auto read_result = minirun::read_file(path);

    assert(read_result.has_value());
    assert(read_result.value() == "Mini-Container Runtime");

    // Empty write should succeed.
    auto empty_result = minirun::write_file(path, "");

    assert(empty_result.has_value());

    // Invalid path.
    auto failed = minirun::write_file(
        "/nonexistent-directory/test.txt",
        "Hello"
    );

    assert(!failed.has_value());

    std::filesystem::remove(path);
}

void test_write_file_atomic() {
    const std::string path = create_temp_file();

    // 1. Replace an existing file atomically.
    {
        std::ofstream file(path);
        file << "Old content";
    }

    auto result = minirun::write_file_atomic(
        path,
        "New atomic content"
    );

    if (!result.has_value()) {
        std::cerr << "write_file_atomic failed:\n"
                << "Where: " << result.error().where << '\n'
                << "Message: " << result.error().message << '\n'
                << "Error code: " << result.error().code << '\n';
    }
    assert(result.has_value());

    auto read_result = minirun::read_file(path);

    assert(read_result.has_value());
    assert(read_result.value() == "New atomic content");

    // 2. Verify file permissions.
    struct stat file_stat{};

    assert(stat(path.c_str(), &file_stat) == 0);

    assert((file_stat.st_mode & 0777) == 0644);

    // 3. Replace with empty content.
    auto empty_result = minirun::write_file_atomic(
        path,
        ""
    );

    assert(empty_result.has_value());

    auto empty_read = minirun::read_file(path);

    assert(empty_read.has_value());
    assert(empty_read.value().empty());

    // 4. Invalid destination directory.
    auto failed = minirun::write_file_atomic(
        "/nonexistent-directory/state.json",
        "{}"
    );

    assert(!failed.has_value());

    // 5. Clean up.
    std::filesystem::remove(path);
}

int main() {
    test_read_file();
    test_write_file();

    test_write_file_atomic();

    return 0;
}