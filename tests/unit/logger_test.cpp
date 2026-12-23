#include "minirun/logger.hpp"

int main() {
    minirun::Logger logger(minirun::LogLevel::DEBUG);

    logger.debug("Debug logging works");
    logger.info("Runtime initialized");
    logger.warn("This is a warning");
    logger.error("This is an error");

    logger.set_level(minirun::LogLevel::WARN);

    logger.debug("This message should not appear");
    logger.info("This message should not appear");

    logger.warn("Warning is still visible");
    logger.error("Error is still visible");

    return 0;
}