#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "OutfitBrowser.h"

namespace
{
	using CaptureWindow::kSituationGroup;
	using Situations::Situation;

	// Request::categories as Plugin.cpp builds it: Default and the situations, one per row of
	// `assigned`.
	CaptureWindow::Request MakeRequest()
	{
		CaptureWindow::Request request;
		request.categories = {
			{ kSituationGroup, "Default" },
			{ kSituationGroup, "Town" },
			{ kSituationGroup, "Castle" },
			{ kSituationGroup, "Home" },
			{ kSituationGroup, "Sleep" },
			{ kSituationGroup, "Cold" },
		};
		request.existingOutfits = {
			{ .name = "iron set", .id = 1 },
			{ .name = "Guard Uniform", .id = 2 },
			{ .name = "Town Dress", .id = 3 },
			{ .name = "Bare", .id = 4 },
			{ .name = "Scout", .id = 5 },
		};
		// Default, Town, Castle, Home, Sleep, Cold. A row shows only what it holds: Town's "Guard
		// Uniform" is hidden behind its chosen "Scout", Home's "Bare" is on its list with none
		// chosen, and the random Cold holds its whole list.
		request.situations = {
			{ .situation = Situation::kDefault, .name = "Default" },
			{ .situation = Situation::kTown, .name = "Town" },
			{ .situation = Situation::kCastle, .name = "Castle" },
			{ .situation = Situation::kHome, .name = "Home" },
			{ .situation = Situation::kSleep, .name = "Sleep" },
			{ .situation = Situation::kCold, .name = "Cold" },
		};
		request.assigned = {
			{ .row = { .outfits = { 3 }, .chosen = 3 } },
			{ .row = { .outfits = { 5, 2 }, .chosen = 5 } },
			{},
			{ .row = { .outfits = { 4 } } },
			{ .row = { .outfits = { 3 }, .chosen = 3 } },
			{ .row = { .outfits = { 2 }, .random = true } },
		};
		return request;
	}

	std::vector<std::string> VisibleNames(const OutfitBrowser::State& state, const CaptureWindow::Request& request)
	{
		std::vector<std::string> names;
		for (const int index : state.visible) {
			names.push_back(request.existingOutfits[static_cast<std::size_t>(index)].name);
		}
		return names;
	}

	// The names of the rows holding outfit `outfit`, in Request::categories' order.
	std::vector<std::string> RowNames(const OutfitBrowser::State& state, const CaptureWindow::Request& request, std::size_t outfit)
	{
		std::vector<std::string> names;
		for (const int index : state.categories[outfit]) {
			names.push_back(request.categories[static_cast<std::size_t>(index)].name);
		}
		return names;
	}

	void Sort(OutfitBrowser::State& state, const CaptureWindow::Request& request, OutfitBrowser::SortKey key, bool descending = false)
	{
		OutfitBrowser::SetSort(state, request, key, descending);
	}

	OutfitIcons::Icon IconOf(std::size_t key, std::size_t color)
	{
		return { std::string{ OutfitIcons::kKeys[key] }, std::string{ OutfitIcons::kColors[color].key } };
	}

	void Tick(OutfitBrowser::State& state, const std::string& group, const std::string& label)
	{
		for (std::size_t i = 0; i < state.filter.size(); ++i) {
			if (state.filter[i].group == group && state.filter[i].label == label) {
				state.filterTicked[i] = true;
				return;
			}
		}
		FAIL("no filter row " << group << " / " << label);
	}

	void Search(OutfitBrowser::State& state, const char* text)
	{
		state.search.fill('\0');
		std::strncpy(state.search.data(), text, state.search.size() - 1);
	}
}

