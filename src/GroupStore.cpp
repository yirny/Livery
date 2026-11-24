// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants - file location
//   State     - the table as read, whether the file may be written
//   Forms     - the FormIDs of the groups' factions and races in this game's load order
//   API       - Load / WasLoaded / Table / HostileFactions
//
// The file's format and rules are in GroupTable.h.
#include "PCH.h"

#include "GroupStore.h"

#include "GroupTable.h"
#include "PieceFile.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>

namespace
{
	// --- Constants ------------------------------------------------------------

	constexpr auto kGroupsFile = L"Data/SKSE/Plugins/Livery/groups.json";

	// --- State ----------------------------------------------------------------

	// Contract: game thread only. g_writable stays false until Load, and for good when the
	// file exists but could not be used.
	GroupTable::Table g_table = GroupTable::Presets();
	bool              g_writable = false;

	// Contract: game thread only; set once by Load.
	std::vector<RE::FormID> g_hostile;

	std::filesystem::path GroupsPath()
	{
		return std::filesystem::current_path() / kGroupsFile;
	}

	// --- Forms ----------------------------------------------------------------

	// Gives every faction and race of the groups' conditions its FormID in this game's load order
	// (GroupRules::Form::formID). Returns how many have none: their plugin is not loaded.
	// Contract: game thread, after kDataLoaded.
	std::size_t ResolveForms(GroupTable::Table& a_table)
	{
		std::size_t unloaded = 0;
		for (auto& entry : a_table.entries) {
			for (auto& row : entry.conditions) {
				for (auto& form : row.forms) {
					form.formID = PieceFile::FormIDOf(form.ref);
					unloaded += form.formID == 0 ? 1 : 0;
				}
			}
		}
		return unloaded;
	}

	// Contract: as ResolveForms.
	std::vector<RE::FormID> ResolveHostile()
	{
		std::vector<RE::FormID> hostile;
		for (const auto& faction : GroupFactions::kHostile) {
			if (const auto id = PieceFile::FormIDOf(GroupFactions::FormOf(faction).ref); id != 0) {
				hostile.push_back(id);
			}
		}
		return hostile;
	}
}

namespace GroupStore
{
	void Load()
	{
		g_table = GroupTable::Presets();
		g_writable = false;
		g_hostile = ResolveHostile();

		std::string text;
		switch (PieceFile::ReadText(GroupsPath(), text)) {
		case PieceFile::FileState::kUnreadable:
			logger::error("Cannot open groups.json; every group stays as installed and the file is not written");
			return;
		case PieceFile::FileState::kMissing:
		case PieceFile::FileState::kEmpty:
			ResolveForms(g_table);
			g_writable = true;
			logger::info("No groups.json yet; every group is as installed");
			return;
		case PieceFile::FileState::kText:
			break;
		}
		GroupTable::Table table;
		if (const auto problem = GroupTable::Parse(text, table)) {
			ResolveForms(g_table);
			logger::error("groups.json cannot be used: {} Every group stays as installed and the file is not written.", *problem);
			return;
		}
		if (const auto unloaded = ResolveForms(table); unloaded > 0) {
			logger::warn("groups.json: {} faction(s) or race(s) from plugins not loaded hold nowhere", unloaded);
		}
		g_table = std::move(table);
		g_writable = true;
		const auto users = std::ranges::count_if(g_table.entries, GroupTable::IsUser);
		const auto removed = std::ranges::count_if(g_table.entries, &GroupTable::Entry::removed);
		logger::info("Loaded groups.json: {} group(s) of your own, {} preset(s) removed, {} row(s) with outfits", users, removed,
			std::ranges::count_if(g_table.rows, [](const GroupTable::StoredRow& a_row) { return !a_row.row.outfits.empty(); }));
	}

	bool WasLoaded()
	{
		return g_writable;
	}

	const GroupTable::Table& Table()
	{
		return g_table;
	}

	const std::vector<RE::FormID>& HostileFactions()
	{
		return g_hostile;
	}
}
