#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "GroupFactions.h"
#include "GroupIcon.h"
#include "GroupRules.h"
#include "GroupTable.h"
#include "Strings.h"

namespace
{
	using GroupTable::Entry;
	using GroupTable::Table;

	// A groups.json with a user's group, Bandits renamed and Commoners removed; the other presets
	// left out.
	constexpr std::string_view kFile = R"({
  "version": 1,
  "nextKey": 3,
  "groups": [
    { "key": "Bandits", "name": "Highwaymen", "removed": false },
    { "key": "Commoners", "removed": true },
    { "key": "user:2", "name": "Whiterun guards", "conditions": [
      { "kind": "faction", "not": false, "forms": [{ "plugin": "Skyrim.esm", "formId": "0x086EEE", "name": "Guards" }] },
      { "kind": "sex", "not": false, "values": ["female"] } ] }
  ]
})";

	// Its group-rows.json: the user's group's rows for Default, Town, whose outfit 3 leaves off an
	// item and one of a plugin not loaded, and a situation this version does not know; Bandits'
	// Default.
	constexpr std::string_view kRows = R"({
  "version": 1,
  "rows": {
    "user:2": {
      "Default": { "outfits": [12], "random": false },
      "Town": { "outfits": [3, 4], "random": true, "chances": { "4": 150, "3": 0 },
                "excluded": { "3": [{ "plugin": "Skyrim.esm", "formId": "0x013911", "name": "Iron Helmet" },
                                    { "plugin": "Gone.esp", "formId": "0x000801", "name": "Lost Boots" }] } },
      "user:9": { "outfits": [5] }
    },
    "Bandits": { "Default": { "outfits": [7] } }
  }
})";

	// kFile and kRows read.
	Table Loaded()
	{
		Table table;
		REQUIRE_FALSE(GroupTable::Parse(kFile, table));
		REQUIRE_FALSE(GroupTable::ParseRows(kRows, table));
		return table;
	}

	const Entry* Find(const Table& a_table, std::string_view a_key)
	{
		const auto found = std::ranges::find(a_table.entries, a_key, &Entry::key);
		return found != a_table.entries.end() ? &*found : nullptr;
	}

	std::vector<std::string> Keys(const Table& a_table)
	{
		std::vector<std::string> keys;
		for (const auto& entry : a_table.entries) {
			keys.push_back(entry.key);
		}
		return keys;
	}

	// Parses `a_text` as groups.json, expecting it refused: `a_table` is then the presets.
	bool Refuses(std::string_view a_text)
	{
		Table      table;
		const auto problem = GroupTable::Parse(a_text, table);
		return problem.has_value() && table == GroupTable::Presets();
	}

	// Parses `a_text` as group-rows.json after kFile, expecting it refused: no rows then.
	bool RefusesRows(std::string_view a_text)
	{
		Table table = Loaded();
		REQUIRE_FALSE(table.rows.empty());
		const auto problem = GroupTable::ParseRows(a_text, table);
		return problem.has_value() && table.rows.empty();
	}

	// `a_text` with `a_from` replaced by `a_to`, once.
	std::string Replaced(std::string_view a_text, std::string_view a_from, std::string_view a_to)
	{
		std::string text{ a_text };
		const auto  at = text.find(a_from);
		REQUIRE(at != std::string::npos);
		return text.replace(at, a_from.size(), a_to);
	}

	std::string Edited(std::string_view a_from, std::string_view a_to)
	{
		return Replaced(kFile, a_from, a_to);
	}

	std::string EditedRows(std::string_view a_from, std::string_view a_to)
	{
		return Replaced(kRows, a_from, a_to);
	}

	// A language that names Everyone and Guards otherwise, every other text in English.
	const char* French(Strings::Text a_text)
	{
		switch (a_text) {
		case Strings::Text::kGroupPresetEveryone:
			return "Tout le monde";
		case Strings::Text::kGroupPresetGuards:
			return "Gardes";
		default:
			return Strings::English(a_text);
		}
	}
}

TEST_CASE("Each preset's name as installed is its key in English", "[groups]")
{
	REQUIRE(GroupTable::kPresetNames.size() == GroupFactions::kPresets.size());
	for (std::size_t i = 0; i < GroupTable::kPresetNames.size(); ++i) {
		CHECK(std::string_view{ Strings::English(GroupTable::kPresetNames[i]) } == GroupFactions::kPresets[i].key);
	}
}

TEST_CASE("A preset not renamed is shown in the chosen language and stored as its key", "[groups]")
{
	const auto table = Loaded();
	CHECK(GroupTable::DisplayName(*Find(table, "Everyone"), French) == "Tout le monde");
	CHECK(GroupTable::DisplayName(*Find(table, "Bandits"), French) == "Highwaymen");  // renamed: as entered
	CHECK(GroupTable::DisplayName(*Find(table, "user:2"), French) == "Whiterun guards");

	CHECK(GroupTable::StoredName("Everyone", "Tout le monde", French) == "Everyone");
	CHECK(GroupTable::StoredName("Everyone", "Everybody", French) == "Everybody");
	CHECK(GroupTable::StoredName("user:2", "Tout le monde", French) == "Tout le monde");
}

TEST_CASE("A preset's name as installed is reserved for it, as its key or as shown", "[groups]")
{
	CHECK(GroupTable::IsReservedName("", "guards", French));
	CHECK(GroupTable::IsReservedName("", "GARDES", French));
	CHECK(GroupTable::IsReservedName("user:2", "Commoners", French));  // a removed preset's too
	CHECK_FALSE(GroupTable::IsReservedName("Guards", "Gardes", French));
	CHECK_FALSE(GroupTable::IsReservedName("", "Whiterun guards", French));
}

