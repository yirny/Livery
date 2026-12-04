// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PieceFile.h"
#include "Utils.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The conditions of an NPC group (docs/npc-groups.md §3): who an NPC is, read once per 3D load,
// never polled. The rules here need no game, so the unit tests reach them; GroupStore reads them
// from groups.json and resolves their forms. The file's keys and the reasons a file cannot be read
// stay English.
//
// A group fits an NPC while every row holds; a row holds while any of its values does (a Level row
// while the NPC's level is in its range), `negated` inverts it, and a row with nothing selected is
// left out. A group with no other row fits no one (FitsNoOne). Faction rows may repeat; Sex, Race
// and Level once each.
namespace GroupRules
{
	enum class Kind : std::uint8_t
	{
		kFaction,
		kSex,
		kRace,
		kLevel
	};

	// Sex's values, bits of Row::values.
	inline constexpr std::uint32_t kMale = 1u << 0;
	inline constexpr std::uint32_t kFemale = 1u << 1;

	// A Level row's bounds go from 1 to kMaxLevel, the window's last choice; no maximum
	// (kNoMaxLevel) holds for any level from the minimum up.
	inline constexpr std::uint16_t kMaxLevel = 100;
	inline constexpr std::uint16_t kNoMaxLevel = 0;

	// Whether a row of `a_kind` lists forms (a faction or race each).
	inline bool HasForms(Kind a_kind)
	{
		return a_kind == Kind::kFaction || a_kind == Kind::kRace;
	}

	// A faction or race a row lists, kept as a piece is (plugin and local FormID), so it survives
	// load order changes; one whose plugin is not loaded stays and never holds.
	struct Form
	{
		PieceFile::PieceRef ref;
		// Its FormID in this game's load order, 0 when its plugin is not loaded: what Fits
		// compares. GroupStore sets it as it reads the file (PieceFile::FormIDOf); not in the
		// file, and not compared.
		std::uint32_t formID = 0;

		// The same form: the same local FormID of the same plugin (ASCII case ignored); the name,
		// kept for people reading the file, is not compared.
		friend bool operator==(const Form& a_left, const Form& a_right)
		{
			return a_left.ref.localID == a_right.ref.localID && ExampleMod::CaseInsensitiveEqual(a_left.ref.plugin, a_right.ref.plugin);
		}
	};

	struct Row
	{
		Kind              kind = Kind::kFaction;
		bool              negated = false;         // the row's `not`
		std::uint32_t     values = 0;              // Sex: the bits of those ticked
		std::vector<Form> forms;                   // Faction, Race: in the order added
		std::uint16_t     minLevel = 1;            // Level: the lowest level that holds, 1 to kMaxLevel
		std::uint16_t     maxLevel = kNoMaxLevel;  // Level: the highest, minLevel to kMaxLevel, or kNoMaxLevel

		friend bool operator==(const Row&, const Row&) = default;
	};

	// Whether the row has nothing to hold by: Sex with no value ticked, Faction or Race with no
	// form; Fits leaves it out. A Level row always has its range.
	inline bool NothingSelected(const Row& a_row)
	{
		if (a_row.kind == Kind::kLevel) {
			return false;
		}
		return a_row.kind == Kind::kSex ? a_row.values == 0 : a_row.forms.empty();
	}

	// Whether the row holds for an NPC who is female or not (`a_female`), of race `a_race` (a
	// FormID) and level `a_level`, in the factions `a_inFaction(formID)` accepts. A form not loaded
	// matches no one; a row with nothing selected holds for no one.
	template <class InFaction>
	bool RowHolds(const Row& a_row, bool a_female, std::uint32_t a_race, std::uint16_t a_level, InFaction&& a_inFaction)
	{
		if (NothingSelected(a_row)) {
			return false;
		}
		bool any = false;
		switch (a_row.kind) {
		case Kind::kSex:
			any = (a_row.values & (a_female ? kFemale : kMale)) != 0;
			break;
		case Kind::kLevel:
			any = a_level >= a_row.minLevel && (a_row.maxLevel == kNoMaxLevel || a_level <= a_row.maxLevel);
			break;
		case Kind::kRace:
			any = std::ranges::any_of(a_row.forms, [a_race](const Form& a_form) { return a_form.formID != 0 && a_form.formID == a_race; });
			break;
		case Kind::kFaction:
			any = std::ranges::any_of(a_row.forms, [&a_inFaction](const Form& a_form) { return a_form.formID != 0 && a_inFaction(a_form.formID); });
			break;
		}
		return any != a_row.negated;
	}

