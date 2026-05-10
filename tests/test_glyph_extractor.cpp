#include <catch2/catch_test_macros.hpp>

#include "zc/zc_glyph_extractor.h"

TEST_CASE("extract_glyph smoke", "[extractor]") {
    auto result = zc::extract_glyph("Menlo", 48.0, U'A');
    REQUIRE(result.has_value());
    CHECK_FALSE(result->contours.empty());
}