TEST_CASE("Reset lists every outfit by name, ignoring case", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "Guard Uniform", "iron set", "Scout", "Town Dress" });
	CHECK(state.sort == OutfitBrowser::SortKey::kName);
	CHECK_FALSE(state.descending);
	CHECK_FALSE(OutfitBrowser::IsSearching(state));
	CHECK_FALSE(OutfitBrowser::IsFiltering(state));
	CHECK(OutfitBrowser::FilterPreview(state) == "Any category");
}

TEST_CASE("Reset starts in the sort it is given", "[browser]")
{
	// Icons as in the icon sort's test below; the Icon sort, not the default Name, shows Reset took the key.
	auto request = MakeRequest();
	request.existingOutfits[0].icon = IconOf(4, 2);
	request.existingOutfits[1].icon = IconOf(0, 0);
	request.existingOutfits[2].icon = IconOf(4, 0);
	request.existingOutfits[3].icon = { "unknown/icon", "unknown-colour" };
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kIcon, true);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "iron set", "Town Dress", "Scout", "Guard Uniform" });
	CHECK(state.sort == OutfitBrowser::SortKey::kIcon);
	CHECK(state.descending);
}

TEST_CASE("The rows holding the outfit, in their order", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	CHECK(RowNames(state, request, 2) == std::vector<std::string>{ "Default", "Sleep" });  // Town Dress
	CHECK(RowNames(state, request, 4) == std::vector<std::string>{ "Town" });              // Scout, chosen over Guard Uniform
	CHECK(RowNames(state, request, 1) == std::vector<std::string>{ "Cold" });              // Guard Uniform: the random row's list
	CHECK(state.categories[3].empty());                                                    // Bare: on Home's list with none chosen
	CHECK(state.categories[0].empty());                                                    // iron set
}

TEST_CASE("Situation marks name the situations, never Default", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	CHECK(state.situations[2] == "For Sleep");  // Town Dress: Default and Sleep
	CHECK(state.situations[4] == "For Town");   // Scout
	CHECK(state.situations[1] == "For Cold");   // Guard Uniform
	CHECK(state.situations[0].empty());         // iron set
}

TEST_CASE("Filter rows follow the rows, then the No row", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	std::vector<std::string> labels;
	for (const auto& row : state.filter) {
		labels.push_back(row.label);
	}
	CHECK(labels == std::vector<std::string>{ "Default", "Town", "Castle", "Home", "Sleep", "Cold", "No Situation" });
}

TEST_CASE("Search matches part of the name, ignoring ASCII case", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Search(state, "IRON");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "iron set" });

	Search(state, "o");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Guard Uniform", "iron set", "Scout", "Town Dress" });

	OutfitBrowser::ClearSearch(state);
	OutfitBrowser::Refresh(state, request);
	CHECK(state.visible.size() == request.existingOutfits.size());
}

TEST_CASE("Filter: any ticked row matches", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);

	Tick(state, kSituationGroup, "Town");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Scout" });

	Tick(state, kSituationGroup, "Cold");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Guard Uniform", "Scout" });
	CHECK(OutfitBrowser::FilterPreview(state) == "Town, Cold");

	OutfitBrowser::ClearFilter(state);
	OutfitBrowser::Refresh(state, request);
	CHECK_FALSE(OutfitBrowser::IsFiltering(state));
	CHECK(state.visible.size() == request.existingOutfits.size());
}

TEST_CASE("The No row matches outfits on none of the rows", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Tick(state, kSituationGroup, "No Situation");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "iron set" });

	Tick(state, kSituationGroup, "Sleep");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "iron set", "Town Dress" });
}

TEST_CASE("Search and filter combine", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Tick(state, kSituationGroup, "No Situation");
	Search(state, "s");
	OutfitBrowser::Refresh(state, request);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "iron set" });
}

TEST_CASE("Name sort descending reverses the order", "[browser]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Sort(state, request, OutfitBrowser::SortKey::kName, true);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Town Dress", "Scout", "iron set", "Guard Uniform", "Bare" });
}

