#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "StorageBrowser.h"

namespace
{
	using StorageBrowser::Column;
	using StorageBrowser::FilterOption;
	using Kind = StorageBrowser::FilterOption::Kind;

	CaptureWindow::StorageItem Item(std::string a_name, std::vector<std::uint32_t> a_outfits = {}, std::vector<std::uint32_t> a_collections = {})
	{
		CaptureWindow::StorageItem item;
		item.piece.name = a_name;
		item.name = std::move(a_name);
		item.outfits = std::move(a_outfits);
		item.collections = std::move(a_collections);
		return item;
	}

	// Outfits 1 to 3: 3 in category 20 (listed first), 1 and 2 Uncategorized, 2 before 1 in the
	// file's order. Collections 7 and 8, in that order.
	CaptureWindow::Request MakeRequest()
	{
		CaptureWindow::Request request;
		request.existingOutfits = {
			{ .name = "Adventurer", .id = 1, .order = 5 },
			{ .name = "Bard", .id = 2, .order = 1 },
			{ .name = "Court", .id = 3, .folder = 20, .order = 9 },
		};
		request.folders = { { .id = 20, .name = "Formal" } };
		request.chests = { { .name = "Rings", .id = 7 }, { .name = "Boots", .id = 8 } };
		return request;
	}

	std::vector<std::string> Names(const StorageBrowser::State& a_state, const std::vector<CaptureWindow::StorageItem>& a_items)
	{
		std::vector<std::string> names;
		for (const auto index : a_state.visible) {
			names.push_back(a_items[index].name);
		}
		return names;
	}

	void Search(StorageBrowser::State& a_state, const char* a_text)
	{
		a_state.search.fill('\0');
		std::strncpy(a_state.search.data(), a_text, a_state.search.size() - 1);
	}
}

TEST_CASE("StorageBrowser lists by name, ASCII case ignored, the player's items first", "[storage]")
{
	const auto request = MakeRequest();
	auto       items = std::vector{ Item("steel boots"), Item("Iron Helmet"), Item("Amulet") };
	items[1].fromPlayer = true;

	StorageBrowser::State state;
	StorageBrowser::Refresh(state, request, items);
	CHECK(Names(state, items) == std::vector<std::string>{ "Iron Helmet", "Amulet", "steel boots" });
}

TEST_CASE("StorageBrowser searches by name and filters by outfit or collection", "[storage]")
{
	const auto request = MakeRequest();
	const auto items = std::vector{ Item("Iron Helmet", { 1 }), Item("Iron Boots", { 2 }, { 8 }), Item("Gold Ring", {}, { 7 }), Item("Hood") };

	StorageBrowser::State state;
	StorageBrowser::Refresh(state, request, items);
	// Court first (its category leads), then Bard before Adventurer (the file's order); Court
	// uses no item, so it is not offered.
	REQUIRE(state.options.size() == 5);
	CHECK(state.options[0].id == 2);
	CHECK(state.options[1].id == 1);
	CHECK(state.options[2].kind == Kind::kNoOutfit);
	CHECK(state.options[3].id == 7);
	CHECK(state.options[4].id == 8);

	SECTION("search")
	{
		Search(state, "iron");
		StorageBrowser::Refresh(state, request, items);
		CHECK(Names(state, items) == std::vector<std::string>{ "Iron Boots", "Iron Helmet" });
	}
	SECTION("any ticked option, and the search with it")
	{
		state.ticked[1] = 1;  // Adventurer
		state.ticked[2] = 1;  // No outfit
		StorageBrowser::Refresh(state, request, items);
		CHECK(Names(state, items) == std::vector<std::string>{ "Gold Ring", "Hood", "Iron Helmet" });
		Search(state, "RING");
		StorageBrowser::Refresh(state, request, items);
		CHECK(Names(state, items) == std::vector<std::string>{ "Gold Ring" });
	}
	SECTION("a tick lasts while its option does")
	{
		state.ticked[4] = 1;  // Boots
		const auto fewer = std::vector{ Item("Iron Boots", { 2 }, { 8 }) };
		StorageBrowser::Refresh(state, request, fewer);
		REQUIRE(state.options.size() == 2);
		CHECK(state.ticked == std::vector<std::uint8_t>{ 0, 1 });
		CHECK(StorageBrowser::IsFiltering(state));
	}
	SECTION("the other tab's items keep their options and ticks, and list nothing")
	{
		state.ticked[0] = 1;  // Bard
		state.ticked[3] = 1;  // Rings
		const auto other = std::vector{ Item("Hood") };
		StorageBrowser::Refresh(state, request, other, items);
		CHECK(state.options.size() == 5);
		CHECK(state.ticked == std::vector<std::uint8_t>{ 1, 0, 0, 1, 0 });
		CHECK(Names(state, other).empty());
	}
}

