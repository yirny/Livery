// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cmath>
#include <cstdint>
#include <span>
#include <string>

// What makes two stored items the same one, and which item may go into the Wardrobe's storage
// (docs/wardrobe-storage.md §3). The rules need no game, so the unit tests reach them;
// Storage.cpp reads the values off the inventory.
namespace StorageRules
{
	// An item by its values: no reference to the copy itself is kept, so the same item is found
	// again after it moved between inventories.
	struct Identity
	{
		std::uint32_t item = 0;         // the armor's FormID
		std::uint32_t enchantment = 0;  // the FormID of the enchantment the player gave it, 0 for none
		float         health = 1.0f;    // its tempering (ExtraHealth), 1 for none
		std::string   name;             // the name the player gave it, empty for none

		bool operator==(const Identity&) const = default;
	};

	// Tempering steps are 0.1 apart; the game's own arithmetic leaves less than this between
	// two readings of one item.
	inline bool SameHealth(float a_left, float a_right)
	{
		constexpr float kTolerance = 0.001f;
		return std::abs(a_left - a_right) < kTolerance;
	}

	inline bool SameItem(const Identity& a_left, const Identity& a_right)
	{
		return a_left.item == a_right.item && a_left.enchantment == a_right.enchantment && SameHealth(a_left.health, a_right.health) &&
		       a_left.name == a_right.name;
	}

	// An item as the game hands it out: nothing sets it apart from another of its armor.
	inline bool IsPlain(const Identity& a_item)
	{
		return a_item.enchantment == 0 && SameHealth(a_item.health, 1.0f) && a_item.name.empty();
	}

	// Whether `a_item` may be stored next to `a_stored`: of the plain items only one of each armor
	// is kept; an enchanted, tempered or renamed one always may.
	inline bool MayStore(const Identity& a_item, std::span<const Identity> a_stored)
	{
		if (!IsPlain(a_item)) {
			return true;
		}
		for (const auto& stored : a_stored) {
			if (stored.item == a_item.item && IsPlain(stored)) {
				return false;
			}
		}
		return true;
	}
}
