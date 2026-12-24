#include "minirun/random.hpp"

#include <array>
#include <cerrno>
#include <algorithm>
#include <utility>
#include <limits>
#include <sys/random.h>

namespace minirun {

Result<std::string> random_hex(std::size_t byte_count) {
    constexpr char hex_chars[] = "0123456789abcdef";
    if (byte_count > std::numeric_limits<std::size_t>::max() / 2) {
        return Result<std::string>::failure(
            Error{EOVERFLOW, "Requested random output is too large", "random_hex"}
        );
    }
    std::string result;
    result.reserve(byte_count * 2);

    std::array<unsigned char, 256> buffer{};

    std::size_t remaining = byte_count;

    while (remaining > 0) {
        const std::size_t chunk_size =
            std::min(remaining, buffer.size());

        const ssize_t bytes_read = getrandom(
            buffer.data(),
            chunk_size,
            0
        );

        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }

            return Result<std::string>::failure(
                Error::from_errno("getrandom")
            );
        }

        if (bytes_read == 0) {
            return Result<std::string>::failure(
                Error{EIO, "getrandom returned zero bytes", "random_hex"}
            );
        }

        for (ssize_t i = 0; i < bytes_read; ++i) {
            const unsigned char byte = buffer[i];

            result.push_back(hex_chars[byte >> 4]);
            result.push_back(hex_chars[byte & 0x0F]);
        }

        remaining -= static_cast<std::size_t>(bytes_read);
    }

    return Result<std::string>::success(std::move(result));
}

} // namespace minirun