TEST_CASE("Two groups shown under one name break the names' rule", "[groups]")
{
	Table table = Loaded();
	GroupTable::Find(table, "user:2")->name = "gardes";
	CHECK(GroupTable::CheckNames(table, French) == "A group named \"gardes\" already exists.");
	CHECK_FALSE(GroupTable::CheckNames(table, Strings::English));
}

TEST_CASE("Restore Presets' lines name each preset that differs, in the list's order", "[groups]")
{
	Table table = Loaded();
	CHECK(GroupTable::RestoreChanges(GroupTable::Presets()).empty());

	GroupTable::Find(table, "Guards")->conditions.clear();
	GroupTable::Find(table, "Guards")->name = "Watch";
	GroupTable::Find(table, "Guards")->color = "jazbay-blue";
	GroupTable::Find(table, "Commoners")->color = "glass-teal";  // removed: its restored line alone
	GroupTable::Find(table, "Everyone")->conditions.clear();
	const auto lines = GroupTable::RestoreChanges(table);
	CHECK(lines ==
		  std::vector<std::string>{ "Everyone: conditions reset", "Watch: name and conditions reset", "Watch: icon color reset", "Highwaymen: name reset", "Commoners: restored" });
}

TEST_CASE("The presets are installed in order, named by their keys, each in its colour", "[groups]")
{
	const auto table = GroupTable::Presets();
	REQUIRE(table.entries.size() == GroupFactions::kPresets.size());
	CHECK(table.entries.front().key == "Everyone");
	CHECK(Find(table, "Everyone")->color == "bone-white");
	CHECK(Find(table, "Commoners")->color == "jazbay-blue");
	CHECK(Find(table, "Guards")->color == "dwarven-gold");
	CHECK(Find(table, "Bandits")->color == "snowberry-red");
	CHECK(table.entries.front().conditions ==
		  std::vector<GroupRules::Row>{ { .kind = GroupRules::Kind::kSex, .values = GroupRules::kMale | GroupRules::kFemale } });
	for (const auto& entry : table.entries) {
		CHECK(entry.name == entry.key);
		CHECK_FALSE(entry.removed);
		CHECK_FALSE(GroupTable::IsUser(entry));
	}
	const auto* bandits = Find(table, "Bandits");
	REQUIRE(bandits);
	REQUIRE(bandits->conditions.size() == 1);
	CHECK(bandits->conditions[0].forms[0].ref.localID == 0x01BCC0);
	CHECK(table.rows.empty());
	CHECK(table.nextKey == 1);
	CHECK_FALSE(GroupTable::CheckNames(table));
}

TEST_CASE("Commoners, right under Everyone, leaves out the hostile factions, soldiers and the court", "[groups]")
{
	const auto table = GroupTable::Presets();
	REQUIRE(table.entries.size() > 1);
	const auto& commoners = table.entries[1];
	CHECK(commoners.key == "Commoners");
	REQUIRE(commoners.conditions.size() == 1);
	const auto& row = commoners.conditions[0];
	CHECK(row.kind == GroupRules::Kind::kFaction);
	CHECK(row.negated);
	CHECK(row.forms.size() == GroupFactions::kHostile.size() + GroupFactions::kNotCommoners.size());
	for (const auto& hostile : GroupFactions::kHostile) {
		CHECK(std::ranges::find(row.forms, GroupFactions::FormOf(hostile)) != row.forms.end());
	}
	CHECK(std::ranges::find(row.forms, GroupFactions::FormOf({ "Dawnguard.esm", 0x003375, "" })) != row.forms.end());

	const auto inGuards = [](std::uint32_t a_faction) { return a_faction == 0x86EEE; };
	auto       resolved = row;
	for (auto& form : resolved.forms) {
		form.formID = form.ref.localID;  // as if every plugin loaded at index 00
	}
	CHECK(GroupRules::Fits({ resolved }, true, 0, 1, [](std::uint32_t) { return false; }));
	CHECK_FALSE(GroupRules::Fits({ resolved }, true, 0, 1, inGuards));
}

TEST_CASE("Every faction the presets hold is shipped with a label, each once", "[groups]")
{
	using GroupFactions::kShipped;
	const auto shipped = [](const GroupRules::Form& a_form) {
		return std::ranges::any_of(kShipped, [&a_form](const GroupFactions::ShippedFaction& a_faction) { return GroupFactions::FormOf(a_faction.faction) == a_form; });
	};
	for (const auto& entry : GroupTable::Presets().entries) {
		for (const auto& row : entry.conditions) {
			for (const auto& form : row.forms) {
				CHECK(shipped(form));
			}
		}
	}
	for (std::size_t i = 0; i < kShipped.size(); ++i) {
		CHECK(std::string_view{ Strings::English(kShipped[i].label) }.size() > 0);
		for (std::size_t j = i + 1; j < kShipped.size(); ++j) {
			CHECK_FALSE(GroupFactions::SameFaction(kShipped[i].faction, kShipped[j].faction));
			CHECK(kShipped[i].label != kShipped[j].label);
		}
	}
	CHECK(std::ranges::count_if(kShipped, [](const GroupFactions::ShippedFaction& a_faction) { return GroupFactions::IsHostile(a_faction.faction); }) ==
		  static_cast<std::ptrdiff_t>(GroupFactions::kHostile.size()));
}