TEST_CASE("Icon sort: the icon's order, then its colour's, then the name", "[browser]")
{
	auto request = MakeRequest();
	request.existingOutfits[0].icon = IconOf(4, 2);                          // iron set: body, pink
	request.existingOutfits[1].icon = IconOf(0, 0);                          // Guard Uniform: helmet, white
	request.existingOutfits[2].icon = IconOf(4, 0);                          // Town Dress: body, white
	request.existingOutfits[3].icon = { "unknown/icon", "unknown-colour" };  // Bare: an icon and a colour not in the tables
	// Scout keeps the default: body, white, as Town Dress has.
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Sort(state, request, OutfitBrowser::SortKey::kIcon);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Guard Uniform", "Scout", "Town Dress", "iron set", "Bare" });
	Sort(state, request, OutfitBrowser::SortKey::kIcon, true);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "iron set", "Town Dress", "Scout", "Guard Uniform" });
}

TEST_CASE("Icon sort puts the layers after the other outfits, whatever their icons", "[browser]")
{
	auto request = MakeRequest();
	request.existingOutfits[0].icon = IconOf(4, 2);  // iron set: body, pink
	request.existingOutfits[1].icon = IconOf(0, 0);  // Guard Uniform: helmet, white
	request.existingOutfits[1].layer = true;         // first by its icon, but a layer
	request.existingOutfits[2].icon = IconOf(4, 0);  // Town Dress: body, white
	request.existingOutfits[3].icon = IconOf(0, 0);  // Bare: helmet, white
	request.existingOutfits[3].layer = true;
	// Scout keeps the default: body, white, as Town Dress has.
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Sort(state, request, OutfitBrowser::SortKey::kIcon);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Scout", "Town Dress", "iron set", "Bare", "Guard Uniform" });
	Sort(state, request, OutfitBrowser::SortKey::kIcon, true);
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Guard Uniform", "Bare", "iron set", "Town Dress", "Scout" });
	Sort(state, request, OutfitBrowser::SortKey::kName);  // Name pays no heed to it
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "Guard Uniform", "iron set", "Scout", "Town Dress" });
}

TEST_CASE("Rebuild keeps the search and sort for changed outfits and rows", "[browser]")
{
	auto                 request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	Search(state, "s");
	Tick(state, kSituationGroup, "Town");
	Sort(state, request, OutfitBrowser::SortKey::kName, true);

	request.existingOutfits[0].name = "Steel Set";  // iron set, renamed and chosen for Town in Scout's place
	request.assigned[1].row.chosen = 1;
	OutfitBrowser::Rebuild(state, request);
	CHECK(OutfitBrowser::IsSearching(state));
	CHECK_FALSE(OutfitBrowser::IsFiltering(state));
	CHECK(state.sort == OutfitBrowser::SortKey::kName);
	CHECK(state.descending);
	CHECK(RowNames(state, request, 0) == std::vector<std::string>{ "Town" });
	CHECK(state.categories[4].empty());  // Scout
	// "s" matches Steel Set, Scout and Town Dress, by name descending.
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Town Dress", "Steel Set", "Scout" });
}

namespace
{
	// MakeRequest with two categories, Guards over Travel: Guard Uniform and Scout in Guards, Town
	// Dress in Travel, iron set and Bare in none.
	CaptureWindow::Request MakeFolderRequest()
	{
		auto request = MakeRequest();
		request.folders = { { .id = 7, .name = "Guards" }, { .id = 3, .name = "Travel" } };
		request.existingOutfits[1].folder = 7;
		request.existingOutfits[4].folder = 7;
		request.existingOutfits[2].folder = 3;
		return request;
	}

	// Each section's category id and its outfits' names, in order.
	std::vector<std::pair<std::uint32_t, std::vector<std::string>>> Sections(const OutfitBrowser::State& state, const CaptureWindow::Request& request)
	{
		std::vector<std::pair<std::uint32_t, std::vector<std::string>>> sections;
		const auto                                                      names = VisibleNames(state, request);
		for (const auto& section : state.sections) {
			sections.push_back({ section.folder, std::vector<std::string>(names.begin() + static_cast<std::ptrdiff_t>(section.begin),
													 names.begin() + static_cast<std::ptrdiff_t>(section.begin + section.count)) });
		}
		return sections;
	}
}

