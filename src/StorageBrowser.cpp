// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Helpers - name ordering, each column's order, the outfits' and collections' places, the
//             filter's options and test
//   Browser - Refresh, the sort's clicks and the kept sort, the search and filter accessors, the
//             ticked count
#include "StorageBrowser.h"

#include "Utils.h"

#include <algorithm>
#include <compare>
#include <limits>
#include <string_view>

namespace
{
	using CaptureWindow::StorageItem;
	using StorageBrowser::Column;
	using StorageBrowser::FilterOption;

	// --- Helpers --------------------------------------------------------------

	constexpr std::size_t kNone = (std::numeric_limits<std::size_t>::max)();  // a place for an item with no outfit or collection: last

	// Item names are UTF-8; only ASCII letters fold.
	unsigned char AsciiLower(unsigned char a_c)
	{
		return a_c >= 'A' && a_c <= 'Z' ? static_cast<unsigned char>(a_c - 'A' + 'a') : a_c;
	}

	std::weak_ordering CompareNames(std::string_view a_left, std::string_view a_right)
	{
		const auto compare = [](unsigned char a, unsigned char b) { return AsciiLower(a) <=> AsciiLower(b); };
		return std::lexicographical_compare_three_way(a_left.begin(), a_left.end(), a_right.begin(), a_right.end(), compare);
	}

	// A player enchantment first, then the armor's own, then none.
	int EnchantmentOrder(const StorageItem& a_item)
	{
		if (a_item.piece.enchantment.empty()) {
			return 2;
		}
		return a_item.piece.playerEnchanted ? 0 : 1;
	}

	// The most tempered first; two readings within StorageRules' tolerance are the same.
	std::weak_ordering CompareTempering(float a_left, float a_right)
	{
		if (StorageRules::SameHealth(a_left, a_right)) {
			return std::weak_ordering::equivalent;
		}
		return a_left > a_right ? std::weak_ordering::less : std::weak_ordering::greater;
	}

	// The lowest of `a_ids`' places in `a_places` (an id with no place counts none).
	std::size_t FirstPlace(const std::vector<std::uint32_t>& a_ids, const std::vector<std::pair<std::uint32_t, std::size_t>>& a_places)
	{
		std::size_t first = kNone;
		for (const auto id : a_ids) {
			const auto found = std::ranges::find(a_places, id, &std::pair<std::uint32_t, std::size_t>::first);
			if (found != a_places.end()) {
				first = (std::min)(first, found->second);
			}
		}
		return first;
	}

	// What the sort reads of the request: each outfit's place in the Wardrobe's own order and
	// each collection's in Request::chests, by id.
	struct Places
	{
		std::vector<std::pair<std::uint32_t, std::size_t>> outfits;
		std::vector<std::pair<std::uint32_t, std::size_t>> collections;
	};

	Places PlacesOf(const CaptureWindow::Request& a_request)
	{
		Places     places;
		const auto wardrobe = StorageBrowser::WardrobePlaces(a_request);
		for (std::size_t i = 0; i < a_request.existingOutfits.size(); ++i) {
			places.outfits.emplace_back(a_request.existingOutfits[i].id, wardrobe[i]);
		}
		for (std::size_t i = 0; i < a_request.chests.size(); ++i) {
			places.collections.emplace_back(a_request.chests[i].id, i);
		}
		return places;
	}

	std::weak_ordering CompareBy(Column a_column, const StorageItem& a_left, const StorageItem& a_right, const Places& a_places)
	{
		switch (a_column) {
		case Column::kName:
			return CompareNames(a_left.name, a_right.name);
		case Column::kEnchantment:
			return EnchantmentOrder(a_left) <=> EnchantmentOrder(a_right);
		case Column::kImprovement:
			return CompareTempering(a_left.health, a_right.health);
		case Column::kClass:
			return a_left.classOrder <=> a_right.classOrder;
		case Column::kType:
			return a_left.piece.typeOrder <=> a_right.piece.typeOrder;
		case Column::kSlot:
			return a_left.piece.slotOrder <=> a_right.piece.slotOrder;
		case Column::kOutfits:
			return FirstPlace(a_left.outfits, a_places.outfits) <=> FirstPlace(a_right.outfits, a_places.outfits);
		case Column::kCollections:
			return FirstPlace(a_left.collections, a_places.collections) <=> FirstPlace(a_right.collections, a_places.collections);
		}
		return std::weak_ordering::equivalent;
	}