TEST_CASE("The shipped factions go section by section, the hostile ones in their own", "[groups]")
{
	using GroupFactions::kShipped;
	using GroupFactions::Section;
	CHECK(std::ranges::is_sorted(kShipped, {}, &GroupFactions::ShippedFaction::section));
	for (const auto& shipped : kShipped) {
		CHECK((shipped.section == Section::kHostile) == GroupFactions::IsHostile(shipped.faction));
		CHECK(shipped.section != Section::kOthers);
	}
	CHECK_FALSE(GroupFactions::SortedByLabel(Section::kSoldiers));
	CHECK_FALSE(GroupFactions::SortedByLabel(Section::kGuilds));
	CHECK(GroupFactions::SortedByLabel(Section::kHolds));
	CHECK(GroupFactions::SortedByLabel(Section::kOthers));
}

TEST_CASE("A faction the picker never offers is listed once and never shipped", "[groups]")
{
	using GroupFactions::kNotOffered;
	for (std::size_t i = 0; i < kNotOffered.size(); ++i) {
		CHECK_FALSE(kNotOffered[i].plugin.empty());
		CHECK_FALSE(kNotOffered[i].editorID.empty());
		for (std::size_t j = i + 1; j < kNotOffered.size(); ++j) {
			CHECK_FALSE(GroupFactions::SameFaction(kNotOffered[i], kNotOffered[j]));
		}
		CHECK_FALSE(std::ranges::any_of(GroupFactions::kShipped,
			[&](const GroupFactions::ShippedFaction& a_shipped) { return GroupFactions::SameFaction(a_shipped.faction, kNotOffered[i]); }));
	}
}

TEST_CASE("An empty file is no file: the presets, or no rows", "[groups]")
{
	Table table;
	CHECK_FALSE(GroupTable::Parse(" \r\n\t", table));
	CHECK(table == GroupTable::Presets());

	table = Loaded();
	CHECK_FALSE(GroupTable::ParseRows(" \r\n\t", table));
	CHECK(table.rows.empty());
}

TEST_CASE("A file is read with the presets it lacks at the top", "[groups]")
{
	Table table;
	REQUIRE_FALSE(GroupTable::Parse(kFile, table));
	CHECK(table.rows.empty());  // group-rows.json gives them
	const auto keys = Keys(table);
	REQUIRE(keys.size() == GroupFactions::kPresets.size() + 1);
	CHECK(keys.front() == "Everyone");
	CHECK(keys[keys.size() - 3] == "Bandits");
	CHECK(keys[keys.size() - 2] == "Commoners");
	CHECK(keys.back() == "user:2");
	CHECK(std::ranges::find(keys, "Guards") < std::ranges::find(keys, "Bandits"));

	CHECK(Find(table, "Bandits")->name == "Highwaymen");
	CHECK(Find(table, "Bandits")->conditions == GroupTable::Preset(*GroupTable::PresetOf("Bandits")).conditions);
	CHECK(Find(table, "Commoners")->removed);
	CHECK(Find(table, "Commoners")->name == "Commoners");
	CHECK(table.nextKey == 3);

	const auto* user = Find(table, "user:2");
	REQUIRE(user);
	CHECK(user->name == "Whiterun guards");
	REQUIRE(user->conditions.size() == 2);
	CHECK(user->conditions[1].values == GroupRules::kFemale);
}

TEST_CASE("Rows are kept by group and situation, unknown situations included, with no chosen outfit", "[groups]")
{
	const auto table = Loaded();
	REQUIRE(table.rows.size() == 4);
	CHECK(table.rows[0].group == "Bandits");  // the list's order: Bandits is above user:2
	CHECK(table.rows[0].row.outfits == std::vector<std::uint32_t>{ 7 });
	CHECK_FALSE(table.rows[0].row.random);

	const auto town = std::ranges::find(table.rows, std::string{ "Town" }, &GroupTable::StoredRow::situation);
	REQUIRE(town != table.rows.end());
	CHECK(town->group == "user:2");
	CHECK(town->row.outfits == std::vector<std::uint32_t>{ 3, 4 });
	CHECK(town->row.random);
	CHECK(OutfitRows::ChanceOf(town->row, 3) == 0);
	CHECK(OutfitRows::ChanceOf(town->row, 4) == 150);
	REQUIRE(town->excludedRefs.size() == 1);
	CHECK(town->excludedRefs[0].outfit == 3);
	CHECK(town->excludedRefs[0].pieces == std::vector<PieceFile::PieceRef>{ { "Skyrim.esm", 0x13911, "Iron Helmet" }, { "Gone.esp", 0x801, "Lost Boots" } });
	for (const auto& stored : table.rows) {
		CHECK(stored.row.chosen == 0);
		CHECK(stored.row.chosenLayer == 0);
		CHECK(stored.row.excluded.empty());  // GroupStore reads their FormIDs
	}
	CHECK(std::ranges::find(table.rows, std::string{ "user:9" }, &GroupTable::StoredRow::situation) != table.rows.end());
}

