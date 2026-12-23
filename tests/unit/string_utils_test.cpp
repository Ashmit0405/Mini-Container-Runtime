#include "minirun/string_utils.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace minirun;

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

int main() {
    test_basic_split();
    test_no_delimiter();
    test_consecutive_delimiters();
    test_trailing_delimiter();
    test_leading_delimiter();
    test_empty_input();
}