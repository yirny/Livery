#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "GroupRules.h"

namespace
{
	using GroupRules::Kind;
	using GroupRules::Row;

	constexpr std::uint32_t kNord = 0x13746;
	constexpr std::uint32_t kImperial = 0x13744;
	constexpr std::uint32_t kGuards = 0x86EEE;
	constexpr std::uint32_t kWhiterun = 0x267EA;
	constexpr std::uint32_t kBandits = 0x1BCC0;

	// A form loaded as `a_formID`, or not loaded with 0.
	GroupRules::Form FormOf(std::uint32_t a_localID, std::uint32_t a_formID)
	{
		return { .ref = { .plugin = "Skyrim.esm", .localID = a_localID, .name = "" }, .formID = a_formID };
	}

	Row Factions(std::initializer_list<std::uint32_t> a_formIDs, bool a_negated = false)
	{
		Row row{ .kind = Kind::kFaction, .negated = a_negated };
		for (const auto id : a_formIDs) {
			row.forms.push_back(FormOf(id, id));
		}
		return row;
	}

	Row Sex(std::uint32_t a_values, bool a_negated = false)
	{
		return { .kind = Kind::kSex, .negated = a_negated, .values = a_values };
	}

	// An NPC who is a Whiterun guard.
	bool InWhiterunGuards(std::uint32_t a_faction)
	{
		return a_faction == kGuards || a_faction == kWhiterun;
	}

	bool FitsMaleNordGuard(const std::vector<Row>& a_rows)
	{
		return GroupRules::Fits(a_rows, false, kNord, InWhiterunGuards);
	}
}

TEST_CASE("A group fits while every row holds, and no row fits no one", "[groups]")
{
	CHECK(FitsMaleNordGuard({ Factions({ kGuards }), Factions({ kWhiterun }) }));
	CHECK_FALSE(FitsMaleNordGuard({ Factions({ kGuards }), Sex(GroupRules::kFemale) }));
	CHECK_FALSE(FitsMaleNordGuard({}));
	CHECK(FitsMaleNordGuard({ Sex(GroupRules::kMale | GroupRules::kFemale) }));
}

TEST_CASE("A row holds while any of its values does, and not turns it around", "[groups]")
{
	CHECK(FitsMaleNordGuard({ Factions({ kBandits, kGuards }) }));
	CHECK_FALSE(FitsMaleNordGuard({ Factions({ kBandits }) }));
	CHECK(FitsMaleNordGuard({ Factions({ kBandits }, true) }));
	CHECK_FALSE(FitsMaleNordGuard({ Factions({ kBandits, kGuards }, true) }));
	CHECK(FitsMaleNordGuard({ Sex(GroupRules::kFemale, true) }));
	CHECK_FALSE(GroupRules::Fits({ Sex(GroupRules::kMale) }, true, kNord, InWhiterunGuards));
}

TEST_CASE("A row with nothing selected never holds, even turned around", "[groups]")
{
	CHECK_FALSE(FitsMaleNordGuard({ Row{ .kind = Kind::kFaction } }));
	CHECK_FALSE(FitsMaleNordGuard({ Row{ .kind = Kind::kFaction, .negated = true } }));
	CHECK_FALSE(FitsMaleNordGuard({ Sex(0, true) }));
	CHECK_FALSE(FitsMaleNordGuard({ Row{ .kind = Kind::kRace, .negated = true } }));
}

TEST_CASE("A form whose plugin is not loaded matches no one", "[groups]")
{
	const Row unloaded{ .kind = Kind::kFaction, .forms = { FormOf(kGuards, 0) } };
	CHECK_FALSE(GroupRules::Fits({ unloaded }, false, kNord, [](std::uint32_t) { return true; }));
	auto none = unloaded;
	none.negated = true;
	CHECK(GroupRules::Fits({ none }, false, kNord, [](std::uint32_t) { return true; }));
	const Row race{ .kind = Kind::kRace, .forms = { FormOf(kNord, 0) } };
	CHECK_FALSE(GroupRules::Fits({ race }, false, 0, InWhiterunGuards));
}

TEST_CASE("A Race row compares the NPC's race", "[groups]")
{
	const Row race{ .kind = Kind::kRace, .forms = { FormOf(kImperial, kImperial), FormOf(kNord, kNord) } };
	CHECK(FitsMaleNordGuard({ race }));
	CHECK_FALSE(GroupRules::Fits({ race }, false, 0x13740, InWhiterunGuards));
}

TEST_CASE("The rows are read back as written", "[groups]")
{
	const std::vector<Row> rows{ Factions({ kGuards }), Factions({ kWhiterun, kBandits }, true), Sex(GroupRules::kFemale),
		Row{ .kind = Kind::kRace, .forms = { FormOf(kNord, 0) } } };
	const auto             json = GroupRules::ToJson(rows);
	CHECK(json[0]["kind"] == "faction");
	CHECK(json[0]["forms"][0]["formId"] == "0x086EEE");
	CHECK(json[2]["values"] == nlohmann::ordered_json::array({ "female" }));

	std::vector<Row> read;
	REQUIRE_FALSE(GroupRules::ParseRows(nlohmann::json::parse(json.dump()), read));
	CHECK(read == rows);
}

TEST_CASE("ParseRows refuses what it cannot read, and a second Sex or Race row", "[groups]")
{
	const auto refuses = [](const char* a_text) {
		std::vector<Row> rows{ Sex(GroupRules::kMale) };
		const auto       problem = GroupRules::ParseRows(nlohmann::json::parse(a_text), rows);
		return problem.has_value() && rows.empty();
	};
	CHECK(refuses(R"({ "kind": "faction" })"));
	CHECK(refuses(R"([{ "kind": "weather", "values": [] }])"));
	CHECK(refuses(R"([{ "kind": "sex", "values": ["other"] }])"));
	CHECK(refuses(R"([{ "kind": "sex", "not": "yes", "values": [] }])"));
	CHECK(refuses(R"([{ "kind": "faction", "forms": [{ "plugin": "Skyrim.esm", "formId": "86EEE" }] }])"));
	CHECK(refuses(R"([{ "kind": "race", "values": [] }])"));
	CHECK(refuses(R"([{ "kind": "sex", "values": ["male"] }, { "kind": "sex", "values": ["female"] }])"));
	CHECK(refuses(R"([{ "kind": "race", "forms": [] }, { "kind": "race", "forms": [] }])"));

	std::vector<Row> rows;
	CHECK_FALSE(GroupRules::ParseRows(nlohmann::json::parse(R"([{ "kind": "faction", "forms": [] }, { "kind": "faction", "forms": [] }])"), rows));
	CHECK(rows.size() == 2);
}