TEST_CASE("Rows of a group the list does not hold are kept, last, never giving an outfit, and written back", "[groups]")
{
	Table table;
	REQUIRE_FALSE(GroupTable::Parse(kFile, table));
	REQUIRE_FALSE(GroupTable::ParseRows(EditedRows(R"("Bandits": {)", R"("user:1": {)"), table));
	REQUIRE(table.rows.size() == 4);
	CHECK(table.rows.back().group == "user:1");
	CHECK_FALSE(GroupTable::HasOutfit(table, "Bandits"));

	const auto text = GroupTable::SerializeRows(table);
	CHECK(text.find("\"user:1\"") != std::string::npos);
	Table read;
	REQUIRE_FALSE(GroupTable::Parse(kFile, read));
	REQUIRE_FALSE(GroupTable::ParseRows(text, read));
	CHECK(read.rows == table.rows);

	REQUIRE(GroupTable::ForgetOutfit(table, 7));  // an outfit removed leaves them too
	CHECK(std::ranges::find(table.rows, std::string{ "user:1" }, &GroupTable::StoredRow::group) == table.rows.end());
}

TEST_CASE("Serialize and SerializeRows write what Parse and ParseRows read back", "[groups]")
{
	const auto table = Loaded();
	const auto text = GroupTable::Serialize(table);
	const auto rows = GroupTable::SerializeRows(table);
	CHECK(text.find("\"rows\"") == std::string::npos);
	CHECK(text.find("\"outfits\"") == std::string::npos);
	CHECK(rows.find("\"groups\"") == std::string::npos);
	CHECK(rows.find("\"chosen") == std::string::npos);

	Table read;
	REQUIRE_FALSE(GroupTable::Parse(text, read));
	REQUIRE_FALSE(GroupTable::ParseRows(rows, read));
	CHECK(read == table);
	CHECK(GroupTable::Serialize(read) == text);
	CHECK(GroupTable::SerializeRows(read) == rows);

	Table presets;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(GroupTable::Presets()), presets));
	REQUIRE_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(GroupTable::Presets()), presets));
	CHECK(presets == GroupTable::Presets());
}

TEST_CASE("The rows' text stays as it was when the list's order changes", "[groups]")
{
	Table      table = Loaded();
	const auto rows = GroupTable::SerializeRows(table);
	const auto text = GroupTable::Serialize(table);
	auto       shown = Keys(table);
	std::erase(shown, "Commoners");
	std::ranges::reverse(shown);
	REQUIRE(GroupTable::Reorder(table, shown));
	CHECK(GroupTable::SerializeRows(table) == rows);
	CHECK(GroupTable::Serialize(table) != text);
}

TEST_CASE("A row without outfits is not written", "[groups]")
{
	Table table = GroupTable::Presets();
	table.rows.push_back({ .group = "Guards", .situation = "Default", .row = {} });
	table.rows.push_back({ .group = "Guards", .situation = "Town", .row = { .outfits = { 2 } } });
	const auto text = GroupTable::SerializeRows(table);
	CHECK(text.find("\"Default\"") == std::string::npos);
	CHECK(text.find("\"Town\"") != std::string::npos);
}

TEST_CASE("Parse refuses the whole file for what it cannot read, a test build's rows in it included", "[groups]")
{
	CHECK(Refuses("not JSON"));
	CHECK(Refuses("[]"));
	CHECK(Refuses(Edited(R"("version": 1)", R"("version": 2)")));
	CHECK(Refuses(Edited(R"("nextKey": 3,)", R"("nextKey": 3, "rows": {},)")));
	CHECK(Refuses(Edited(R"("nextKey": 3,)", "")));
	CHECK(Refuses(Edited(R"("key": "Bandits")", R"("key": "Pirates")")));
	CHECK(Refuses(Edited(R"("key": "Commoners")", R"("key": "Bandits")")));
	CHECK(Refuses(Edited(R"("nextKey": 3)", R"("nextKey": 2)")));
	CHECK(Refuses(Edited(R"("name": "Whiterun guards")", R"("name": "highwaymen")")));
	CHECK(Refuses(Edited(R"("name": "Whiterun guards", )", "")));
	CHECK(Refuses(Edited(R"("removed": true)", R"("removed": "yes")")));
	CHECK(Refuses(Edited(R"("kind": "sex")", R"("kind": "weather")")));
}

TEST_CASE("ParseRows refuses the whole file for what it cannot read", "[groups]")
{
	CHECK(RefusesRows("not JSON"));
	CHECK(RefusesRows("[]"));
	CHECK(RefusesRows(EditedRows(R"("version": 1)", R"("version": 2)")));
	CHECK(RefusesRows(EditedRows(R"("rows": {)", R"("rowz": {)")));
	CHECK(RefusesRows(EditedRows(R"("Default": { "outfits": [12])", R"("": { "outfits": [12])")));
	CHECK(RefusesRows(EditedRows(R"("Bandits": { "Default")", R"("": { "Default")")));
	CHECK(RefusesRows(EditedRows(R"("Bandits": { "Default": { "outfits": [7] } })", R"("Bandits": [])")));
	CHECK(RefusesRows(EditedRows(R"("outfits": [3, 4])", R"("outfits": [3, 3])")));
	CHECK(RefusesRows(EditedRows(R"("outfits": [3, 4])", R"("outfits": [3, 0])")));
	CHECK(RefusesRows(EditedRows(R"("4": 150)", R"("6": 150)")));
	CHECK(RefusesRows(EditedRows(R"("4": 150)", R"("4": 201)")));
	CHECK(RefusesRows(EditedRows(R"("random": true)", R"("random": 1)")));
	CHECK(RefusesRows(EditedRows(R"("excluded": { "3")", R"("excluded": { "5")")));  // not on the list
	CHECK(RefusesRows(EditedRows(R"("excluded": { "3": [)", R"("excluded": { "4": [], "3": [)")));
	CHECK(RefusesRows(EditedRows(R"("formId": "0x013911")", R"("formId": "13911")")));
	CHECK(RefusesRows(EditedRows(R"("plugin": "Gone.esp", )", "")));
	CHECK(RefusesRows(EditedRows(R"("excluded": {)", R"("excluded": [], "x": {)")));
}

