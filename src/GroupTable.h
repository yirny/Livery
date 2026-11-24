// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupFactions.h"
#include "GroupRules.h"
#include "OutfitRows.h"
#include "PieceFile.h"
#include "SituationTable.h"
#include "Utils.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

// The NPC groups as groups.json keeps them (docs/npc-groups.md §4): every group's key, name,
// removed flag and conditions in the window's order, and the groups' outfit rows, kept apart by
// group key then situation key so the rows alone can move to the co-save later; and the rules
// that need no game: the presets as installed, the file's parse and write. GroupStore keeps the
// table and writes the file; the unit tests reach this header.
//
//   { "version": 1, "nextKey": 2,
//     "groups": [ { "key": "Everyone", "name": "Everyone", "removed": false, "conditions": [ ... ] },
//                 { "key": "user:1", "name": "Whiterun guards", "conditions": [ ... ] } ],
//     "rows": { "user:1": { "Default": { "outfits": [12], "random": false },
//                           "Town": { "outfits": [3, 4], "random": true, "chances": { "4": 150 } } } } }
// (the conditions: GroupRules::ToJson). An entry's other fields are ignored.
namespace GroupTable
{
	inline constexpr int kVersion = 1;  // the newest "version" this code reads and writes

	struct Entry
	{
		std::string                  key;              // a preset's (GroupFactions::kPresets) or a user's (`user:<n>`)
		std::string                  name;             // as the file keeps it: a preset not renamed keeps its key
		bool                         removed = false;  // a preset's; a user's group leaves the table when removed
		std::vector<GroupRules::Row> conditions;

		friend bool operator==(const Entry&, const Entry&) = default;
	};

	inline bool IsUser(const Entry& a_entry)
	{
		return SituationTable::UserKeyNumber(a_entry.key).has_value();
	}

	// A group's outfit row for one situation: its outfits, random flag and selection chances.
	// `chosen` and `chosenLayer` are never stored: with random off the row wears the first base
	// and the first layer on its list, and with random on each member keeps their own picks.
	struct StoredRow
	{
		std::string     group;      // the group's key
		std::string     situation;  // the situation's key (Situations::Name, or a user's); kept and written back when unknown
		OutfitRows::Row row;

		friend bool operator==(const StoredRow&, const StoredRow&) = default;
	};

	struct Table
	{
		std::vector<Entry>     entries;      // the window's list top to bottom: the lowest that fits gives a row
		std::vector<StoredRow> rows;         // by group in the list's order, each group's by situation key
		std::uint32_t          nextKey = 1;  // the number the next user's group's key takes (SituationTable::UserKey); never reused

		friend bool operator==(const Table&, const Table&) = default;
	};

	// As Livery installs it: named as its key, with its conditions as installed.
	inline Entry Preset(const GroupFactions::Preset& a_preset)
	{
		return { .key = std::string{ a_preset.key }, .name = std::string{ a_preset.key }, .conditions = GroupFactions::PresetRows(a_preset) };
	}

	inline Table Presets()
	{
		Table table;
		for (const auto& preset : GroupFactions::kPresets) {
			table.entries.push_back(Preset(preset));
		}
		return table;
	}

	// The installed preset with key `a_key`, or nullptr.
	inline const GroupFactions::Preset* PresetOf(std::string_view a_key)
	{
		const auto found = std::ranges::find(GroupFactions::kPresets, a_key, &GroupFactions::Preset::key);
		return found != GroupFactions::kPresets.end() ? &*found : nullptr;
	}

	// Why the names break the rules, or nullopt: every name has text, and no two groups not
	// removed share one (ASCII case ignored). A sentence in English, for the log.
	inline std::optional<std::string> CheckNames(const Table& a_table)
	{
		const auto& entries = a_table.entries;
		for (const auto& entry : entries) {
			if (ExampleMod::TrimWhitespace(entry.name).empty()) {
				return std::format("The group \"{}\" has no name.", entry.key);
			}
		}
		for (std::size_t i = 0; i < entries.size(); ++i) {
			for (std::size_t j = i + 1; j < entries.size() && !entries[i].removed; ++j) {
				if (!entries[j].removed && ExampleMod::CaseInsensitiveEqual(entries[i].name, entries[j].name)) {
					return std::format("Two groups are named \"{}\".", entries[j].name);
				}
			}
		}
		return std::nullopt;
	}

