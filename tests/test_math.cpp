#include <catch2/catch_test_macros.hpp>

#include "zc/zc_math.h"

TEST_CASE("isNear smoke", "[math]") {
    CHECK(zc::isNear(1.0f, 1.0f));
}