TEST_CASE("A removed group's name may be another's", "[groups]")
{
	Table table;
	REQUIRE_FALSE(GroupTable::Parse(Edited(R"("name": "Whiterun guards")", R"("name": "commoners")"), table));
	CHECK(Find(table, "user:2")->name == "commoners");
	CHECK(Refuses(Edited(R"("name": "Whiterun guards")", R"("name": "GUARDS")")));
}

TEST_CASE("A group can dress with an outfit, while not removed, and hostile only when allowed", "[groups]")
{
	Table       table = Loaded();
	const auto* bandits = Find(table, "Bandits");
	const auto* user = Find(table, "user:2");
	const auto* guards = Find(table, "Guards");
	const auto* commoners = Find(table, "Commoners");
	REQUIRE((bandits && user && guards && commoners));

	CHECK(GroupTable::HoldsHostile(*bandits));
	CHECK_FALSE(GroupTable::HoldsHostile(*guards));
	CHECK_FALSE(GroupTable::HoldsHostile(*commoners));  // its row names them turned around

	CHECK(GroupTable::CanDress(table, *user, false));
	CHECK_FALSE(GroupTable::CanDress(table, *bandits, false));
	CHECK(GroupTable::CanDress(table, *bandits, true));
	CHECK_FALSE(GroupTable::CanDress(table, *guards, true));  // no outfit

	table.rows.push_back({ .group = "Commoners", .situation = "Default", .row = { .outfits = { 2 } } });
	CHECK_FALSE(GroupTable::CanDress(table, *commoners, true));  // removed
	table.rows.push_back({ .group = "Guards", .situation = "Town", .row = {} });
	CHECK_FALSE(GroupTable::HasOutfit(table, "Guards"));
}

TEST_CASE("A new group goes at the bottom under the next key, its name another's refused", "[groups]")
{
	Table table = Loaded();
	CHECK(GroupTable::AddUser(table, 500, "Riften guards") == "user:3");  // a key was made before: the start is not read
	CHECK(table.nextKey == 4);
	CHECK(table.entries.back() == Entry{ .key = "user:3", .name = "Riften guards" });
	CHECK_FALSE(GroupTable::CheckNames(table));

	GroupTable::AddUser(table, 500, "highwaymen");
	CHECK(GroupTable::CheckNames(table) == "A group named \"highwaymen\" already exists.");
	table.entries.back().name = "commoners";  // a removed preset's
	CHECK_FALSE(GroupTable::CheckNames(table));
	table.entries.back().name = " ";
	CHECK(GroupTable::CheckNames(table) == "Enter a name.");
}

TEST_CASE("The first user's group ever made takes the start given, and the next follow it", "[groups]")
{
	Table table = GroupTable::Presets();
	CHECK(GroupTable::AddUser(table, 412'907'733, "Riften guards") == "user:412907733");
	CHECK(table.nextKey == 412'907'734u);
	CHECK(GroupTable::Duplicate(table, 7, "user:412907733", "Riften guards - Copy") == "user:412907734");
	CHECK(table.nextKey == 412'907'735u);

	Table read;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), read));
	CHECK(read.entries == table.entries);
	CHECK(read.nextKey == table.nextKey);
}

TEST_CASE("A group's colour left out, not text or unknown is bone white, and a known one is copied", "[groups]")
{
	Table missing;
	REQUIRE_FALSE(GroupTable::Parse(kFile, missing));
	CHECK(Find(missing, "user:2")->color == "bone-white");

	Table number;
	REQUIRE_FALSE(GroupTable::Parse(Edited(R"("name": "Whiterun guards")", R"("name": "Whiterun guards", "color": 1)"), number));
	CHECK(Find(number, "user:2")->color == "bone-white");

	Table unknown;
	REQUIRE_FALSE(GroupTable::Parse(Edited(R"("name": "Whiterun guards")", R"("name": "Whiterun guards", "color": "not-a-colour")"), unknown));
	CHECK(Find(unknown, "user:2")->color == "bone-white");

	Table kept;
	REQUIRE_FALSE(GroupTable::Parse(Edited(R"("name": "Whiterun guards")", R"("name": "Whiterun guards", "color": "Snowberry-Red")"), kept));
	CHECK(Find(kept, "user:2")->color == "snowberry-red");
	Table read;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(kept), read));
	CHECK(Find(read, "user:2")->color == "snowberry-red");

	CHECK(GroupTable::Duplicate(kept, 500, "user:2", "Whiterun guards - Copy") == "user:3");
	CHECK(Find(kept, "user:3")->color == "snowberry-red");
}

TEST_CASE("A preset's colour is written only when it differs from as installed, a user's always", "[groups]")
{
	Table table = GroupTable::Presets();
	CHECK(GroupTable::AddUser(table, 1, "Riften guards") == "user:1");
	const auto leftOut = [](const Table& a_table, std::string_view a_key) {  // no "color" in the entry's text
		const auto text = GroupTable::Serialize(a_table);
		const auto entry = text.find(std::format("\"key\": \"{}\"", a_key));
		return text.substr(entry, text.find("\"conditions\"", entry) - entry).find("\"color\"") == std::string::npos;
	};
	CHECK(leftOut(table, "Guards"));
	CHECK_FALSE(leftOut(table, "user:1"));

	GroupTable::Find(table, "Guards")->color = "jazbay-blue";
	CHECK_FALSE(leftOut(table, "Guards"));
	Table read;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), read));
	CHECK(read.entries == table.entries);
}