TEST_CASE("With no category the list has no headings", "[browser][categories]")
{
	const auto           request = MakeRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	CHECK(state.sections.empty());
	CHECK(VisibleNames(state, request) == std::vector<std::string>{ "Bare", "Guard Uniform", "iron set", "Scout", "Town Dress" });
}

TEST_CASE("Categories list in their order, Uncategorized last, each sorted within", "[browser][categories]")
{
	auto request = MakeFolderRequest();
	request.folders.push_back({ .id = 9, .name = "Empty" });
	request.existingOutfits[3].folder = 42;  // Bare, in a category the request does not list: Uncategorized
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	using Run = std::pair<std::uint32_t, std::vector<std::string>>;
	CHECK(Sections(state, request) == std::vector<Run>{ { 7, { "Guard Uniform", "Scout" } }, { 3, { "Town Dress" } }, { 9, {} }, { 0, { "Bare", "iron set" } } });

	Sort(state, request, OutfitBrowser::SortKey::kName, true);
	CHECK(Sections(state, request) == std::vector<Run>{ { 7, { "Scout", "Guard Uniform" } }, { 3, { "Town Dress" } }, { 9, {} }, { 0, { "iron set", "Bare" } } });
}

TEST_CASE("Uncategorized shows with no outfit in it", "[browser][categories]")
{
	auto request = MakeFolderRequest();
	for (auto& outfit : request.existingOutfits) {
		outfit.folder = 3;
	}
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	REQUIRE(state.sections.size() == 3);
	CHECK(state.sections[0].count == 0);
	CHECK(state.sections[1].count == 5);
	CHECK(state.sections[2].folder == 0);
	CHECK(state.sections[2].count == 0);
}

TEST_CASE("The search hides categories with no match and shows those left open", "[browser][categories]")
{
	const auto           request = MakeFolderRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	CHECK(OutfitBrowser::Toggle(state, 7));
	CHECK_FALSE(OutfitBrowser::IsOpen(state, 7));
	CHECK(OutfitBrowser::IsOpen(state, 3));

	Search(state, "sc");
	OutfitBrowser::Refresh(state, request);
	using Run = std::pair<std::uint32_t, std::vector<std::string>>;
	CHECK(Sections(state, request) == std::vector<Run>{ { 7, { "Scout" } } });
	CHECK(OutfitBrowser::IsOpen(state, 7));
	CHECK_FALSE(OutfitBrowser::Toggle(state, 7));  // a click does nothing while the search narrows the list

	Search(state, "nothing like it");
	OutfitBrowser::Refresh(state, request);
	CHECK(state.sections.empty());

	OutfitBrowser::ClearSearch(state);
	OutfitBrowser::Refresh(state, request);
	CHECK(state.sections.size() == 3);
	CHECK_FALSE(OutfitBrowser::IsOpen(state, 7));  // closed again, as it was
}

TEST_CASE("Closed headings stay closed, but those of categories gone", "[browser][categories]")
{
	auto                 request = MakeFolderRequest();
	OutfitBrowser::State state;
	state.collapsed = { 3, 0, 5 };  // 5: a category removed since the INI was written
	OutfitBrowser::Reset(state, request);
	CHECK(state.collapsed == std::vector<std::uint32_t>{ 3, 0 });
	CHECK(OutfitBrowser::Toggle(state, 3));
	CHECK(OutfitBrowser::IsOpen(state, 3));

	request.folders.erase(request.folders.begin());  // Guards removed
	OutfitBrowser::Toggle(state, 7);
	OutfitBrowser::Rebuild(state, request);
	CHECK(state.collapsed == std::vector<std::uint32_t>{ 0 });
	CHECK(OutfitBrowser::OpenFolder(state, 0));
	CHECK_FALSE(OutfitBrowser::OpenFolder(state, 0));
}

