#include <cassert>

#include "minirun/version.hpp"

int main() {
    assert(minirun::version() == "0.1.0");
    return 0;
}