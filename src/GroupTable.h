// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupFactions.h"
#include "GroupRules.h"
#include "OutfitIcons.h"
#include "OutfitRows.h"
#include "PieceFile.h"
#include "SituationTable.h"
#include "Strings.h"
#include "Utils.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

// The NPC groups as two files keep them (docs/npc-groups.md §4): groups.json, every group's key,
// name, colour, removed flag and conditions in the window's order, which hold no outfit id and so can go
// to another installation as they are; and group-rows.json, the groups' outfit rows by group key
// then situation key, which name library outfits by id. The rules that need no game: the presets
// as installed, the files' parse and write. GroupStore keeps the table and writes the files; the
// unit tests reach this header.
//
// groups.json:
//   { "version": 1, "nextKey": 412907734,
//     "groups": [ { "key": "Everyone", "name": "Everyone", "removed": false, "conditions": [ ... ] },
//                 { "key": "user:412907733", "name": "Whiterun guards", "color": "snowberry-red", "conditions": [ ... ] } ] }
// group-rows.json:
//   { "version": 1,
//     "rows": { "user:412907733": { "Default": { "outfits": [12], "random": false,
//                                                "excluded": { "12": [ { "plugin": "Skyrim.esm", "formId": "0x013911", "name": "Iron Helmet" } ] } },
//                                   "Town": { "outfits": [3, 4], "random": true, "chances": { "4": 150 } } } } }
// (the conditions: GroupRules::ToJson; the items: PieceFile::ToJson). `color` left out, not text,
// or not a palette key is a preset's as installed, bone white for a user's group; a preset's is
// written only when it differs from that. An entry's other fields are ignored.
//
// FILE MAP
//   Table  - Entry / StoredRow / Table, the presets
//   Names  - a preset's name shown in the chosen language, the reserved names, the names' rule,
//            Restore Presets' change lines; the dressing's rules
//   Detail - the files' parse, piece by piece
//   File   - Parse / Serialize (groups.json), ParseRows / SerializeRows (group-rows.json)
//   Edits  - what GroupStore applies to a copy of its table before the write
namespace GroupTable
{
	// --- Table ------------------------------------------------------------------

	// The "version" of groups.json and of group-rows.json this code reads and writes; a newer one
	// is refused, so it is never written away.
	inline constexpr int kVersion = 1;
	inline constexpr int kRowsVersion = 1;

	struct Entry
	{
		std::string                  key;              // a preset's (GroupFactions::kPresets) or a user's (`user:<n>`)
		std::string                  name;             // as the file keeps it: a preset not renamed keeps its key
		bool                         removed = false;  // a preset's; a user's group leaves the table when removed
		std::vector<GroupRules::Row> conditions;
		std::string                  color{ std::string{ OutfitIcons::kDefaultColor } };  // an OutfitIcons palette key

		friend bool operator==(const Entry&, const Entry&) = default;
	};

	// `a_color` in lower case when it is a palette key, ASCII case ignored; else none.
	inline std::optional<std::string> PaletteKey(std::string_view a_color)
	{
		std::string color{ a_color };
		for (char& letter : color) {
			if (letter >= 'A' && letter <= 'Z') {
				letter = static_cast<char>(letter - 'A' + 'a');
			}
		}
		return OutfitIcons::ColorOrder(color) < OutfitIcons::kColors.size() ? std::optional{ std::move(color) } : std::nullopt;
	}

	// `a_color` when it is a palette key, ASCII case ignored; bone white otherwise.
	inline std::string KeptColor(std::string_view a_color)
	{
		return PaletteKey(a_color).value_or(std::string{ OutfitIcons::kDefaultColor });
	}

	inline bool IsUser(const Entry& a_entry)
	{
		return SituationTable::UserKeyNumber(a_entry.key).has_value();
	}

	// The items an outfit on a group's row leaves off, as group-rows.json keeps them: by plugin and
	// FormID within it (PieceFile::PieceRef), so they survive load order changes; one whose
	// plugin is not loaded stays.
	struct ExcludedRefs
	{
		std::uint32_t                    outfit = 0;  // on the row's list
		std::vector<PieceFile::PieceRef> pieces;      // never empty

		friend bool operator==(const ExcludedRefs&, const ExcludedRefs&) = default;
	};

