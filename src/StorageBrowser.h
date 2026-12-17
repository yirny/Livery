// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CaptureWindow.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Search, filter and sort of the lists of Manage Stored Items' tabs, Stored Items' and Your
// Inventory's (docs/wardrobe-storage.md §6; see StorageBrowser.cpp), and their columns.
// Pure logic with no ImGui or SKSE, so the unit tests build it.
//
// Contract: a State belongs to the list shown of one Request; Refresh it with that list after the
// list, the request's outfits or collections, the search, the filter or the sort changed.
namespace StorageBrowser
{
	constexpr std::size_t kSearchCapacity = 64;  // bytes, UTF-8, including the terminator
	constexpr std::size_t kMaxSortKeys = 3;      // the columns a sort keeps, the one clicked last first

	// The lists' columns, in their order on screen; Name is always shown, the others as the
	// player chose (Settings::StoredItemView, a bit each by this order).
	enum class Column : std::uint8_t
	{
		kName,         // the name without its count, ASCII case ignored
		kEnchantment,  // a player enchantment first, then the armor's own, then none
		kImprovement,  // the most tempered first
		kClass,        // StorageItem::classOrder
		kType,         // Piece::typeOrder
		kSlot,         // Piece::slotOrder
		kOutfits,      // the first outfit's place in the Wardrobe's own order; none last
		kCollections   // the first collection's place in Request::chests; none last
	};
	constexpr std::size_t kColumnCount = 8;

	struct SortKey
	{
		Column column = Column::kName;
		bool   descending = false;  // this column's order reversed
	};

	// One row of the Filter dropdown.
	struct FilterOption
	{
		enum class Kind : std::uint8_t
		{
			kOutfit,      // items an outfit uses (StorageItem::outfits)
			kNoOutfit,    // items no outfit uses: `No outfit`
			kCollection,  // items of a collection's armor (StorageItem::collections)
		};
		Kind          kind = Kind::kOutfit;
		std::uint32_t id = 0;  // the outfit's (ExistingOutfit::id) or the collection's (ChestInfo::id); 0 for kNoOutfit
	};

	struct State
	{
		std::array<char, kSearchCapacity> search{};    // matched anywhere in the name, ASCII case ignored
		std::vector<SortKey>              sort{ {} };  // 1 to kMaxSortKeys, the one clicked last first
		// The dropdown's rows: the outfits some item uses, in the Wardrobe's own order, then `No
		// outfit` while an item has none, then the collections some item is of, in
		// Request::chests' order (none while the request lists no collection).
		std::vector<FilterOption> options;
		std::vector<std::uint8_t> ticked;   // one per option, 1 for ticked
		std::vector<std::size_t>  visible;  // indices into the list that pass, in display order
	};

	// Rebuilds `options` from `a_items` and `a_others` (another tab's list, whose filter is the
	// same), keeping the ticks of the options it still has, then `visible`: the items of
	// `a_items` that match the search and, while an option is ticked, any ticked one, the
	// player's (StorageItem::fromPlayer) before the NPC's, each sorted by `sort`'s keys in turn,
	// then by name, then as listed.
	void Refresh(State& a_state, const CaptureWindow::Request& a_request, std::span<const CaptureWindow::StorageItem> a_items,
		std::span<const CaptureWindow::StorageItem> a_others = {});

	// A click on column `a_column`'s label: the first key reverses when it is that column; else
	// that column becomes the first key, ascending, the others following, kMaxSortKeys at most.
	// Refresh after it.
	void Click(State& a_state, Column a_column);

	// The sort as kept between game sessions: keys of columns the list does not know, repeated
	// columns and those past kMaxSortKeys are dropped; none sorts by name.
	void SetSort(State& a_state, std::span<const SortKey> a_keys);

	bool IsSearching(const State& a_state);
	bool IsFiltering(const State& a_state);
	void ClearSearch(State& a_state);
	void ClearFilter(State& a_state);

	// Of `a_ticks` (one per item of the list), how many are ticked, and how many of those
	// `visible` leaves out.
	struct Ticked
	{
		std::size_t count = 0;
		std::size_t hidden = 0;
	};
	Ticked CountTicked(const State& a_state, const std::vector<bool>& a_ticks);

	// The library outfits in the Wardrobe's own order (docs/outfit-categories.md): category by
	// category in Request::folders' order, then Uncategorized, each by ExistingOutfit::order.
	// Returns each outfit's place by index into Request::existingOutfits.
	std::vector<std::size_t> WardrobePlaces(const CaptureWindow::Request& a_request);
}