namespace
{
	// The library's file order (ExistingOutfit::order): Town Dress, Scout, Bare, Guard Uniform, iron set.
	void SetFileOrder(CaptureWindow::Request& request)
	{
		constexpr std::size_t kIndices[] = { 2, 4, 3, 1, 0 };  // into existingOutfits, in that order
		for (std::size_t order = 0; order < std::size(kIndices); ++order) {
			request.existingOutfits[kIndices[order]].order = order;
		}
	}

	bool SamePlace(const std::optional<OutfitBrowser::Place>& place, std::uint32_t folder, std::uint32_t anchor, bool after)
	{
		return place && place->folder == folder && place->anchor == anchor && place->after == after;
	}
}

TEST_CASE("Custom keeps the file's order within each category and never reverses", "[browser][categories]")
{
	auto request = MakeFolderRequest();
	SetFileOrder(request);
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kCustom, true);
	CHECK_FALSE(state.descending);
	using Run = std::pair<std::uint32_t, std::vector<std::string>>;
	const std::vector<Run> custom{ { 7, { "Scout", "Guard Uniform" } }, { 3, { "Town Dress" } }, { 0, { "Bare", "iron set" } } };
	CHECK(Sections(state, request) == custom);

	Sort(state, request, OutfitBrowser::SortKey::kName);
	Sort(state, request, OutfitBrowser::SortKey::kCustom, true);
	CHECK_FALSE(state.descending);
	CHECK(Sections(state, request) == custom);
}

TEST_CASE("A drop under Custom goes by the row shown, in its category", "[browser][categories]")
{
	auto request = MakeFolderRequest();
	SetFileOrder(request);
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kCustom);
	// Shown: Scout, Guard Uniform | Town Dress | Bare, iron set.
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 0, false, {}), 7, 5, false));  // before Scout
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 0, true, {}), 7, 2, false));   // before Guard Uniform
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 1, true, {}), 7, 2, true));    // after Guard Uniform, the last of Guards
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 2, true, {}), 3, 3, true));    // after Town Dress
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 3, false, {}), 0, 4, false));  // before Bare, Uncategorized
}

TEST_CASE("A drop during a search never puts a hidden row between", "[browser][categories]")
{
	auto request = MakeRequest();  // no category: no headings
	SetFileOrder(request);
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kCustom);
	Search(state, "o");
	OutfitBrowser::Refresh(state, request);
	REQUIRE(VisibleNames(state, request) == std::vector<std::string>{ "Town Dress", "Scout", "Guard Uniform", "iron set" });  // Bare hidden
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 1, true, {}), 0, 2, false));                                       // right before Guard Uniform, after Bare
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 3, true, {}), 0, 1, true));                                        // after iron set
}

TEST_CASE("Outfits dropped together go next to a row that stays", "[browser][categories]")
{
	auto request = MakeRequest();  // no category: no headings
	SetFileOrder(request);
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kCustom);
	// Shown: Town Dress, Scout, Bare, Guard Uniform, iron set.
	using Ids = std::vector<std::uint32_t>;
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 1, false, Ids{ 5, 2 }), 0, 3, true));  // over Scout, carried: it stays after Town Dress
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 3, true, Ids{ 5, 2 }), 0, 1, false));  // under Guard Uniform: before iron set
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 4, false, Ids{ 5, 1 }), 0, 2, true));  // over iron set, the last and carried: after Guard Uniform
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 0, false, Ids{ 3, 5, 4, 2, 1 }));          // no row stays
}

