#include "mkatoms/version.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("the version is 3.0.0") { CHECK(mkatoms::version() == "3.0.0"); }
