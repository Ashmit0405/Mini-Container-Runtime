#include "minirun/random.hpp"

#include <cassert>
#include <string>

using namespace minirun;

void test_output_length() {
    auto result = random_hex(16);

    assert(result.has_value());
    assert(result.value().size() == 32);
}

void test_hexadecimal_characters() {
    auto result = random_hex(32);

    assert(result.has_value());

    for (char c : result.value()) {
        assert(
            (c >= '0' && c <= '9') ||
            (c >= 'a' && c <= 'f')
        );
    }
}

void test_zero_bytes() {
    auto result = random_hex(0);

    assert(result.has_value());
    assert(result.value().empty());
}

void test_different_sizes() {
    auto small = random_hex(1);
    auto medium = random_hex(8);
    auto large = random_hex(32);

    assert(small.has_value());
    assert(medium.has_value());
    assert(large.has_value());

    assert(small.value().size() == 2);
    assert(medium.value().size() == 16);
    assert(large.value().size() == 64);
}

void test_multiple_calls() {
    auto first = random_hex(16);
    auto second = random_hex(16);

    assert(first.has_value());
    assert(second.has_value());

    // A collision is extraordinarily unlikely, but not mathematically impossible.
    assert(first.value() != second.value());
}

int main() {
    test_output_length();
    test_hexadecimal_characters();
    test_zero_bytes();
    test_different_sizes();
    test_multiple_calls();
}