TEST_CASE("A drop where the outfits stand already is none", "[browser][categories]")
{
	auto request = MakeRequest();  // no category: no headings
	SetFileOrder(request);
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kCustom);
	// Shown: Town Dress, Scout, Bare, Guard Uniform, iron set.
	using Ids = std::vector<std::uint32_t>;
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 2, false, Ids{ 4 }));                       // Bare over itself
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 2, true, Ids{ 4 }));                        // under itself
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 1, true, Ids{ 4 }));                        // under the row before it
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 3, false, Ids{ 4 }));                       // over the row after it
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 3, true, Ids{ 4 }), 0, 1, false));      // under the row after it: before iron set
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 4, true, Ids{ 2, 1 }));                     // the last two, under the last
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 2, true, Ids{ 2, 1 }));                     // and under the row before them
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 2, false, Ids{ 2, 1 }), 0, 4, false));  // over that row: before Bare

	// A row the search hides stands between Scout and the next row shown: a drop by that row moves
	// Scout past it, one where Scout stands does not.
	Search(state, "o");
	OutfitBrowser::Refresh(state, request);
	REQUIRE(VisibleNames(state, request) == std::vector<std::string>{ "Town Dress", "Scout", "Guard Uniform", "iron set" });  // Bare hidden
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 1, true, Ids{ 5 }), 0, 2, false));                                 // Scout, right before Guard Uniform
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 0, true, Ids{ 5 }));                                                   // under Town Dress: where it stands
}

TEST_CASE("Outfits dropped together take the category of the row dropped by", "[browser][categories]")
{
	auto request = MakeFolderRequest();
	SetFileOrder(request);
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request, OutfitBrowser::SortKey::kCustom);
	// Shown: Scout, Guard Uniform | Town Dress | Bare, iron set.
	using Ids = std::vector<std::uint32_t>;
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 1, false, Ids{ 5, 4 }), 7, 2, false));  // Scout stands there, Bare comes from Uncategorized
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 1, false, Ids{ 5 }));                       // Scout alone: where it stands
	CHECK(SamePlace(OutfitBrowser::PlaceAt(state, request, 2, false, Ids{ 5, 2 }), 3, 3, false));  // all of Guards, before Town Dress
	CHECK_FALSE(OutfitBrowser::PlaceAt(state, request, 0, false, Ids{ 5, 2 }));                    // among themselves: no row of Guards stays
}

TEST_CASE("A range takes the rows shown between two outfits, in the list's order", "[browser][range]")
{
	const auto           request = MakeRequest();  // no category: no headings
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	// Shown: Bare, Guard Uniform, iron set, Scout, Town Dress.
	using Ids = std::vector<std::uint32_t>;
	CHECK(OutfitBrowser::RangeOf(state, request, 2, 5) == Ids{ 2, 1, 5 });
	CHECK(OutfitBrowser::RangeOf(state, request, 5, 2) == Ids{ 2, 1, 5 });  // upwards: the same rows
	CHECK(OutfitBrowser::RangeOf(state, request, 4, 4) == Ids{ 4 });
	CHECK(OutfitBrowser::RangeOf(state, request, 0, 4).empty());  // no row to start from

	Search(state, "o");
	OutfitBrowser::Refresh(state, request);
	CHECK(OutfitBrowser::RangeOf(state, request, 2, 3) == Ids{ 2, 1, 5, 3 });
	CHECK(OutfitBrowser::RangeOf(state, request, 4, 3).empty());  // Bare is hidden
}

TEST_CASE("A range crosses headings and leaves out the rows under a closed one", "[browser][range]")
{
	const auto           request = MakeFolderRequest();
	OutfitBrowser::State state;
	OutfitBrowser::Reset(state, request);
	// Shown: Guard Uniform, Scout | Town Dress | Bare, iron set.
	using Ids = std::vector<std::uint32_t>;
	CHECK(OutfitBrowser::RangeOf(state, request, 5, 4) == Ids{ 5, 3, 4 });

	CHECK(OutfitBrowser::Toggle(state, 3));
	CHECK(OutfitBrowser::RangeOf(state, request, 5, 4) == Ids{ 5, 4 });
	CHECK(OutfitBrowser::RangeOf(state, request, 3, 4).empty());  // Town Dress is under the closed heading
}

