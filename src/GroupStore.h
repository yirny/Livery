// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupRules.h"
#include "GroupTable.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The NPC groups (docs/npc-groups.md §4), the presets' and those the user defines, and their
// order, shared by every save in Data/SKSE/Plugins/Livery/groups.json, and their outfit rows,
// shared by every save in group-rows.json beside it (GroupTable.h), read whether or not groups
// are on.
//
// Contract: every function runs on the game thread. Load runs once at kDataLoaded, when every
// plugin is loaded (the groups' factions and races resolve against them), before any other
// function.
namespace GroupStore
{
	// Reads both files and resolves their forms. A missing or empty file (nothing but whitespace)
	// means every preset as installed, or no rows, and is not written here. A file that cannot be
	// read, or that a newer version wrote, is never written this session: groups.json leaves every
	// preset as installed with no rows (group-rows.json is then not read), group-rows.json leaves
	// no rows and refuses every change that may touch them.
	void Load();

	// Whether Load read groups.json, or found none; false for the whole session when it could not.
	bool WasLoaded();

	// The groups in the list's order with their rows, those of groups the list does not hold
	// included (GroupTable::Table); every preset as installed before Load and when groups.json
	// could not be used. The reference holds until the next change of the table.
	const GroupTable::Table& Table();

	// The shipped hostile factions (GroupFactions::kHostile) whose plugins are loaded, by their
	// FormIDs in this game's load order.
	const std::vector<RE::FormID>& HostileFactions();

	// --- Writes ---------------------------------------------------------------
	//
	// Each writes the files whose text it changes (docs/npc-groups.md §4), groups.json first, and
	// only once a write took changes that part of the table. Every refusal comes before the first
	// write: a file it would change, or for Duplicate, Remove and the rows' writes either file,
	// could not be read at Load, a group gone, a name empty or another group's
	// (GroupTable::CheckNames), or a preset's name given to another group
	// (GroupTable::IsReservedName). Each returns why it refused or failed, in the chosen language,
	// or nullopt. None re-judges the NPCs (GroupMembers::OnGroupsChanged).

	// One group's edit by the Groups tab: its name as the window shows it (a preset's name as
	// installed is stored as its key, GroupTable::StoredName), its conditions when given, and
	// its colour (an OutfitIcons palette key; another is kept as bone white).
	struct Edit
	{
		std::string                                 key;
		std::string                                 name;
		std::optional<std::vector<GroupRules::Row>> conditions;
		std::string                                 color;
	};

	// A user's group at the bottom of the list, named `a_name`, in `a_color`, with no conditions
	// and no outfit; `a_created` gets its key.
	std::optional<std::string> Create(const std::string& a_name, std::string_view a_color, std::string& a_created);

	// A user's group right after group `a_source`, named `a_name`, with its conditions and its rows
	// (GroupTable::Duplicate); `a_created` gets its key.
	std::optional<std::string> Duplicate(const std::string& a_source, const std::string& a_name, std::string& a_created);

	// The groups' names, colours and conditions as edited, and with `a_order` not empty the list in
	// that order: the keys of every group not removed (GroupTable::Reorder).
	std::optional<std::string> Apply(const std::vector<Edit>& a_edits, std::span<const std::string> a_order);

	// The group and its rows off the list: a user's for good, a preset as removed.
	std::optional<std::string> Remove(const std::string& a_key);

	// Every preset as installed (GroupTable::RestorePresets).
	std::optional<std::string> RestorePresets();

	// Why SetRows would refuse group `a_key`'s rows now (either file could not be read at Load, a
	// name breaking the rules as shown in this language (GroupTable::CheckNames), the group gone
	// or removed), or nullopt. Writes nothing: asked before a library write that is to give the
	// group an outfit, so nothing is saved for a request refused.
	std::optional<std::string> CheckRows(const std::string& a_key);

	// Group `a_key`'s rows by the Situations page while the group is the window's target
	// (docs/target-switching.md §7), each in place of its row for that situation, in the form the
	// file keeps (GroupTable::StoredForm, with the outfits gone from the library kept before).
	// The items each outfit leaves off are given by FormID (OutfitRows::Row::excluded) and kept by
	// plugin (GroupTable::ExcludedRefs), with the row's items of plugins not loaded the file held
	// for the outfits still on it; `excludedRefs` as given is not read.
	std::optional<std::string> SetRows(const std::string& a_key, std::span<const GroupTable::StoredRow> a_rows);

	// Every outfit off group `a_key`'s rows by the Dress page's Clear Group Outfits, after its
	// popup (GroupTable::ClearRows); refused as SetRows refuses (CheckRows).
	std::optional<std::string> ClearRows(const std::string& a_key);

	// The outfits `a_outfits` off every group's row in one write, after Library::Remove took them
	// out of the library. Nothing is written when no row holds any.
	std::optional<std::string> ForgetOutfit(std::span<const std::uint32_t> a_outfits);

	// `a_outfit` no longer holds `a_pieces` (the Edit page's session ended,
	// docs/wardrobe-edit.md §5): no group's row leaves them off any more (GroupTable::ForgetPieces).
	// Nothing is written when no row did.
	std::optional<std::string> ForgetPieces(std::uint32_t a_outfit, std::span<const PieceFile::PieceRef> a_pieces);
}