	// Whether the group holds a hostile faction (GroupFactions::kHostile) in a Faction row not
	// turned around: Commoners' `is none of` row leaves them out and holds none.
	inline bool HoldsHostile(const Entry& a_entry)
	{
		return std::ranges::any_of(a_entry.conditions, [](const GroupRules::Row& a_row) {
			return a_row.kind == GroupRules::Kind::kFaction && !a_row.negated && std::ranges::any_of(GroupFactions::kHostile, [&a_row](const GroupFactions::FactionRef& a_hostile) {
				return std::ranges::find(a_row.forms, GroupFactions::FormOf(a_hostile)) != a_row.forms.end();
			});
		});
	}

	// Whether the group with key `a_key` has an outfit in at least one row.
	inline bool HasOutfit(const Table& a_table, std::string_view a_key)
	{
		return std::ranges::any_of(a_table.rows, [a_key](const StoredRow& a_row) { return a_row.group == a_key && !a_row.row.outfits.empty(); });
	}

	// Whether the group can dress (docs/npc-groups.md §5): it is not removed, has an outfit in at
	// least one row, and holds no hostile faction unless `a_hostileAllowed` (the hostile setting).
	inline bool CanDress(const Table& a_table, const Entry& a_entry, bool a_hostileAllowed)
	{
		return !a_entry.removed && HasOutfit(a_table, a_entry.key) && (a_hostileAllowed || !HoldsHostile(a_entry));
	}

	namespace Detail
	{
		// A group's conditions; the entry's stay when `a_required` is false and they are left out
		// (a preset keeps them as installed).
		inline std::optional<std::string> ParseConditions(const nlohmann::json& a_json, std::size_t a_position, bool a_required, Entry& a_entry)
		{
			const auto conditions = a_json.find("conditions");
			if (conditions == a_json.end()) {
				return a_required ? std::optional{ std::format("Group {} has no conditions.", a_position) } : std::nullopt;
			}
			if (auto problem = GroupRules::ParseRows(*conditions, a_entry.conditions)) {
				return std::format("Group {}: {}", a_position, *problem);
			}
			return std::nullopt;
		}

		// A preset's entry: its name, removed flag and conditions, each as installed when left out.
		inline std::optional<std::string> ParsePreset(const nlohmann::json& a_json, const GroupFactions::Preset& a_preset, std::size_t a_position, Entry& a_entry)
		{
			a_entry = Preset(a_preset);
			const auto name = a_json.find("name");
			const auto removed = a_json.find("removed");
			if ((name != a_json.end() && !name->is_string()) || (removed != a_json.end() && !removed->is_boolean())) {
				return std::format("Group {} has a name that is not text, or a removed that is not true or false.", a_position);
			}
			if (name != a_json.end()) {
				a_entry.name = name->get<std::string>();
			}
			if (removed != a_json.end()) {
				a_entry.removed = removed->get<bool>();
			}
			return ParseConditions(a_json, a_position, false, a_entry);
		}

		// A user's group: its key's number is below the file's nextKey; its name and conditions
		// are required.
		inline std::optional<std::string> ParseUser(const nlohmann::json& a_json, const std::string& a_key, std::uint32_t a_number,
			std::size_t a_position, std::uint32_t a_nextKey, Entry& a_entry)
		{
			if (a_number >= a_nextKey) {
				return std::format("Group {} has the key \"{}\", not below nextKey.", a_position, a_key);
			}
			const auto name = a_json.find("name");
			if (name == a_json.end() || !name->is_string()) {
				return std::format("Group {} has no name.", a_position);
			}
			a_entry = Entry{ .key = a_key, .name = name->get<std::string>() };
			return ParseConditions(a_json, a_position, true, a_entry);
		}

		// One entry of the group list, added after those read before it; each key once.
		inline std::optional<std::string> ParseEntry(const nlohmann::json& a_json, std::size_t a_position, Table& a_table)
		{
			const auto key = a_json.is_object() ? a_json.find("key") : a_json.end();
			if (!a_json.is_object() || key == a_json.end() || !key->is_string()) {
				return std::format("Group {} has no key.", a_position);
			}
			const auto text = key->get<std::string>();
			if (std::ranges::find(a_table.entries, text, &Entry::key) != a_table.entries.end()) {
				return std::format("Group {} has the key of an earlier one.", a_position);
			}
			Entry                      entry;
			std::optional<std::string> problem;
			if (const auto number = SituationTable::UserKeyNumber(text)) {
				problem = ParseUser(a_json, text, *number, a_position, a_table.nextKey, entry);
			} else if (const auto* preset = PresetOf(text)) {
				problem = ParsePreset(a_json, *preset, a_position, entry);
			} else {
				problem = std::format("Group {} has the unknown key \"{}\".", a_position, text);
			}
			if (!problem) {
				a_table.entries.push_back(std::move(entry));
			}
			return problem;
		}