	// The options `a_items` and `a_others` call for, in the dropdown's order (State::options).
	std::vector<FilterOption> OptionsOf(const CaptureWindow::Request& a_request, std::span<const StorageItem> a_items, std::span<const StorageItem> a_others)
	{
		const auto anyItem = [&](auto a_test) { return std::ranges::any_of(a_items, a_test) || std::ranges::any_of(a_others, a_test); };
		const auto uses = [&anyItem](std::uint32_t a_id, auto a_member) {
			return anyItem([&](const StorageItem& a_item) { return std::ranges::find(a_item.*a_member, a_id) != (a_item.*a_member).end(); });
		};
		std::vector<FilterOption> options;
		const auto&               outfits = a_request.existingOutfits;
		const auto                wardrobe = StorageBrowser::WardrobePlaces(a_request);
		std::vector<std::size_t>  order(outfits.size());
		for (std::size_t i = 0; i < order.size(); ++i) {
			order[i] = i;
		}
		std::ranges::sort(order, {}, [&wardrobe](std::size_t a_index) { return wardrobe[a_index]; });
		for (const auto index : order) {
			if (uses(outfits[index].id, &StorageItem::outfits)) {
				options.push_back({ .kind = FilterOption::Kind::kOutfit, .id = outfits[index].id });
			}
		}
		if (anyItem([](const StorageItem& a_item) { return a_item.outfits.empty(); })) {
			options.push_back({ .kind = FilterOption::Kind::kNoOutfit });
		}
		for (const auto& chest : a_request.chests) {
			if (uses(chest.id, &StorageItem::collections)) {
				options.push_back({ .kind = FilterOption::Kind::kCollection, .id = chest.id });
			}
		}
		return options;
	}

	bool Passes(const FilterOption& a_option, const StorageItem& a_item)
	{
		switch (a_option.kind) {
		case FilterOption::Kind::kOutfit:
			return std::ranges::find(a_item.outfits, a_option.id) != a_item.outfits.end();
		case FilterOption::Kind::kNoOutfit:
			return a_item.outfits.empty();
		case FilterOption::Kind::kCollection:
			return std::ranges::find(a_item.collections, a_option.id) != a_item.collections.end();
		}
		return false;
	}

	bool PassesFilter(const StorageBrowser::State& a_state, const StorageItem& a_item)
	{
		bool any = false;
		for (std::size_t i = 0; i < a_state.options.size(); ++i) {
			if (a_state.ticked[i] != 0) {
				any = true;
				if (Passes(a_state.options[i], a_item)) {
					return true;
				}
			}
		}
		return !any;
	}

	bool SameOption(const FilterOption& a_left, const FilterOption& a_right)
	{
		return a_left.kind == a_right.kind && a_left.id == a_right.id;
	}
}

namespace StorageBrowser
{
	// --- Browser ----------------------------------------------------------------

