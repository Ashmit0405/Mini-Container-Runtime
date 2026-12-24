#include "minirun/string_utils.hpp"

#include <cassert>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>

using namespace minirun;


//split unit tests
void test_basic_split() {
    auto result = split("a,b,c", ',');

    assert((result == std::vector<std::string>{"a", "b", "c"}));
}

void test_no_delimiter() {
    auto result = split("hello", ',');

    assert((result == std::vector<std::string>{"hello"}));
}

void test_consecutive_delimiters() {
    auto result = split("a,,b", ',');

    assert((result == std::vector<std::string>{"a", "", "b"}));
}

void test_trailing_delimiter() {
    auto result = split("a,b,", ',');

    assert((result == std::vector<std::string>{"a", "b", ""}));
}

void test_leading_delimiter() {
    auto result = split(",a,b", ',');

    assert((result == std::vector<std::string>{"", "a", "b"}));
}

void test_empty_input() {
    auto result = split("", ',');

    assert((result == std::vector<std::string>{""}));
}

//parse size unit tests
void test_parse_size_bytes() {
    auto result = parse_size("256");

    assert(result.has_value());
    assert(result.value() == 256);
}

void test_parse_size_suffixes() {
    assert(parse_size("1B").value() == 1);
    assert(parse_size("1K").value() == 1024);
    assert(parse_size("1M").value() == 1024ULL * 1024);
    assert(parse_size("1G").value() == 1024ULL * 1024 * 1024);
    assert(parse_size("1T").value() == 1024ULL * 1024 * 1024 * 1024);
}

void test_parse_size_case_insensitive() {
    assert(parse_size("1k").value() == 1024);
    assert(parse_size("1m").value() == 1024ULL * 1024);
    assert(parse_size("1g").value() == 1024ULL * 1024 * 1024);
}

void test_parse_size_invalid_inputs() {
    assert(!parse_size("").has_value());
    assert(!parse_size("abc").has_value());
    assert(!parse_size("-256M").has_value());
    assert(!parse_size("256MB").has_value());
    assert(!parse_size("1.5G").has_value());
    assert(!parse_size("K").has_value());
    assert(!parse_size("256MBXYZ").has_value());
}

void test_parse_size_overflow() {
    assert(!parse_size("18446744073709551616").has_value());

    // The numeric value fits in uint64_t, but multiplying by 1024 does not.
    assert(!parse_size("18446744073709551615K").has_value());
}

int main() {
    test_basic_split();
    test_no_delimiter();
    test_consecutive_delimiters();
    test_trailing_delimiter();
    test_leading_delimiter();
    test_empty_input();

    test_parse_size_bytes();
    test_parse_size_suffixes();
    test_parse_size_case_insensitive();
    test_parse_size_invalid_inputs();
    test_parse_size_overflow();
}