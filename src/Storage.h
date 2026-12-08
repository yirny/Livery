// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "StorageRules.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

// The Wardrobe's storage (docs/wardrobe-storage.md): the player's real items, kept in a
// container Livery places in the save and nobody can reach in the world. The container's
// contents are the only record of what is stored; the co-save holds its reference alone
// (record STOR), so the storage is the save's, not the character's.
//
// Livery never deletes, copies or creates a stored item: an item goes in by Store and comes out
// by Take or ReturnAll, one at a time, each move checked by the counts on both sides.
//
// Contract: every function runs on the game thread (SKSE task); the capture window never calls
// here. The Live Preview dresses through the inventory, so the caller ends it before Candidates,
// Store or Take read an actor's items.
namespace Storage
{
	using Identity = StorageRules::Identity;

	// One stored item, or one that may be stored.
	struct Item
	{
		RE::TESObjectARMO*   armor = nullptr;
		Identity             identity;
		RE::EnchantmentItem* enchantment = nullptr;  // the item's own, else the armor's; nullptr for none
	};

	// Whether items of this armor may be stored at all: the caller's rule on the armor, asked
	// beside the rules on the item itself (Candidates).
	using Allowed = std::function<bool(RE::TESObjectARMO&)>;

	// The stored items, one for each; empty while there is no container.
	std::vector<Item> Stored();

	// The items of `a_owner` that may be stored: armor of a plugin that `a_allowed` accepts, not
	// worn, not a favorite, not a quest item, not an outfit item of theirs and not locked by
	// Livery. A plain item (StorageRules::IsPlain) is listed once for its armor, and not at all
	// while a plain one of that armor is stored.
	std::vector<Item> Candidates(RE::Actor& a_owner, const Allowed& a_allowed);

	// Moves one item of `a_owner` with these values into the container, which is placed at the
	// first call. False, with nothing changed, when no such item may be stored (Candidates), the
	// container cannot be used, or the move did not take.
	bool Store(RE::Actor& a_owner, const Identity& a_item, const Allowed& a_allowed);

	// Moves one stored item with these values to the player. False, with nothing changed, when
	// none is stored or the move did not take.
	bool Take(const Identity& a_item);

	// Release everyone's part: every stored item goes to the player, and the container, once
	// empty, is deleted and forgotten. Returns how many items moved.
	std::size_t ReturnAll();

	// The co-save record, written and read with Assignments' records (Assignments.cpp's
	// callbacks). Save writes nothing while there is no container. Load returns whether the
	// record was this module's.
	void Save(SKSE::SerializationInterface& a_intfc);
	bool Load(SKSE::SerializationInterface& a_intfc, std::uint32_t a_type, std::uint32_t a_version);
	void Revert();
}