		// An outfit id written as a JSON key ("4"): decimal digits, kFirstId up.
		inline std::optional<std::uint32_t> ParseIdKey(std::string_view a_key)
		{
			std::uint32_t id = 0;
			const auto [end, error] = std::from_chars(a_key.data(), a_key.data() + a_key.size(), id);
			if (error != std::errc{} || end != a_key.data() + a_key.size() || id < PieceFile::kFirstId) {
				return std::nullopt;
			}
			return id;
		}

		// One situation's row of a group: its outfits (ids, each once), random, and the chances
		// other than the default by outfit id (each on the list, 0 to OutfitRows::kMaxChance).
		// Returns why it cannot be read, as the end of a sentence, or nullopt.
		inline std::optional<std::string> ParseOutfitRow(const nlohmann::json& a_json, OutfitRows::Row& a_row)
		{
			if (!a_json.is_object()) {
				return "is not a JSON object.";
			}
			const auto outfits = a_json.find("outfits");
			if (outfits == a_json.end() || !outfits->is_array()) {
				return "has no outfit list.";
			}
			for (const auto& value : *outfits) {
				std::uint32_t id = 0;
				if (!PieceFile::ReadId(&value, id)) {
					return "has an outfit that is not an id.";
				}
				if (std::ranges::find(a_row.outfits, id) != a_row.outfits.end()) {
					return "lists an outfit twice.";
				}
				a_row.outfits.push_back(id);
			}
			if (const auto random = a_json.find("random"); random != a_json.end()) {
				if (!random->is_boolean()) {
					return "has a random that is not true or false.";
				}
				a_row.random = random->get<bool>();
			}
			const auto chances = a_json.find("chances");
			if (chances == a_json.end()) {
				return std::nullopt;
			}
			if (!chances->is_object()) {
				return "has chances that are not an object.";
			}
			for (const auto& [key, value] : chances->items()) {
				const auto id = ParseIdKey(key);
				if (!id || std::ranges::find(a_row.outfits, *id) == a_row.outfits.end()) {
					return "has a chance for an outfit not on its list.";
				}
				if (!value.is_number_unsigned() || value.get<std::uint64_t>() > OutfitRows::kMaxChance) {
					return std::format("has a chance that is not 0 to {}.", OutfitRows::kMaxChance);
				}
				OutfitRows::SetChance(a_row, *id, static_cast<std::uint8_t>(value.get<std::uint64_t>()));
			}
			return std::nullopt;
		}

		// The groups' rows, each of a group the list holds. None when the file leaves them out.
		inline std::optional<std::string> ParseRows(const nlohmann::json& a_json, Table& a_table)
		{
			const auto rows = a_json.find("rows");
			if (rows == a_json.end()) {
				return std::nullopt;
			}
			if (!rows->is_object()) {
				return "Its rows are not an object.";
			}
			for (const auto& [group, situations] : rows->items()) {
				if (std::ranges::find(a_table.entries, group, &Entry::key) == a_table.entries.end()) {
					return std::format("It has rows for the group \"{}\", which its list does not hold.", group);
				}
				if (!situations.is_object()) {
					return std::format("The rows of the group \"{}\" are not an object.", group);
				}
				for (const auto& [situation, json] : situations.items()) {
					StoredRow stored{ .group = group, .situation = situation };
					if (situation.empty()) {
						return std::format("The group \"{}\" has a row without a situation key.", group);
					}
					if (auto problem = ParseOutfitRow(json, stored.row)) {
						return std::format("The {} row of the group \"{}\" {}", situation, group, *problem);
					}
					a_table.rows.push_back(std::move(stored));
				}
			}
			return std::nullopt;
		}

		// The file's version, 1 to kVersion, and its nextKey. Returns why it cannot be read, or
		// nullopt.
		inline std::optional<std::string> ParseHeader(const nlohmann::json& a_json, Table& a_table)
		{
			const auto version = a_json.find("version");
			if (version == a_json.end() || !version->is_number_integer() || version->get<std::int64_t>() < 1 || version->get<std::int64_t>() > kVersion) {
				return std::format("Its version is not {} or an earlier one.", kVersion);
			}
			const auto next = a_json.find("nextKey");
			if (next == a_json.end() || !next->is_number_unsigned() || next->get<std::uint64_t>() < 1 || next->get<std::uint64_t>() > 999'999'999) {
				return "It has no nextKey.";
			}
			a_table.nextKey = static_cast<std::uint32_t>(next->get<std::uint64_t>());
			return std::nullopt;
		}