TEST_CASE("StorageBrowser sorts by the columns clicked last, up to three", "[storage]")
{
	const auto request = MakeRequest();
	auto       items = std::vector{ Item("A"), Item("B"), Item("C"), Item("D") };
	items[0].piece.enchantment = "Fortify Health";  // the armor's own
	items[1].piece.enchantment = "Fortify Magicka";
	items[1].piece.playerEnchanted = true;
	items[2].health = 1.6f;
	items[3].health = 1.2f;
	items[0].piece.typeOrder = 2;
	items[1].piece.typeOrder = 2;
	items[2].piece.typeOrder = 1;
	items[3].piece.typeOrder = 2;

	StorageBrowser::State state;
	StorageBrowser::Click(state, Column::kEnchantment);
	StorageBrowser::Refresh(state, request, items);
	CHECK(Names(state, items) == std::vector<std::string>{ "B", "A", "C", "D" });

	StorageBrowser::Click(state, Column::kImprovement);
	StorageBrowser::Refresh(state, request, items);
	CHECK(Names(state, items) == std::vector<std::string>{ "C", "D", "B", "A" });

	StorageBrowser::Click(state, Column::kType);
	StorageBrowser::Refresh(state, request, items);
	CHECK(Names(state, items) == std::vector<std::string>{ "C", "D", "B", "A" });
	REQUIRE(state.sort.size() == 3);  // Type, Improvement, Enchantment: Name fell off

	StorageBrowser::Click(state, Column::kType);  // the first key again: reversed
	StorageBrowser::Refresh(state, request, items);
	CHECK(state.sort.front().descending);
	CHECK(Names(state, items) == std::vector<std::string>{ "D", "B", "A", "C" });

	StorageBrowser::Click(state, Column::kEnchantment);  // an older key comes first, ascending
	CHECK(state.sort.size() == 3);
	CHECK(state.sort[0].column == Column::kEnchantment);
	CHECK(!state.sort[0].descending);
	CHECK(state.sort[1].column == Column::kType);
	CHECK(state.sort[2].column == Column::kImprovement);
}

TEST_CASE("StorageBrowser sorts outfits by the Wardrobe's order, none last", "[storage]")
{
	const auto request = MakeRequest();
	const auto items = std::vector{ Item("A", { 1 }), Item("B"), Item("C", { 1, 3 }), Item("D", { 2 }) };

	StorageBrowser::State state;
	StorageBrowser::Click(state, Column::kOutfits);
	StorageBrowser::Refresh(state, request, items);
	CHECK(Names(state, items) == std::vector<std::string>{ "C", "D", "A", "B" });
}

TEST_CASE("StorageBrowser keeps a sort as the INI gave it", "[storage]")
{
	StorageBrowser::State                      state;
	const std::vector<StorageBrowser::SortKey> keys{ { Column::kType, true }, { Column::kType, false }, { static_cast<Column>(42), false }, { Column::kSlot, false },
		{ Column::kName, false }, { Column::kClass, false } };
	StorageBrowser::SetSort(state, keys);
	REQUIRE(state.sort.size() == 3);
	CHECK(state.sort[0].column == Column::kType);
	CHECK(state.sort[0].descending);
	CHECK(state.sort[1].column == Column::kSlot);
	CHECK(state.sort[2].column == Column::kName);

	StorageBrowser::SetSort(state, {});
	REQUIRE(state.sort.size() == 1);
	CHECK(state.sort[0].column == Column::kName);
}

TEST_CASE("StorageBrowser counts the ticked items the list hides", "[storage]")
{
	const auto request = MakeRequest();
	const auto items = std::vector{ Item("Iron Helmet"), Item("Gold Ring"), Item("Iron Boots") };

	StorageBrowser::State state;
	Search(state, "iron");
	StorageBrowser::Refresh(state, request, items);
	const auto ticked = StorageBrowser::CountTicked(state, { true, true, false });
	CHECK(ticked.count == 2);
	CHECK(ticked.hidden == 1);
}
