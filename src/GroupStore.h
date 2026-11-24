// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupTable.h"

#include <vector>

// The NPC groups (docs/npc-groups.md §4), the presets' and those the user defines, their order
// and their outfit rows, shared by every save in Data/SKSE/Plugins/Livery/groups.json
// (GroupTable.h), read whether or not groups are on.
//
// Contract: every function runs on the game thread. Load runs once at kDataLoaded, when every
// plugin is loaded (the groups' factions and races resolve against them), before any other
// function.
namespace GroupStore
{
	// Reads the file and resolves its forms. A missing or empty file (nothing but whitespace)
	// means every preset as installed and is not written here. A file that cannot be read, or
	// that a newer version wrote, leaves every preset as installed and is never written this
	// session.
	void Load();

	// Whether Load read the file, or found none; false for the whole session when it could not.
	bool WasLoaded();

	// The groups in the list's order with their rows; every preset as installed before Load and
	// when the file could not be used. The reference holds until the next change of the table.
	const GroupTable::Table& Table();

	// The shipped hostile factions (GroupFactions::kHostile) whose plugins are loaded, by their
	// FormIDs in this game's load order.
	const std::vector<RE::FormID>& HostileFactions();
}