TEST_CASE("The right figure is the group's colour with 20% black", "[groups]")
{
	CHECK(GroupIcon::RightRgb(0xEAEAEAu) == 0xBBBBBBu);
	CHECK(GroupIcon::RightRgb(0xFFFFFFu) == 0xCCCCCCu);
	CHECK(GroupIcon::RightRgb(0) == 0u);
}

TEST_CASE("A duplicate goes right after its source with its conditions and rows", "[groups]")
{
	Table      table = Loaded();
	const auto source = *Find(table, "user:2");
	const auto sourceRows = table.rows;
	CHECK(GroupTable::Duplicate(table, 500, "user:2", "Whiterun guards - Copy") == "user:3");
	CHECK(table.nextKey == 4);

	const auto keys = Keys(table);
	const auto at = static_cast<std::size_t>(std::ranges::find(keys, "user:2") - keys.begin());
	REQUIRE(at + 1 < keys.size());
	CHECK(keys[at + 1] == "user:3");
	CHECK(*Find(table, "user:3") == Entry{ .key = "user:3", .name = "Whiterun guards - Copy", .conditions = source.conditions });
	CHECK(*Find(table, "user:2") == source);
	CHECK_FALSE(GroupTable::CheckNames(table));

	std::size_t copied = 0;
	for (const auto& stored : sourceRows) {
		CHECK(std::ranges::find(table.rows, stored) != table.rows.end());  // the source keeps its rows
		if (stored.group == "user:2") {
			auto copy = stored;
			copy.group = "user:3";
			CHECK(std::ranges::find(table.rows, copy) != table.rows.end());
			++copied;
		}
	}
	CHECK(copied == 3);
	CHECK(table.rows.size() == sourceRows.size() + copied);

	Table readBack;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), readBack));
	REQUIRE_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(table), readBack));
	CHECK(Keys(readBack) == keys);
	CHECK(readBack.rows.size() == table.rows.size());
}

TEST_CASE("A preset's duplicate is a user's group; a removed or unknown source gives none", "[groups]")
{
	Table table = Loaded();
	CHECK(GroupTable::Duplicate(table, 500, "Bandits", "Highwaymen - Copy") == "user:3");
	const auto* copy = Find(table, "user:3");
	REQUIRE(copy);
	CHECK(GroupTable::IsUser(*copy));
	CHECK(std::ranges::count(table.rows, std::string{ "user:3" }, &GroupTable::StoredRow::group) == 1);

	const auto before = table;
	CHECK(GroupTable::Duplicate(table, 500, "Commoners", "Commoners - Copy").empty());
	CHECK(GroupTable::Duplicate(table, 500, "user:9", "Gone - Copy").empty());
	CHECK(table == before);
}

TEST_CASE("Reorder puts the shown groups in order, a removed preset keeping its place", "[groups]")
{
	Table table = Loaded();
	auto  shown = Keys(table);
	std::erase(shown, "Commoners");
	std::ranges::reverse(shown);
	REQUIRE(GroupTable::Reorder(table, shown));

	const auto keys = Keys(table);
	CHECK(keys.front() == "user:2");
	CHECK(keys[keys.size() - 2] == "Commoners");
	CHECK(keys.back() == "Everyone");
	CHECK(table.rows.front().group == "user:2");  // the rows follow the list
	CHECK(table.rows.back().group == "Bandits");
}

TEST_CASE("Reorder refuses a list that is not every group not removed", "[groups]")
{
	Table      table = Loaded();
	const auto before = table;
	auto       shown = Keys(table);
	std::erase(shown, "Commoners");

	auto missing = shown;
	missing.pop_back();
	CHECK_FALSE(GroupTable::Reorder(table, missing));
	auto twice = shown;
	twice.back() = twice.front();
	CHECK_FALSE(GroupTable::Reorder(table, twice));
	auto removed = shown;
	removed.push_back("Commoners");
	CHECK_FALSE(GroupTable::Reorder(table, removed));
	auto unknown = shown;
	unknown.back() = "user:9";
	CHECK_FALSE(GroupTable::Reorder(table, unknown));
	CHECK(table == before);
}

TEST_CASE("Remove takes a user's group out for good, a preset as removed, each with its rows", "[groups]")
{
	Table table = Loaded();
	REQUIRE(GroupTable::Remove(table, "user:2"));
	CHECK_FALSE(Find(table, "user:2"));
	CHECK(table.nextKey == 3);  // never reused

	REQUIRE(GroupTable::Remove(table, "Bandits"));
	REQUIRE(Find(table, "Bandits"));
	CHECK(Find(table, "Bandits")->removed);
	CHECK(table.rows.empty());

	CHECK_FALSE(GroupTable::Remove(table, "Bandits"));
	CHECK_FALSE(GroupTable::Remove(table, "user:2"));
	CHECK_FALSE(GroupTable::Remove(table, "Pirates"));
}