	// A group's outfit row for one situation: its outfits, random flag, selection chances and the
	// items each outfit leaves off. `chosen` and `chosenLayer` are never stored: with random off
	// the row wears the first base and the first layer on its list, and with random on each
	// member keeps their own picks.
	struct StoredRow
	{
		std::string     group;      // the group's key; kept and written back when the list does not hold it
		std::string     situation;  // the situation's key (Situations::Name, or a user's); kept and written back when unknown
		OutfitRows::Row row;        // `excluded` holds the FormIDs of `excludedRefs` in this game's load order (GroupStore); Parse leaves it empty
		// What the file keeps of the items left off, one per outfit on `row`'s list that leaves
		// any off, in ascending outfit order.
		std::vector<ExcludedRefs> excludedRefs;

		friend bool operator==(const StoredRow&, const StoredRow&) = default;
	};

	// A group's rows outlive it in group-rows.json when the two files part (groups.json replaced,
	// or the second of a change's two writes failed): `rows` keeps them, never worn or shown, and
	// writes them back. nextKey never hands their key out again (SituationTable::NextKeyNumber).
	struct Table
	{
		std::vector<Entry>     entries;      // groups.json: the window's list top to bottom, the lowest that fits gives a row
		std::vector<StoredRow> rows;         // group-rows.json: by group in the list's order (the others' last), each group's by situation key
		std::uint32_t          nextKey = 1;  // the number the next user's group's key takes (SituationTable::UserKey); never reused

		friend bool operator==(const Table&, const Table&) = default;
	};

