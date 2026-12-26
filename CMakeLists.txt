cmake_minimum_required(VERSION 3.22)

project(
    minirun
    VERSION 0.1.0
    DESCRIPTION "A Linux container runtime"
    LANGUAGES CXX
)

# Use C++20 throughout the project.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate compile_commands.json for IDEs and clang-tidy.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Build configuration options.
option(MINIRUN_ENABLE_ASAN "Enable AddressSanitizer and UBSan" OFF)

# --------------------------------------------------
# Compiler warnings and sanitizer configuration
# --------------------------------------------------

add_library(minirun_build_options INTERFACE)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(minirun_build_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )

    if(MINIRUN_ENABLE_ASAN)
        target_compile_options(minirun_build_options INTERFACE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
        )

        target_link_options(minirun_build_options INTERFACE
            -fsanitize=address,undefined
        )
    endif()
endif()

# --------------------------------------------------
# External dependencies
# --------------------------------------------------

find_package(PkgConfig REQUIRED)

pkg_check_modules(SECCOMP REQUIRED IMPORTED_TARGET libseccomp)
pkg_check_modules(CAP REQUIRED IMPORTED_TARGET libcap)
pkg_check_modules(ARCHIVE REQUIRED IMPORTED_TARGET libarchive)

# --------------------------------------------------
# Core library
# --------------------------------------------------

add_library(minirun_core STATIC
    src/version.cpp
    src/logger.cpp
    src/file_utils.cpp
    src/string_utils.cpp
    src/random.cpp
    src/subprocess.cpp
    src/cli.cpp
    src/check.cpp
    src/container_config.cpp
    src/container_launcher.cpp
    src/child_sync.cpp
    src/mount_utils.cpp
    src/rootfs_utils.cpp
)

target_include_directories(minirun_core
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(minirun_core
    PUBLIC
        minirun_build_options
        PkgConfig::SECCOMP
        PkgConfig::CAP
        PkgConfig::ARCHIVE
)

# --------------------------------------------------
# Main executable
# --------------------------------------------------

add_executable(minirun
    app/main.cpp
)

target_link_libraries(minirun
    PRIVATE
        minirun_core
)

# --------------------------------------------------
# Tests
# --------------------------------------------------

include(CTest)

if(BUILD_TESTING)

    function(add_minirun_unit_test test_name)
        add_executable(${test_name}
            tests/unit/${test_name}.cpp
        )

        target_link_libraries(${test_name}
            PRIVATE minirun_core
        )

        add_test(
            NAME ${test_name}
            COMMAND ${test_name}
        )
    endfunction()

    add_minirun_unit_test(version_test)
    add_minirun_unit_test(result_test)
    add_minirun_unit_test(unique_fd_test)
    add_minirun_unit_test(logger_test)
    add_minirun_unit_test(file_utils_test)
    add_minirun_unit_test(string_utils_test)
    add_minirun_unit_test(random_test)
    add_minirun_unit_test(subprocess_test)
    add_minirun_unit_test(cli_test)
    add_minirun_unit_test(check_test)
    add_minirun_unit_test(container_config_test)
    add_minirun_unit_test(rootfs_utils_test)

    add_executable(
        container_launcher_test
        tests/integration/container_launcher_test.cpp
    )

    target_link_libraries(
        container_launcher_test
        PRIVATE minirun_core
    )

    add_test(
        NAME container_launcher_test
        COMMAND container_launcher_test
    )
endif()