	void Refresh(State& a_state, const CaptureWindow::Request& a_request, std::span<const CaptureWindow::StorageItem> a_items,
		std::span<const CaptureWindow::StorageItem> a_others)
	{
		auto                      options = OptionsOf(a_request, a_items, a_others);
		std::vector<std::uint8_t> ticked(options.size(), 0);
		for (std::size_t i = 0; i < options.size(); ++i) {
			for (std::size_t j = 0; j < a_state.options.size() && j < a_state.ticked.size(); ++j) {
				if (a_state.ticked[j] != 0 && SameOption(options[i], a_state.options[j])) {
					ticked[i] = 1;
				}
			}
		}
		a_state.options = std::move(options);
		a_state.ticked = std::move(ticked);

		const std::string_view search{ a_state.search.data() };
		a_state.visible.clear();
		for (std::size_t i = 0; i < a_items.size(); ++i) {
			if (ExampleMod::ContainsIgnoringCase(a_items[i].name, search) && PassesFilter(a_state, a_items[i])) {
				a_state.visible.push_back(i);
			}
		}
		const auto places = PlacesOf(a_request);
		std::ranges::stable_sort(a_state.visible, [&](std::size_t a_left, std::size_t a_right) {
			const auto& left = a_items[a_left];
			const auto& right = a_items[a_right];
			if (left.fromPlayer != right.fromPlayer) {
				return left.fromPlayer;
			}
			for (const auto& key : a_state.sort) {
				const auto order = CompareBy(key.column, left, right, places);
				if (order != 0) {
					return key.descending ? order > 0 : order < 0;
				}
			}
			return CompareNames(left.name, right.name) < 0;
		});
	}

	void Click(State& a_state, Column a_column)
	{
		auto& keys = a_state.sort;
		if (!keys.empty() && keys.front().column == a_column) {
			keys.front().descending = !keys.front().descending;
			return;
		}
		std::erase_if(keys, [a_column](const SortKey& a_key) { return a_key.column == a_column; });
		keys.insert(keys.begin(), SortKey{ .column = a_column });
		if (keys.size() > kMaxSortKeys) {
			keys.resize(kMaxSortKeys);
		}
	}

	void SetSort(State& a_state, std::span<const SortKey> a_keys)
	{
		std::vector<SortKey> keys;
		for (const auto& key : a_keys) {
			const bool known = static_cast<std::size_t>(key.column) < kColumnCount;
			if (known && keys.size() < kMaxSortKeys && std::ranges::none_of(keys, [&key](const SortKey& a_kept) { return a_kept.column == key.column; })) {
				keys.push_back(key);
			}
		}
		if (keys.empty()) {
			keys.push_back({});
		}
		a_state.sort = std::move(keys);
	}

	bool IsSearching(const State& a_state)
	{
		return a_state.search[0] != '\0';
	}

	bool IsFiltering(const State& a_state)
	{
		return std::ranges::any_of(a_state.ticked, [](std::uint8_t a_ticked) { return a_ticked != 0; });
	}

	void ClearSearch(State& a_state)
	{
		a_state.search.fill('\0');
	}

	void ClearFilter(State& a_state)
	{
		std::ranges::fill(a_state.ticked, std::uint8_t{ 0 });
	}

	Ticked CountTicked(const State& a_state, const std::vector<bool>& a_ticks)
	{
		Ticked ticked;
		for (std::size_t i = 0; i < a_ticks.size(); ++i) {
			if (a_ticks[i]) {
				++ticked.count;
				if (std::ranges::find(a_state.visible, i) == a_state.visible.end()) {
					++ticked.hidden;
				}
			}
		}
		return ticked;
	}

	std::vector<std::size_t> WardrobePlaces(const CaptureWindow::Request& a_request)
	{
		const auto& outfits = a_request.existingOutfits;
		const auto& folders = a_request.folders;
		const auto  folderOf = [&folders](std::uint32_t a_folder) {
			const auto found = std::ranges::find(folders, a_folder, &CaptureWindow::FolderInfo::id);
			return static_cast<std::size_t>(found - folders.begin());  // folders.size() for Uncategorized
		};
		std::vector<std::size_t> order(outfits.size());
		for (std::size_t i = 0; i < order.size(); ++i) {
			order[i] = i;
		}
		std::ranges::stable_sort(order, [&](std::size_t a_left, std::size_t a_right) {
			const auto left = std::pair{ folderOf(outfits[a_left].folder), outfits[a_left].order };
			const auto right = std::pair{ folderOf(outfits[a_right].folder), outfits[a_right].order };
			return left < right;
		});
		std::vector<std::size_t> places(outfits.size());
		for (std::size_t place = 0; place < order.size(); ++place) {
			places[order[place]] = place;
		}
		return places;
	}
}