TEST_CASE("Outfit colours are named by key; an unknown key draws the default", "[icons]")
{
	CHECK(OutfitIcons::ColorOf("glass-teal-light").name == Strings::Text::kColorGlassTealLight);
	CHECK(OutfitIcons::ColorOf("glass-teal-light").rgb == 0x6EC7BCu);
	CHECK(OutfitIcons::ColorOf("#eaeaea").key == OutfitIcons::kDefaultColor);
	CHECK(OutfitIcons::ColorOrder("#eaeaea") == OutfitIcons::kColors.size());
	CHECK(OutfitIcons::ColorOf(OutfitIcons::kDefaultColor).rgb == 0xEAEAEAu);
	CHECK(OutfitIcons::kKeys[OutfitIcons::KeyOrder(OutfitIcons::kDefaultKey)] == OutfitIcons::kDefaultKey);
}

TEST_CASE("Outfit colour keys are unique and in lower case", "[icons]")
{
	for (std::size_t i = 0; i < OutfitIcons::kColors.size(); ++i) {
		const auto key = OutfitIcons::kColors[i].key;
		CHECK(OutfitIcons::ColorOrder(key) == i);
		CHECK(std::ranges::none_of(key, [](char a_c) { return a_c >= 'A' && a_c <= 'Z'; }));
	}
}

TEST_CASE("A new outfit's icon: body first, then head, circlet, hands, feet, amulet, ring, any", "[icons]")
{
	constexpr std::uint32_t    kHair = 1u << 1;
	constexpr std::uint32_t    kBody = 1u << 2;
	constexpr std::uint32_t    kHands = 1u << 3;
	constexpr std::uint32_t    kRing = 1u << 6;
	constexpr std::uint32_t    kTail = 1u << 10;
	constexpr std::string_view kHood = "skyui/icons_item_psychosteve/clothing_head";
	constexpr std::string_view kGloves = "skyui/icons_item_psychosteve/lightarmor_hands";
	constexpr std::string_view kRingKey = "skyui/icons_item_psychosteve/armor_ring";
	constexpr std::string_view kCloak = "i4iconaddon/icons/clothing_cloak";
	constexpr std::string_view kRobe = "skyui/icons_item_psychosteve/clothing_body";
	const auto                 all = [](std::string_view) { return true; };

	// Head before hands and ring, whatever the order of the pieces.
	CHECK(OutfitIcons::SuggestKey({ { kRing, kRingKey }, { kHands, kGloves }, { kHair, kHood } }, all) == kHood);
	// Body first; a piece on several slots counts for each.
	CHECK(OutfitIcons::SuggestKey({ { kHair, kHood }, { kBody | kHands, kRobe } }, all) == kRobe);
	// A key the picker does not list, and one whose PNG is not loaded, are passed over.
	CHECK(OutfitIcons::SuggestKey({ { kBody, "skyui/icons_item_psychosteve/default_armor" }, { kHands, kGloves } }, all) == kGloves);
	CHECK(OutfitIcons::SuggestKey({ { kBody, kRobe }, { kHands, kGloves } }, [&](std::string_view key) { return key != kRobe; }) == kGloves);
	// A piece on no listed slot comes last.
	CHECK(OutfitIcons::SuggestKey({ { kTail, kCloak }, { kRing, kRingKey } }, all) == kRingKey);
	CHECK(OutfitIcons::SuggestKey({ { kTail, kCloak } }, all) == kCloak);
	CHECK(OutfitIcons::SuggestKey({ { 0, "" } }, all) == OutfitIcons::kDefaultKey);
	CHECK(OutfitIcons::SuggestKey({}, all) == OutfitIcons::kDefaultKey);
}