TEST_CASE("Restore Presets brings the presets back as installed, in their places", "[groups]")
{
	Table table = Loaded();
	GroupTable::Find(table, "Guards")->conditions.clear();
	GroupTable::Find(table, "Guards")->color = "jazbay-blue";
	GroupTable::Find(table, "user:2")->color = "jazbay-blue";
	const auto keys = Keys(table);
	const auto restored = GroupTable::RestorePresets(table);

	CHECK(Keys(restored) == keys);
	CHECK(Find(restored, "Bandits")->name == "Bandits");
	CHECK_FALSE(Find(restored, "Commoners")->removed);
	CHECK(Find(restored, "Guards")->conditions == GroupTable::Preset(*GroupTable::PresetOf("Guards")).conditions);
	CHECK(Find(restored, "Guards")->color == GroupTable::Preset(*GroupTable::PresetOf("Guards")).color);
	CHECK(Find(restored, "user:2")->name == "Whiterun guards");
	CHECK(Find(restored, "user:2")->color == "jazbay-blue");
	CHECK(restored.rows == table.rows);
}

TEST_CASE("ClearRows takes every row off a group and leaves the rest as it was", "[groups]")
{
	Table       table = Loaded();
	const Table before = table;
	REQUIRE(GroupTable::ClearRows(table, "user:2"));
	// Its rows are gone, the one for a situation unknown here too; Bandits' stays.
	CHECK(std::ranges::find(table.rows, std::string{ "user:2" }, &GroupTable::StoredRow::group) == table.rows.end());
	REQUIRE(table.rows.size() == 1);
	CHECK(table.rows.front().group == "Bandits");
	CHECK_FALSE(GroupTable::HasOutfit(table, "user:2"));
	// The list, the names and the conditions stay.
	CHECK(table.entries == before.entries);
	CHECK(table.nextKey == before.nextKey);

	REQUIRE(GroupTable::ClearRows(table, "user:2"));  // a group with no row: nothing to take
	CHECK(table.rows.size() == 1);

	const Table copy = table;
	CHECK_FALSE(GroupTable::ClearRows(table, "Commoners"));  // removed
	CHECK_FALSE(GroupTable::ClearRows(table, "user:7"));     // not on the list
	CHECK(table == copy);

	Table readBack;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), readBack));
	REQUIRE_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(table), readBack));
	CHECK(readBack.rows == table.rows);
}

TEST_CASE("ForgetOutfit takes an outfit off every row, a row left empty with it", "[groups]")
{
	Table table = Loaded();
	REQUIRE(GroupTable::ForgetOutfit(table, 4));
	const auto town = std::ranges::find(table.rows, std::string{ "Town" }, &GroupTable::StoredRow::situation);
	REQUIRE(town != table.rows.end());
	CHECK(town->row.outfits == std::vector<std::uint32_t>{ 3 });
	CHECK(OutfitRows::ChanceOf(town->row, 4) == OutfitRows::kDefaultChance);
	CHECK(town->excludedRefs.size() == 1);  // outfit 3's stay

	REQUIRE(GroupTable::ForgetOutfit(table, 7));
	CHECK(std::ranges::find(table.rows, std::string{ "Bandits" }, &GroupTable::StoredRow::group) == table.rows.end());
	CHECK(table.rows.size() == 3);
	CHECK_FALSE(GroupTable::ForgetOutfit(table, 99));

	Table other = Loaded();
	REQUIRE(GroupTable::ForgetOutfit(other, 3));
	const auto left = std::ranges::find(other.rows, std::string{ "Town" }, &GroupTable::StoredRow::situation);
	REQUIRE(left != other.rows.end());
	CHECK(left->excludedRefs.empty());  // they go with it
	Table readBack;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(other), readBack));
	CHECK_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(other), readBack));
}

TEST_CASE("ForgetPieces drops an outfit's items left off by plugin and FormID, a plugin not loaded's too", "[groups]")
{
	Table                                  table = Loaded();
	const std::vector<PieceFile::PieceRef> helmet{ { "SKYRIM.ESM", 0x13911, "" } };  // case and name aside, the same item
	CHECK_FALSE(GroupTable::ForgetPieces(table, 4, helmet));                         // outfit 4 leaves nothing off
	REQUIRE(GroupTable::ForgetPieces(table, 3, helmet));
	const auto town = std::ranges::find(table.rows, std::string{ "Town" }, &GroupTable::StoredRow::situation);
	REQUIRE(town != table.rows.end());
	REQUIRE(town->excludedRefs.size() == 1);
	CHECK(town->excludedRefs[0].pieces == std::vector<PieceFile::PieceRef>{ { "Gone.esp", 0x801, "Lost Boots" } });

	const std::vector<PieceFile::PieceRef> boots{ { "Gone.esp", 0x801, "Lost Boots" } };
	REQUIRE(GroupTable::ForgetPieces(table, 3, boots));
	CHECK(town->excludedRefs.empty());  // none left: the entry goes
	CHECK(town->row.outfits == std::vector<std::uint32_t>{ 3, 4 });
	Table readBack;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), readBack));
	CHECK_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(table), readBack));
}

