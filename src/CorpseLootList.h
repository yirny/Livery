// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PieceFile.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The armor a corpse keeps of the NPC's own whatever [General] CorpseLoot says
// (docs/corpse-loot.md): the forms listed in the JSON files of Data/SKSE/Plugins/Livery/CorpseLoot/.
// Livery ships Livery.json there; a player or another mod adds files beside it. Livery reads
// them once and never writes them. A file:
//   { "items": [ { "plugin": "Skyrim.esm", "formId": "0x05A9E3", "name": "Execution Hood" } ] }
// "name" is for people reading the file only. Parse is pure, with no SKSE, so the unit tests
// build it; Load and IsListed are in CorpseLootList.cpp.
namespace CorpseLootList
{
	struct ParsedFile
	{
		std::vector<PieceFile::PieceRef> items;
		std::size_t                      skipped = 0;  // entries that are not an item
		std::optional<std::string>       problem;      // why the file as a whole cannot be used
	};

	// A file's items. An entry that is not one is skipped and counted, so one mistake does not
	// drop the rest of a list that keeps items from being removed.
	inline ParsedFile Parse(const nlohmann::json& a_json)
	{
		ParsedFile  result;
		const auto* items = a_json.is_object() ? PieceFile::Field(a_json, "items") : nullptr;
		if (!items || !items->is_array()) {
			result.problem = "no item list";
			return result;
		}
		for (const auto& entry : *items) {
			PieceFile::PieceRef item;
			if (PieceFile::ParsePiece(entry, item)) {
				++result.skipped;
			} else {
				result.items.push_back(std::move(item));
			}
		}
		return result;
	}

	// Reads every .json file in the folder; a file that cannot be read is logged and left out.
	// Contract: game thread, once at kDataLoaded: the items resolve against the loaded plugins.
	void Load();

	// Whether a file lists the armor. Contract: game thread, after Load.
	bool IsListed(std::uint32_t a_armor);
}