		// The presets the file lacks go at the top of the list, as installed in the installed
		// order, so they win over none of its groups (a newer Livery's preset, a hand-edited file).
		inline void AddMissingPresets(Table& a_table)
		{
			std::vector<Entry> missing;
			for (const auto& preset : GroupFactions::kPresets) {
				if (std::ranges::find(a_table.entries, preset.key, &Entry::key) == a_table.entries.end()) {
					missing.push_back(Preset(preset));
				}
			}
			a_table.entries.insert(a_table.entries.begin(), missing.begin(), missing.end());
		}

		// The list's place of the group a row is for, which orders the rows.
		inline std::size_t PlaceOf(const Table& a_table, const std::string& a_group)
		{
			return static_cast<std::size_t>(std::ranges::find(a_table.entries, a_group, &Entry::key) - a_table.entries.begin());
		}
	}

	// Reads groups.json's text into `a_table`. An empty file (nothing but whitespace) is read as
	// no file: the presets. All or nothing otherwise: one entry or row this version cannot read
	// (an unknown key or condition, a field of another type, rows of a group the list does not
	// hold) or a name rule broken (CheckNames) makes the whole file unusable, so a rewrite never
	// drops what this version could not read; `a_table` is then the presets. A situation key is
	// not checked: a row for a situation this session does not have is kept. Returns why, as a
	// sentence, or nullopt.
	inline std::optional<std::string> Parse(std::string_view a_text, Table& a_table)
	{
		a_table = Presets();
		if (ExampleMod::TrimWhitespace(a_text).empty()) {
			return std::nullopt;
		}
		const auto                 json = nlohmann::json::parse(a_text, nullptr, false);
		Table                      table;
		std::optional<std::string> problem;
		if (json.is_discarded()) {
			problem = "It is not valid JSON.";
		} else if (!json.is_object()) {
			problem = "It is not a JSON object.";
		} else if (auto header = Detail::ParseHeader(json, table)) {
			problem = std::move(header);
		} else if (const auto list = json.find("groups"); list == json.end() || !list->is_array()) {
			problem = "It has no group list.";
		} else {
			for (std::size_t i = 0; i < list->size() && !problem; ++i) {
				problem = Detail::ParseEntry((*list)[i], i + 1, table);
			}
			if (!problem) {
				problem = Detail::ParseRows(json, table);
			}
			if (!problem) {
				Detail::AddMissingPresets(table);  // before the names: a user's group may take a missing preset's
				problem = CheckNames(table);
			}
		}
		if (problem) {
			return problem;
		}
		std::ranges::stable_sort(table.rows, {}, [&table](const StoredRow& a_row) { return Detail::PlaceOf(table, a_row.group); });
		a_table = std::move(table);
		return std::nullopt;
	}

	// groups.json's text: the list top to bottom, every preset and every user's group, every
	// field written; then each group's rows that hold an outfit, in the list's order.
	// Contract: dump replaces bytes that are not UTF-8 instead of throwing.
	inline std::string Serialize(const Table& a_table)
	{
		constexpr int kIndent = 2;  // spaces per level, for people reading the file

		auto groups = nlohmann::ordered_json::array();
		for (const auto& entry : a_table.entries) {
			nlohmann::ordered_json json{ { "key", entry.key }, { "name", entry.name } };
			if (!IsUser(entry)) {
				json["removed"] = entry.removed;
			}
			json["conditions"] = GroupRules::ToJson(entry.conditions);
			groups.push_back(std::move(json));
		}
		auto rows = nlohmann::ordered_json::object();
		for (const auto& entry : a_table.entries) {
			for (const auto& stored : a_table.rows) {
				if (stored.group != entry.key || stored.row.outfits.empty()) {
					continue;
				}
				nlohmann::ordered_json json{ { "outfits", stored.row.outfits }, { "random", stored.row.random } };
				if (!stored.row.chances.empty()) {
					auto chances = nlohmann::ordered_json::object();
					for (const auto& chance : stored.row.chances) {
						chances[std::to_string(chance.outfit)] = chance.value;
					}
					json["chances"] = std::move(chances);
				}
				rows[entry.key][stored.situation] = std::move(json);
			}
		}
		nlohmann::ordered_json json{ { "version", kVersion }, { "nextKey", a_table.nextKey }, { "groups", std::move(groups) }, { "rows", std::move(rows) } };
		return json.dump(kIndent, ' ', false, nlohmann::ordered_json::error_handler_t::replace) + '\n';
	}
}