TEST_CASE("KeepHeldPieces drops the items left off that their outfit no longer holds", "[groups]")
{
	Table      table = Loaded();
	const auto holdsAll = [](std::uint32_t, const PieceFile::PieceRef&) { return true; };
	CHECK(GroupTable::KeepHeldPieces(table, holdsAll) == 0);
	const auto town = std::ranges::find(table.rows, std::string{ "Town" }, &GroupTable::StoredRow::situation);
	REQUIRE(town != table.rows.end());
	REQUIRE(town->excludedRefs.size() == 1);
	const auto before = town->excludedRefs[0].pieces.size();

	// Outfit 3 holds the boots of the plugin not loaded alone.
	const auto holdsBoots = [](std::uint32_t a_outfit, const PieceFile::PieceRef& a_piece) { return a_outfit != 3 || a_piece.localID == 0x801; };
	CHECK(GroupTable::KeepHeldPieces(table, holdsBoots) == before - 1);
	REQUIRE(town->excludedRefs.size() == 1);
	CHECK(town->excludedRefs[0].pieces == std::vector<PieceFile::PieceRef>{ { "Gone.esp", 0x801, "Lost Boots" } });

	const auto holdsNone = [](std::uint32_t, const PieceFile::PieceRef&) { return false; };
	CHECK(GroupTable::KeepHeldPieces(table, holdsNone) >= 1);
	CHECK(town->excludedRefs.empty());  // none left: the entry goes
	CHECK(town->row.outfits == std::vector<std::uint32_t>{ 3, 4 });
}

TEST_CASE("StoredForm keeps a random row whole and a fixed one's worn base and layer alone", "[groups]")
{
	OutfitRows::Row row{ .outfits = { 3, 4, 5, 6 }, .random = true, .chosen = 4, .chosenLayer = 6 };
	OutfitRows::SetChance(row, 5, 0);
	OutfitRows::SetExcluded(row, 3, { 0x12 });
	OutfitRows::SetExcluded(row, 6, { 0x61 });
	auto stored = GroupTable::StoredForm(row);
	CHECK(stored.outfits == std::vector<std::uint32_t>{ 3, 4, 5, 6 });
	CHECK(stored.random);
	CHECK(OutfitRows::ChanceOf(stored, 5) == 0);
	CHECK(stored.chosen == 0);
	CHECK(stored.chosenLayer == 0);
	CHECK(stored.excluded == row.excluded);

	row.random = false;
	stored = GroupTable::StoredForm(row);
	CHECK(stored.outfits == std::vector<std::uint32_t>{ 4, 6 });
	CHECK_FALSE(stored.random);
	CHECK(stored.chances.empty());
	CHECK(stored.chosen == 0);
	CHECK(OutfitRows::ExcludedOf(stored, 3).empty());  // off the list
	CHECK(OutfitRows::ExcludedOf(stored, 6) == std::vector<std::uint32_t>{ 0x61 });
}

TEST_CASE("SetRows replaces a group's rows by situation, adds new ones and drops empty ones", "[groups]")
{
	Table                                    table = Loaded();
	const std::vector<GroupTable::StoredRow> rows{ { .situation = "Town", .row = { .outfits = { 8 } } }, { .situation = "Default", .row = {} },
		{ .situation = "Rain", .row = { .outfits = { 9 }, .random = true } } };
	REQUIRE(GroupTable::SetRows(table, "user:2", rows));
	const auto rowOf = [&table](std::string_view a_group, std::string_view a_situation) {
		const auto found = std::ranges::find_if(table.rows, [&](const GroupTable::StoredRow& a_row) { return a_row.group == a_group && a_row.situation == a_situation; });
		return found != table.rows.end() ? &found->row : nullptr;
	};
	REQUIRE(rowOf("user:2", "Town"));
	CHECK(rowOf("user:2", "Town")->outfits == std::vector<std::uint32_t>{ 8 });
	CHECK_FALSE(rowOf("user:2", "Town")->random);
	CHECK_FALSE(rowOf("user:2", "Default"));
	REQUIRE(rowOf("user:2", "Rain"));
	CHECK(rowOf("user:2", "user:9"));  // a situation unknown here is kept
	CHECK(rowOf("Bandits", "Default"));
	// The rows stay by group in the list's order: Bandits' first.
	CHECK(table.rows.front().group == "Bandits");

	Table copy = table;
	CHECK_FALSE(GroupTable::SetRows(table, "Commoners", rows));  // removed
	CHECK_FALSE(GroupTable::SetRows(table, "user:7", rows));     // not on the list
	CHECK(table == copy);

	Table readBack;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), readBack));
	REQUIRE_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(table), readBack));
	CHECK(readBack.rows.size() == table.rows.size());
	for (const auto& stored : table.rows) {
		CHECK(std::ranges::find(readBack.rows, stored) != readBack.rows.end());
	}
}

TEST_CASE("SetRows keeps the items left off of the outfits on each row given", "[groups]")
{
	Table                                    table = Loaded();
	const PieceFile::PieceRef                helmet{ "Skyrim.esm", 0x13911, "Iron Helmet" };
	const std::vector<GroupTable::StoredRow> rows{ { .situation = "Town",
		.row = { .outfits = { 4 } },
		.excludedRefs = { { .outfit = 3, .pieces = { helmet } }, { .outfit = 4, .pieces = { helmet } } } } };
	REQUIRE(GroupTable::SetRows(table, "user:2", rows));
	const auto town = std::ranges::find_if(table.rows, [](const GroupTable::StoredRow& a_row) { return a_row.group == "user:2" && a_row.situation == "Town"; });
	REQUIRE(town != table.rows.end());
	REQUIRE(town->excludedRefs.size() == 1);  // outfit 3's left with it
	CHECK(town->excludedRefs[0].outfit == 4);

	Table readBack;
	REQUIRE_FALSE(GroupTable::Parse(GroupTable::Serialize(table), readBack));
	REQUIRE_FALSE(GroupTable::ParseRows(GroupTable::SerializeRows(table), readBack));
	CHECK(readBack.rows == table.rows);
}