	// A group that fits no one: no row with something selected (NothingSelected). The Groups
	// page says so as it says a group has no conditions.
	inline bool FitsNoOne(const std::vector<Row>& a_rows)
	{
		return std::ranges::all_of(a_rows, NothingSelected);
	}

	// Whether a group with these rows fits the NPC (RowHolds): every row with something selected
	// holds; never while it fits no one (FitsNoOne).
	template <class InFaction>
	bool Fits(const std::vector<Row>& a_rows, bool a_female, std::uint32_t a_race, std::uint16_t a_level, InFaction&& a_inFaction)
	{
		if (FitsNoOne(a_rows)) {
			return false;
		}
		return std::ranges::all_of(a_rows, [&](const Row& a_row) { return NothingSelected(a_row) || RowHolds(a_row, a_female, a_race, a_level, a_inFaction); });
	}

	// --- groups.json ------------------------------------------------------------
	//
	// A row: { "kind": "faction", "not": false, "forms": [ ... ] } (forms as PieceFile::ToJson:
	// plugin, formId, name); Race's the same; Sex's { "kind": "sex", "not": false, "values":
	// ["male", "female"] }; Level's { "kind": "level", "not": false, "min": 10, "max": 30 }, "max"
	// left out for no maximum. Other fields are ignored.

	namespace Detail
	{
		struct KindKey
		{
			Kind        kind;
			const char* key;
		};

		inline constexpr std::array<KindKey, 4> kKindKeys{ {
			{ Kind::kFaction, "faction" },
			{ Kind::kSex, "sex" },
			{ Kind::kRace, "race" },
			{ Kind::kLevel, "level" },
		} };

		struct SexKey
		{
			std::uint32_t bit;
			const char*   key;
		};

		inline constexpr std::array<SexKey, 2> kSexKeys{ {
			{ kMale, "male" },
			{ kFemale, "female" },
		} };

		inline const char* KeyOf(Kind a_kind)
		{
			return std::ranges::find(kKindKeys, a_kind, &KindKey::kind)->key;
		}

		// A Level row's bounds: "min" 1 to kMaxLevel, and "max" from it to kMaxLevel or left out.
		// Returns why they cannot be read, as the end of a sentence, or nullopt.
		inline std::optional<std::string> ParseLevels(const nlohmann::json& a_json, Row& a_row)
		{
			const auto inRange = [](const nlohmann::json& a_value, std::uint64_t a_least) {
				return a_value.is_number_unsigned() && a_value.get<std::uint64_t>() >= a_least && a_value.get<std::uint64_t>() <= kMaxLevel;
			};
			const auto min = a_json.find("min");
			if (min == a_json.end() || !inRange(*min, 1)) {
				return std::format("has no min from 1 to {}.", kMaxLevel);
			}
			a_row.minLevel = static_cast<std::uint16_t>(min->get<std::uint64_t>());
			if (const auto max = a_json.find("max"); max != a_json.end()) {
				if (!inRange(*max, a_row.minLevel)) {
					return std::format("has a max that is not from its min to {}.", kMaxLevel);
				}
				a_row.maxLevel = static_cast<std::uint16_t>(max->get<std::uint64_t>());
			}
			return std::nullopt;
		}

