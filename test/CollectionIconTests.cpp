#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include "CollectionIcon.h"

TEST_CASE("ShiftHue turns red toward yellow and wraps a full turn", "[CollectionIcon]")
{
	CHECK(CollectionIcon::ShiftHue(0xFF0000u, 0.0f) == 0xFF0000u);
	CHECK(CollectionIcon::ShiftHue(0xFF0000u, 30.0f) == 0xFF8000u);
	CHECK(CollectionIcon::ShiftHue(0xFF0000u, 60.0f) == 0xFFFF00u);
	CHECK(CollectionIcon::ShiftHue(0xFF0000u, 120.0f) == 0x00FF00u);
	CHECK(CollectionIcon::ShiftHue(0xFF0000u, 360.0f) == 0xFF0000u);
	CHECK(CollectionIcon::ShiftHue(0x0000FFu, 30.0f) == 0x8000FFu);
}

TEST_CASE("ShiftHue leaves a grey unchanged", "[CollectionIcon]")
{
	CHECK(CollectionIcon::ShiftHue(0xEAEAEAu, CollectionIcon::kHueStep) == 0xEAEAEAu);
	CHECK(CollectionIcon::ShiftHue(0x777777u, CollectionIcon::kHueStep * 2.0f) == 0x777777u);
}
