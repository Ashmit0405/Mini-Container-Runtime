#include <cassert>
#include <iostream>

#include "minirun/version.hpp"

int main() {
    assert(minirun::version() == "0.1.0");

    std::cout << "Version test passed\n";
    return 0;
}