	// As Livery installs it: named as its key, in its colour, with its conditions as installed.
	inline Entry Preset(const GroupFactions::Preset& a_preset)
	{
		return { .key = std::string{ a_preset.key },
			.name = std::string{ a_preset.key },
			.conditions = GroupFactions::PresetRows(a_preset),
			.color = std::string{ a_preset.color } };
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

	// --- Names ------------------------------------------------------------------
	//
	// As situations.json keeps a preset situation's (SituationTable's Names): the file keeps a
	// preset's name in English, its key, while the user has not renamed it, whatever the
	// language. Such a name is shown in the chosen language (DisplayName), and one the window
	// hands back unchanged is stored as the key again (StoredName).

	// The presets' names as installed, in GroupFactions::kPresets' order; in English, its key.
	inline constexpr std::array<Strings::Text, GroupFactions::kPresets.size()> kPresetNames{ Strings::Text::kGroupPresetEveryone,
		Strings::Text::kGroupPresetCommoners, Strings::Text::kGroupPresetGuards, Strings::Text::kGroupPresetBandits };

	// The place of the installed preset with key `a_key` in GroupFactions::kPresets, or nullopt.
	inline std::optional<std::size_t> PresetIndex(std::string_view a_key)
	{
		const auto* preset = PresetOf(a_key);
		return preset ? std::optional{ static_cast<std::size_t>(preset - GroupFactions::kPresets.data()) } : std::nullopt;
	}

	// The name shown for `a_entry`: a preset still named as installed in the language of
	// `a_lookup`, any other as the file keeps it.
	inline std::string DisplayName(const Entry& a_entry, SituationTable::Lookup a_lookup = Strings::Get)
	{
		if (const auto index = PresetIndex(a_entry.key); index && a_entry.name == a_entry.key) {
			return a_lookup(kPresetNames[*index]);
		}
		return a_entry.name;
	}

	// The name the file keeps for `a_name`, as the window gives it for the group with key
	// `a_key`: a preset's name as installed in the language of `a_lookup` is its key.
	inline std::string StoredName(std::string_view a_key, std::string a_name, SituationTable::Lookup a_lookup = Strings::Get)
	{
		if (const auto index = PresetIndex(a_key); index && a_name == a_lookup(kPresetNames[*index])) {
			return std::string{ a_key };
		}
		return a_name;
	}

	// Whether `a_name` is the name as installed of a preset other than the group with key `a_key`
	// ("" for a new group), as its key or as shown in the language of `a_lookup` (ASCII case
	// ignored). Such a name is kept for its preset, a removed one too, so Restore Presets never
	// meets two groups of one name. Only a name being given is refused for it: a file written by
	// hand may hold one, which Parse still reads.
	inline bool IsReservedName(std::string_view a_key, std::string_view a_name, SituationTable::Lookup a_lookup = Strings::Get)
	{
		for (std::size_t i = 0; i < GroupFactions::kPresets.size(); ++i) {
			const auto key = GroupFactions::kPresets[i].key;
			if (key != a_key && (ExampleMod::CaseInsensitiveEqual(a_name, key) || ExampleMod::CaseInsensitiveEqual(a_name, a_lookup(kPresetNames[i])))) {
				return true;
			}
		}
		return false;
	}

	// Why the names break the rules, or nullopt: every name has text, and no two groups not
	// removed share one, as the file keeps it or as shown in the language of `a_lookup` (ASCII
	// case ignored). A sentence in that language: for the window, and with Strings::English for
	// the log.
	inline std::optional<std::string> CheckNames(const Table& a_table, SituationTable::Lookup a_lookup = Strings::Get)
	{
		const auto&              entries = a_table.entries;
		std::vector<std::string> shown;
		for (const auto& entry : entries) {
			if (ExampleMod::TrimWhitespace(entry.name).empty()) {
				return a_lookup(Strings::Text::kNeedName);
			}
			shown.push_back(DisplayName(entry, a_lookup));
		}
		for (std::size_t i = 0; i < entries.size(); ++i) {
			for (std::size_t j = i + 1; j < entries.size() && !entries[i].removed; ++j) {
				if (!entries[j].removed &&
					(ExampleMod::CaseInsensitiveEqual(entries[i].name, entries[j].name) || ExampleMod::CaseInsensitiveEqual(shown[i], shown[j]))) {
					return std::vformat(a_lookup(Strings::Text::kGroupNameTaken), std::make_format_args(shown[j]));
				}
			}
		}
		return std::nullopt;
	}

	// What Restore Presets changes, one line per preset that differs from as installed, in the
	// list's order, each under its name now (DisplayName), in the words of SituationTable's
	// RestoreChanges: "Bandits: restored" for a removed one, else "Guards: name reset",
	// "conditions reset" or "name and conditions reset", then "Guards: icon color reset" when its
	// colour differs. Empty while every preset is as installed.
	inline std::vector<std::string> RestoreChanges(const Table& a_table)
	{
		using Strings::Text;
		std::vector<std::string> lines;
		for (const auto& entry : a_table.entries) {
			const auto* preset = PresetOf(entry.key);
			if (!preset) {
				continue;
			}
			const auto installed = Preset(*preset);
			const bool renamed = entry.name != installed.name;
			const bool ruled = entry.conditions != installed.conditions;
			if (entry.removed) {
				lines.push_back(Strings::Format(Text::kRestoreLineRestored, DisplayName(entry)));
			} else if (renamed && ruled) {
				lines.push_back(Strings::Format(Text::kRestoreLineBoth, DisplayName(entry)));
			} else if (renamed) {
				lines.push_back(Strings::Format(Text::kRestoreLineName, DisplayName(entry)));
			} else if (ruled) {
				lines.push_back(Strings::Format(Text::kRestoreLineConditions, DisplayName(entry)));
			}
			if (!entry.removed && entry.color != installed.color) {
				lines.push_back(Strings::Format(Text::kRestoreLineColor, DisplayName(entry)));
			}
		}
		return lines;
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

		// `color` when it is a palette key. Left out, not text, or unknown, the entry's stays (a
		// preset's as installed, bone white for a user's group), and the file still loads; the next
		// write drops such a value.
		inline void ReadColor(const nlohmann::json& a_json, Entry& a_entry)
		{
			const auto found = a_json.find("color");
			if (found == a_json.end() || !found->is_string()) {
				return;
			}
			if (auto color = PaletteKey(found->get<std::string>())) {
				a_entry.color = std::move(*color);
			}
		}

		// A preset's entry: its name, colour, removed flag and conditions, each as installed when left out.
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
			ReadColor(a_json, a_entry);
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
			ReadColor(a_json, a_entry);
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

		// A row's chances other than the default by outfit id (each on its list, 0 to
		// OutfitRows::kMaxChance); none when left out. Returns why they cannot be read, as the end
		// of a sentence, or nullopt.
		inline std::optional<std::string> ParseChances(const nlohmann::json& a_json, OutfitRows::Row& a_row)
		{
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

		// A row's items left off by outfit id (each on its list), each a list of items that is not
		// empty (PieceFile::ParsePiece); none when left out. Returns why they cannot be read, as
		// the end of a sentence, or nullopt.
		inline std::optional<std::string> ParseExcluded(const nlohmann::json& a_json, StoredRow& a_stored)
		{
			const auto excluded = a_json.find("excluded");
			if (excluded == a_json.end()) {
				return std::nullopt;
			}
			if (!excluded->is_object()) {
				return "has items left off that are not an object.";
			}
			const auto& outfits = a_stored.row.outfits;
			for (const auto& [key, value] : excluded->items()) {
				const auto id = ParseIdKey(key);
				if (!id || std::ranges::find(outfits, *id) == outfits.end()) {
					return "leaves items off for an outfit not on its list.";
				}
				if (!value.is_array() || value.empty()) {
					return "has items left off that are not a list of items.";
				}
				ExcludedRefs refs{ .outfit = *id };
				for (const auto& item : value) {
					PieceFile::PieceRef piece;
					if (const auto problem = PieceFile::ParsePiece(item, piece)) {
						return std::format("leaves off {}.", *problem);
					}
					refs.pieces.push_back(std::move(piece));
				}
				a_stored.excludedRefs.push_back(std::move(refs));
			}
			std::ranges::sort(a_stored.excludedRefs, {}, &ExcludedRefs::outfit);
			return std::nullopt;
		}

		// One situation's row of a group: its outfits (ids, each once), random, the chances
		// (ParseChances) and the items left off (ParseExcluded). Returns why it cannot be read, as
		// the end of a sentence, or nullopt.
		inline std::optional<std::string> ParseOutfitRow(const nlohmann::json& a_json, StoredRow& a_stored)
		{
			if (!a_json.is_object()) {
				return "is not a JSON object.";
			}
			const auto outfits = a_json.find("outfits");
			if (outfits == a_json.end() || !outfits->is_array()) {
				return "has no outfit list.";
			}
			auto& row = a_stored.row;
			for (const auto& value : *outfits) {
				std::uint32_t id = 0;
				if (!PieceFile::ReadId(&value, id)) {
					return "has an outfit that is not an id.";
				}
				if (std::ranges::find(row.outfits, id) != row.outfits.end()) {
					return "lists an outfit twice.";
				}
				row.outfits.push_back(id);
			}
			if (const auto random = a_json.find("random"); random != a_json.end()) {
				if (!random->is_boolean()) {
					return "has a random that is not true or false.";
				}
				row.random = random->get<bool>();
			}
			if (auto problem = ParseChances(a_json, row)) {
				return problem;
			}
			return ParseExcluded(a_json, a_stored);
		}

		// `a_stored` without the items left off of outfits no longer on its list.
		inline void DropStrayRefs(StoredRow& a_stored)
		{
			std::erase_if(a_stored.excludedRefs,
				[&a_stored](const ExcludedRefs& a_refs) { return std::ranges::find(a_stored.row.outfits, a_refs.outfit) == a_stored.row.outfits.end(); });
		}

		// group-rows.json's rows into `a_table.rows`, those of a group the list does not hold
		// included (Table).
		inline std::optional<std::string> ReadRows(const nlohmann::json& a_json, Table& a_table)
		{
			const auto rows = a_json.find("rows");
			if (rows == a_json.end() || !rows->is_object()) {
				return "It has no rows object.";
			}
			for (const auto& [group, situations] : rows->items()) {
				if (group.empty()) {
					return "It has rows without a group key.";
				}
				if (!situations.is_object()) {
					return std::format("The rows of the group \"{}\" are not an object.", group);
				}
				for (const auto& [situation, json] : situations.items()) {
					StoredRow stored{ .group = group, .situation = situation };
					if (situation.empty()) {
						return std::format("The group \"{}\" has a row without a situation key.", group);
					}
					if (auto problem = ParseOutfitRow(json, stored)) {
						return std::format("The {} row of the group \"{}\" {}", situation, group, *problem);
					}
					a_table.rows.push_back(std::move(stored));
				}
			}
			return std::nullopt;
		}

		// Whether `a_json`'s "version" is 1 to `a_newest`.
		inline bool ReadsVersion(const nlohmann::json& a_json, int a_newest)
		{
			const auto version = a_json.find("version");
			return version != a_json.end() && version->is_number_integer() && version->get<std::int64_t>() >= 1 && version->get<std::int64_t>() <= a_newest;
		}

		// groups.json's version, 1 to kVersion, and its nextKey. Returns why it cannot be read, or
		// nullopt.
		inline std::optional<std::string> ParseHeader(const nlohmann::json& a_json, Table& a_table)
		{
			if (a_json.contains("rows")) {  // a test build's file, which kept the rows here
				return "It holds the groups' rows, which group-rows.json keeps now.";
			}
			if (!ReadsVersion(a_json, kVersion)) {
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

	}

	// The rows by group in the list's order, a group's the list does not hold last, each group's
	// in the order they were.
	inline void SortRows(Table& a_table)
	{
		const auto placeOf = [&a_table](const StoredRow& a_row) {
			return static_cast<std::size_t>(std::ranges::find(a_table.entries, a_row.group, &Entry::key) - a_table.entries.begin());
		};
		std::ranges::stable_sort(a_table.rows, {}, placeOf);
	}

	// --- File -------------------------------------------------------------------

	// Reads groups.json's text into `a_table`, with no rows (ParseRows gives them). An empty file
	// (nothing but whitespace) is read as no file: the presets. All or nothing otherwise: one entry
	// this version cannot read (an unknown key or condition, a field of another type), rows in the
	// file (a test build's) or a name rule broken (CheckNames) makes the whole file unusable, so a
	// rewrite never drops what this version could not read; `a_table` is then the presets.
	// Returns why, as a sentence, or nullopt.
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
				Detail::AddMissingPresets(table);  // before the names: a user's group may take a missing preset's
				problem = CheckNames(table, Strings::English);
			}
		}
		if (problem) {
			return problem;
		}
		a_table = std::move(table);
		return std::nullopt;
	}

	// Reads group-rows.json's text into `a_table.rows`, in place of those it held, ordered by
	// `a_table`'s list. An empty file (nothing but whitespace) is read as no file: no rows. All or
	// nothing otherwise: one row this version cannot read (a field of another type, an outfit
	// twice, a chance or items left off for an outfit not on its list) makes the whole file
	// unusable, and `a_table.rows` is then empty. Neither key is checked: a row for a group the
	// list does not hold, or for a situation this session does not have, is kept (Table).
	// Returns why, as a sentence, or nullopt.
	inline std::optional<std::string> ParseRows(std::string_view a_text, Table& a_table)
	{
		a_table.rows.clear();
		if (ExampleMod::TrimWhitespace(a_text).empty()) {
			return std::nullopt;
		}
		const auto                 json = nlohmann::json::parse(a_text, nullptr, false);
		Table                      read;
		std::optional<std::string> problem;
		if (json.is_discarded()) {
			problem = "It is not valid JSON.";
		} else if (!json.is_object()) {
			problem = "It is not a JSON object.";
		} else if (!Detail::ReadsVersion(json, kRowsVersion)) {
			problem = std::format("Its version is not {} or an earlier one.", kRowsVersion);
		} else {
			problem = Detail::ReadRows(json, read);
		}
		if (problem) {
			return problem;
		}
		a_table.rows = std::move(read.rows);
		SortRows(a_table);
		return std::nullopt;
	}

	// groups.json's text: the list top to bottom, every preset and every user's group, every
	// field written but a preset's colour as installed (left out, it follows the installed one:
	// a later Livery's).
	// Contract: dump replaces bytes that are not UTF-8 instead of throwing.
	inline std::string Serialize(const Table& a_table)
	{
		constexpr int kIndent = 2;  // spaces per level, for people reading the file

		auto groups = nlohmann::ordered_json::array();
		for (const auto& entry : a_table.entries) {
			nlohmann::ordered_json json{ { "key", entry.key }, { "name", entry.name } };
			const auto*            preset = IsUser(entry) ? nullptr : PresetOf(entry.key);
			if (!preset || entry.color != Preset(*preset).color) {
				json["color"] = entry.color;
			}
			if (!IsUser(entry)) {
				json["removed"] = entry.removed;
			}
			json["conditions"] = GroupRules::ToJson(entry.conditions);
			groups.push_back(std::move(json));
		}
		nlohmann::ordered_json json{ { "version", kVersion }, { "nextKey", a_table.nextKey }, { "groups", std::move(groups) } };
		return json.dump(kIndent, ' ', false, nlohmann::ordered_json::error_handler_t::replace) + '\n';
	}

	// group-rows.json's text: every row that holds an outfit, a group's the list does not hold
	// included, by group key then situation key, so a change of the list's order leaves the text
	// as it was.
	// Contract: as Serialize.
	inline std::string SerializeRows(const Table& a_table)
	{
		constexpr int kIndent = 2;  // spaces per level, for people reading the file

		std::vector<const StoredRow*> sorted;
		for (const auto& stored : a_table.rows) {
			if (!stored.row.outfits.empty()) {
				sorted.push_back(&stored);
			}
		}
		std::ranges::sort(sorted, {}, [](const StoredRow* a_stored) { return std::tie(a_stored->group, a_stored->situation); });
		auto rows = nlohmann::ordered_json::object();
		for (const auto* stored : sorted) {
			nlohmann::ordered_json json{ { "outfits", stored->row.outfits }, { "random", stored->row.random } };
			if (!stored->row.chances.empty()) {
				auto chances = nlohmann::ordered_json::object();
				for (const auto& chance : stored->row.chances) {
					chances[std::to_string(chance.outfit)] = chance.value;
				}
				json["chances"] = std::move(chances);
			}
			if (!stored->excludedRefs.empty()) {
				auto excluded = nlohmann::ordered_json::object();
				for (const auto& refs : stored->excludedRefs) {
					auto pieces = nlohmann::ordered_json::array();
					for (const auto& piece : refs.pieces) {
						pieces.push_back(PieceFile::ToJson(piece));
					}
					excluded[std::to_string(refs.outfit)] = std::move(pieces);
				}
				json["excluded"] = std::move(excluded);
			}
			rows[stored->group][stored->situation] = std::move(json);
		}
		nlohmann::ordered_json json{ { "version", kRowsVersion }, { "rows", std::move(rows) } };
		return json.dump(kIndent, ' ', false, nlohmann::ordered_json::error_handler_t::replace) + '\n';
	}

	// --- Edits ------------------------------------------------------------------
	//
	// The files' writers (docs/npc-groups.md §4), each on a copy of GroupStore's table; none
	// checks the names, which GroupStore does on the result (CheckNames).

	// The group with key `a_key`, or nullptr.
	inline Entry* Find(Table& a_table, std::string_view a_key)
	{
		const auto found = std::ranges::find(a_table.entries, a_key, &Entry::key);
		return found != a_table.entries.end() ? &*found : nullptr;
	}

	// The next user's group's key, `a_start` the number of the first one ever made
	// (SituationTable::NextKeyNumber); nextKey goes past it.
	inline std::string TakeUserKey(Table& a_table, std::uint32_t a_start)
	{
		const auto number = SituationTable::NextKeyNumber(a_table.nextKey, a_start);
		a_table.nextKey = number + 1;
		return SituationTable::UserKey(number);
	}

	// Adds a user's group at the bottom of the list under the next key (TakeUserKey), named
	// `a_name`, in `a_color` (bone white when it is not a palette key), with no conditions and
	// no outfit. Returns its key.
	inline std::string AddUser(Table& a_table, std::uint32_t a_start, std::string a_name, std::string a_color = std::string{ OutfitIcons::kDefaultColor })
	{
		auto key = TakeUserKey(a_table, a_start);
		a_table.entries.push_back({ .key = key, .name = std::move(a_name), .color = KeptColor(a_color) });
		return key;
	}

	// Adds a user's group right after the group with key `a_source` under the next key
	// (TakeUserKey), named `a_name`, with the source's colour, conditions and a copy of each of its
	// rows, the items they leave off included. A preset may be the source; the copy is a user's group.
	// Returns its key, or "" with the table unchanged when the list holds no such group not removed.
	inline std::string Duplicate(Table& a_table, std::uint32_t a_start, const std::string& a_source, std::string a_name)
	{
		const auto found = std::ranges::find(a_table.entries, a_source, &Entry::key);
		if (found == a_table.entries.end() || found->removed) {
			return {};
		}
		auto  key = TakeUserKey(a_table, a_start);
		Entry copy{ .key = key, .name = std::move(a_name), .conditions = found->conditions, .color = found->color };
		a_table.entries.insert(std::next(found), std::move(copy));  // `found` goes stale here
		std::vector<StoredRow> rows;
		for (const auto& stored : a_table.rows) {
			if (stored.group == a_source) {
				rows.push_back({ .group = key, .situation = stored.situation, .row = stored.row, .excludedRefs = stored.excludedRefs });
			}
		}
		a_table.rows.insert(a_table.rows.end(), rows.begin(), rows.end());
		SortRows(a_table);
		return key;
	}

	// Puts the groups not removed in the order of `a_shown`, their keys as the window lists them,
	// each in a place one of them held: a removed preset keeps its place. The rows follow. Returns
	// false, the table unchanged, when `a_shown` is not exactly the keys of the groups not removed.
	inline bool Reorder(Table& a_table, std::span<const std::string> a_shown)
	{
		std::vector<Entry> shown;
		for (const auto& key : a_shown) {
			const auto found = std::ranges::find(a_table.entries, key, &Entry::key);
			if (found == a_table.entries.end() || found->removed || std::ranges::find(shown, key, &Entry::key) != shown.end()) {
				return false;
			}
			shown.push_back(*found);
		}
		if (shown.size() != static_cast<std::size_t>(std::ranges::count(a_table.entries, false, &Entry::removed))) {
			return false;
		}
		auto next = shown.begin();
		for (auto& entry : a_table.entries) {
			if (!entry.removed) {
				entry = std::move(*next++);
			}
		}
		SortRows(a_table);
		return true;
	}

	// Takes the group with key `a_key` and its rows off the list: a user's for good, a preset as
	// removed, which Restore Presets brings back with no outfit. Returns false when the list holds
	// no such group not removed.
	inline bool Remove(Table& a_table, const std::string& a_key)
	{
		const auto found = std::ranges::find(a_table.entries, a_key, &Entry::key);
		if (found == a_table.entries.end() || found->removed) {
			return false;
		}
		std::erase_if(a_table.rows, [&a_key](const StoredRow& a_row) { return a_row.group == a_key; });  // before the entry: `a_key` may be its
		if (IsUser(*found)) {
			a_table.entries.erase(found);
		} else {
			found->removed = true;
		}
		return true;
	}

	// `a_table` with every preset as installed: its name, colour, removed flag and conditions, in
	// its place; the order, the user's groups and the rows stay as they are.
	inline Table RestorePresets(Table a_table)
	{
		for (auto& entry : a_table.entries) {
			if (const auto* preset = PresetOf(entry.key)) {
				entry = Preset(*preset);
			}
		}
		return a_table;
	}

	// A row as the Situations page leaves it, in the form the file keeps (§4): random on, its
	// outfits with their chances and the items they leave off; random off, only the base and the
	// layer it wears (`chosen`, `chosenLayer`), so each is the first of its kind on the list, with
	// their chances and the items they leave off. No pick is kept.
	inline OutfitRows::Row StoredForm(const OutfitRows::Row& a_row)
	{
		OutfitRows::Row stored{ .random = a_row.random };
		for (const auto outfit : a_row.outfits) {
			if (a_row.random || outfit == a_row.chosen || outfit == a_row.chosenLayer) {
				stored.outfits.push_back(outfit);
				OutfitRows::SetChance(stored, outfit, OutfitRows::ChanceOf(a_row, outfit));
				OutfitRows::SetExcluded(stored, outfit, OutfitRows::ExcludedOf(a_row, outfit));
			}
		}
		return stored;
	}

	// Gives group `a_key` the rows `a_rows` (their `group` unread), each in place of the group's
	// row for its situation, as they are, the items left off as the file keeps them
	// (`excludedRefs`, GroupStore) included: StoredForm and the outfits gone from the library come
	// before. A row with no outfit leaves the table. Returns false, the table unchanged, when the
	// list holds no such group not removed.
	inline bool SetRows(Table& a_table, const std::string& a_key, std::span<const StoredRow> a_rows)
	{
		const auto* entry = Find(a_table, a_key);
		if (!entry || entry->removed) {
			return false;
		}
		for (const auto& given : a_rows) {
			const auto found = std::ranges::find_if(a_table.rows, [&](const StoredRow& a_row) { return a_row.group == a_key && a_row.situation == given.situation; });
			if (found != a_table.rows.end()) {
				found->row = given.row;
				found->excludedRefs = given.excludedRefs;
				Detail::DropStrayRefs(*found);
			} else {
				a_table.rows.push_back({ .group = a_key, .situation = given.situation, .row = given.row, .excludedRefs = given.excludedRefs });
				Detail::DropStrayRefs(a_table.rows.back());
			}
		}
		std::erase_if(a_table.rows, [](const StoredRow& a_row) { return a_row.row.outfits.empty(); });
		SortRows(a_table);
		return true;
	}

	// Takes every row of group `a_key` off the table, those for situations unknown here included;
	// its name, conditions and place stay. Returns false, the table unchanged, when the list holds
	// no such group not removed.
	inline bool ClearRows(Table& a_table, const std::string& a_key)
	{
		const auto* entry = Find(a_table, a_key);
		if (!entry || entry->removed) {
			return false;
		}
		std::erase_if(a_table.rows, [&a_key](const StoredRow& a_row) { return a_row.group == a_key; });
		return true;
	}

	// Takes `a_outfit` off every row with its chance and the items it leaves off
	// (OutfitRows::Take); a row left with no outfit leaves the table. Returns whether a row held
	// it.
	inline bool ForgetOutfit(Table& a_table, std::uint32_t a_outfit)
	{
		bool held = false;
		for (auto& stored : a_table.rows) {
			if (std::ranges::find(stored.row.outfits, a_outfit) != stored.row.outfits.end()) {
				OutfitRows::Take(stored.row, a_outfit);
				Detail::DropStrayRefs(stored);
				held = true;
			}
		}
		std::erase_if(a_table.rows, [](const StoredRow& a_row) { return a_row.row.outfits.empty(); });
		return held;
	}

	// `a_outfit` no longer holds `a_pieces` (docs/wardrobe-edit.md §5): the items it leaves off on
	// every row forget them, those of plugins not loaded included, by plugin (ASCII case ignored)
	// and local FormID. `row.excluded` is left as it is: GroupStore resolves it again from the refs.
	// Returns whether a row changed.
	inline bool ForgetPieces(Table& a_table, std::uint32_t a_outfit, std::span<const PieceFile::PieceRef> a_pieces)
	{
		const auto gone = [&a_pieces](const PieceFile::PieceRef& a_piece) {
			return std::ranges::any_of(a_pieces, [&a_piece](const PieceFile::PieceRef& a_other) {
				return a_other.localID == a_piece.localID && ExampleMod::CaseInsensitiveEqual(a_other.plugin, a_piece.plugin);
			});
		};
		bool changed = false;
		for (auto& stored : a_table.rows) {
			for (auto& refs : stored.excludedRefs) {
				if (refs.outfit == a_outfit) {
					changed = std::erase_if(refs.pieces, gone) > 0 || changed;
				}
			}
			std::erase_if(stored.excludedRefs, [](const ExcludedRefs& a_refs) { return a_refs.pieces.empty(); });
		}
		return changed;
	}

	// As the files are read (docs/wardrobe-edit.md §5): every row's items left off keep only the
	// pieces `a_holds(outfit, piece)` says their outfit still holds, an entry left with none going.
	// `row.excluded` is left as it is, as ForgetPieces leaves it. Returns how many pieces went.
	template <class Holds>
	std::size_t KeepHeldPieces(Table& a_table, Holds&& a_holds)
	{
		std::size_t gone = 0;
		for (auto& stored : a_table.rows) {
			for (auto& refs : stored.excludedRefs) {
				gone += std::erase_if(refs.pieces, [&](const PieceFile::PieceRef& a_piece) { return !a_holds(refs.outfit, a_piece); });
			}
			std::erase_if(stored.excludedRefs, [](const ExcludedRefs& a_refs) { return a_refs.pieces.empty(); });
		}
		return gone;
	}
}
