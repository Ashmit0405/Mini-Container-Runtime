#include <iostream>

#include "minirun/version.hpp"

int main() {
    std::cout << "minirun " << minirun::version() << '\n';
    return 0;
}