		// Reads one row. Returns why it cannot, as the end of a sentence, or nullopt.
		inline std::optional<std::string> ParseRow(const nlohmann::json& a_json, Row& a_row)
		{
			if (!a_json.is_object()) {
				return "is not a JSON object.";
			}
			const auto kindField = a_json.find("kind");
			if (kindField == a_json.end() || !kindField->is_string()) {
				return "has no kind.";
			}
			const auto key = kindField->get<std::string>();
			const auto kind = std::ranges::find_if(kKindKeys, [&key](const KindKey& a_entry) { return key == a_entry.key; });
			if (kind == kKindKeys.end()) {
				return std::format("has the unknown kind \"{}\".", key);
			}
			a_row = Row{ .kind = kind->kind };
			if (const auto negated = a_json.find("not"); negated != a_json.end()) {
				if (!negated->is_boolean()) {
					return "has a not that is not true or false.";
				}
				a_row.negated = negated->get<bool>();
			}
			if (a_row.kind == Kind::kLevel) {
				return ParseLevels(a_json, a_row);
			}
			if (a_row.kind == Kind::kSex) {
				const auto values = a_json.find("values");
				if (values == a_json.end() || !values->is_array()) {
					return "has no value list.";
				}
				for (const auto& value : *values) {
					const auto text = value.is_string() ? value.get<std::string>() : std::string{};
					const auto found = std::ranges::find_if(kSexKeys, [&text](const SexKey& a_entry) { return text == a_entry.key; });
					if (found == kSexKeys.end()) {
						return "has a value Sex cannot have.";
					}
					a_row.values |= found->bit;
				}
				return std::nullopt;
			}
			const auto forms = a_json.find("forms");
			if (forms == a_json.end() || !forms->is_array()) {
				return "has no form list.";
			}
			for (const auto& value : *forms) {
				Form form;
				if (PieceFile::ParsePiece(value, form.ref)) {
					return "has a form without a plugin, or whose formId is not 0x and up to six hex digits.";
				}
				a_row.forms.push_back(std::move(form));
			}
			return std::nullopt;
		}
	}

	// The rows as groups.json keeps them, every field written.
	inline nlohmann::ordered_json ToJson(const std::vector<Row>& a_rows)
	{
		auto list = nlohmann::ordered_json::array();
		for (const auto& row : a_rows) {
			nlohmann::ordered_json json{ { "kind", Detail::KeyOf(row.kind) }, { "not", row.negated } };
			auto                   values = nlohmann::ordered_json::array();
			if (row.kind == Kind::kLevel) {
				json["min"] = row.minLevel;
				if (row.maxLevel != kNoMaxLevel) {
					json["max"] = row.maxLevel;
				}
			} else if (row.kind == Kind::kSex) {
				for (const auto& sex : Detail::kSexKeys) {
					if (row.values & sex.bit) {
						values.push_back(sex.key);
					}
				}
				json["values"] = std::move(values);
			} else {
				for (const auto& form : row.forms) {
					values.push_back(PieceFile::ToJson(form.ref));
				}
				json["forms"] = std::move(values);
			}
			list.push_back(std::move(json));
		}
		return list;
	}

	// Reads the rows ToJson wrote into `a_rows`. All or nothing: returns why one cannot be read,
	// a second Sex, Race or Level row included, as a sentence ("Its condition 2 has the unknown kind
	// ..."), or nullopt.
	inline std::optional<std::string> ParseRows(const nlohmann::json& a_list, std::vector<Row>& a_rows)
	{
		a_rows.clear();
		if (!a_list.is_array()) {
			return "Its conditions are not a list.";
		}
		for (std::size_t i = 0; i < a_list.size(); ++i) {
			Row  row;
			auto problem = Detail::ParseRow(a_list[i], row);
			if (!problem && row.kind != Kind::kFaction && std::ranges::find(a_rows, row.kind, &Row::kind) != a_rows.end()) {
				problem = std::format("is a second {} condition.", Detail::KeyOf(row.kind));
			}
			if (problem) {
				a_rows.clear();
				return std::format("Its condition {} {}", i + 1, *problem);
			}
			a_rows.push_back(std::move(row));
		}
		return std::nullopt;
	}
}
