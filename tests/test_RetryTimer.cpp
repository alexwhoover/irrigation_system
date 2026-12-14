#include "doctest/doctest.h"

#include "RetryTimer.hpp"

TEST_CASE("first attempt is allowed immediately") {
    RetryTimer timer(1000);
    CHECK(timer.tryStart(0));
}

TEST_CASE("attempts are limited to one per interval") {
    RetryTimer timer(1000);
    REQUIRE(timer.tryStart(5000));
    CHECK_FALSE(timer.tryStart(5000));
    CHECK_FALSE(timer.tryStart(5999));
    CHECK(timer.tryStart(6000));
    CHECK_FALSE(timer.tryStart(6500));
}

TEST_CASE("interval is measured from the last successful start") {
    RetryTimer timer(1000);
    REQUIRE(timer.tryStart(0));
    REQUIRE(timer.tryStart(2500));  // late retry
    CHECK_FALSE(timer.tryStart(3000));
    CHECK(timer.tryStart(3500));
}

TEST_CASE("works across the 32-bit millisecond wraparound") {
    RetryTimer timer(1000);
    REQUIRE(timer.tryStart(4294967000u));  // ~296 ms before wrap
    CHECK_FALSE(timer.tryStart(100u));      // 396 ms later
    CHECK(timer.tryStart(704u));            // exactly 1000 ms later
}

TEST_CASE("reset allows an immediate attempt") {
    RetryTimer timer(1000);
    REQUIRE(timer.tryStart(0));
    timer.reset();
    CHECK(timer.tryStart(10));
}
