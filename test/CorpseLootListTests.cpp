#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include "CorpseLootList.h"

namespace
{
	using nlohmann::json;
}

TEST_CASE("Parse reads every item of a corpse loot list", "[CorpseLootList]")
{
	const auto parsed = CorpseLootList::Parse(json::parse(R"({ "items": [
		{ "plugin": "Skyrim.esm", "formId": "0x05A9E3", "name": "Execution Hood" },
		{ "plugin": "Mod.esl", "formId": "0x000800" } ] })"));
	REQUIRE_FALSE(parsed.problem.has_value());
	REQUIRE(parsed.items.size() == 2);
	CHECK(parsed.items[0].plugin == "Skyrim.esm");
	CHECK(parsed.items[0].localID == 0x05A9E3u);
	CHECK(parsed.items[1].plugin == "Mod.esl");
	CHECK(parsed.skipped == 0);
}

TEST_CASE("Parse skips an entry that is not an item and keeps the rest", "[CorpseLootList]")
{
	const auto parsed = CorpseLootList::Parse(json::parse(R"({ "items": [
		{ "plugin": "Skyrim.esm", "formId": "5A9E3" },
		"Execution Hood",
		{ "plugin": "Skyrim.esm", "formId": "0x05A9E3" } ] })"));
	REQUIRE_FALSE(parsed.problem.has_value());
	REQUIRE(parsed.items.size() == 1);
	CHECK(parsed.items[0].localID == 0x05A9E3u);
	CHECK(parsed.skipped == 2);
}

TEST_CASE("Parse refuses a file without an item list", "[CorpseLootList]")
{
	CHECK(CorpseLootList::Parse(json::parse(R"({ "pieces": [] })")).problem.has_value());
	CHECK(CorpseLootList::Parse(json::parse(R"({ "items": {} })")).problem.has_value());
	CHECK(CorpseLootList::Parse(json::parse(R"([])")).problem.has_value());
}

TEST_CASE("Parse reads an empty list as no items", "[CorpseLootList]")
{
	const auto parsed = CorpseLootList::Parse(json::parse(R"({ "items": [] })"));
	CHECK_FALSE(parsed.problem.has_value());
	CHECK(parsed.items.empty());
}
