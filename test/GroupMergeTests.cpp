#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GroupMerge.h"
#include "GroupTable.h"
#include "OutfitRows.h"

namespace
{
	using GroupTable::StoredRow;
	using OutfitRows::Row;
	using OutfitRows::Rows;

	// Outfits 1 to 49 are bases, 50 to 98 layers; 99 has left the library.
	bool IsLayer(std::uint32_t a_outfit)
	{
		return a_outfit >= 50;
	}

	bool InLibrary(std::uint32_t a_outfit)
	{
		return a_outfit != 99;
	}

	// The Default is row 0, Town row 1, Rain row 2; any other key is unknown.
	std::optional<std::size_t> RowOf(std::string_view a_key)
	{
		if (a_key == "Default") {
			return 0;
		}
		if (a_key == "Town") {
			return 1;
		}
		return a_key == "Rain" ? std::optional<std::size_t>{ 2 } : std::nullopt;
	}

	Rows Merge(const std::vector<StoredRow>& a_rows, const std::vector<std::string>& a_fitting, const Rows& a_previous = {})
	{
		return GroupMerge::Merge(a_rows, a_fitting, a_previous, RowOf, IsLayer, InLibrary);
	}

	std::optional<std::string> FindGiver(const std::vector<StoredRow>& a_rows, const std::vector<std::string>& a_fitting, std::size_t a_index, bool a_layer)
	{
		return GroupMerge::FindGiver(a_rows, a_fitting, a_index, a_layer, RowOf, IsLayer, InLibrary);
	}
}

TEST_CASE("One group's rows are worn as they are: the first base and the first layer", "[groups]")
{
	const std::vector<StoredRow> rows{
		{ "Guards", "Default", { .outfits = { 3, 50 } } },
		{ "Guards", "Rain", { .outfits = { 51 } } },
		{ "Guards", "user:9", { .outfits = { 4 } } },
		{ "Bandits", "Default", { .outfits = { 7 } } },
	};
	const auto merged = Merge(rows, { "Guards" });
	REQUIRE(merged.size() == 3);
	CHECK(merged[0] == Row{ .outfits = { 3, 50 }, .chosen = 3, .chosenLayer = 50 });
	CHECK_FALSE(OutfitRows::HoldsAny(merged[1]));
	CHECK(merged[2] == Row{ .outfits = { 51 }, .chosenLayer = 51 });
	CHECK(Merge(rows, {}).size() == 0);
	CHECK(Merge(rows, { "Thalmor" }).size() == 0);
}

TEST_CASE("The lowest group holding a kind in a row gives it", "[groups]")
{
	const std::vector<StoredRow> rows{
		{ "Everyone", "Default", { .outfits = { 1, 50 } } },
		{ "Everyone", "Rain", { .outfits = { 51 } } },
		{ "Guards", "Default", { .outfits = { 3 } } },
		{ "Guards", "Town", { .outfits = { 4 } } },
	};
	const auto merged = Merge(rows, { "Everyone", "Guards" });
	CHECK(merged[0] == Row{ .outfits = { 3, 50 }, .chosen = 3, .chosenLayer = 50 });  // the guards' armor under everyone's cloak
	CHECK(merged[1] == Row{ .outfits = { 4 }, .chosen = 4 });
	CHECK(merged[2] == Row{ .outfits = { 51 }, .chosenLayer = 51 });

	const auto turned = Merge(rows, { "Guards", "Everyone" });
	CHECK(turned[0] == Row{ .outfits = { 1, 50 }, .chosen = 1, .chosenLayer = 50 });
}

TEST_CASE("A row with random off gives one outfit of a kind, the first", "[groups]")
{
	const std::vector<StoredRow> rows{ { "Guards", "Default", { .outfits = { 50, 3, 4, 51 } } } };
	CHECK(Merge(rows, { "Guards" })[0] == Row{ .outfits = { 3, 50 }, .chosen = 3, .chosenLayer = 50 });
}

TEST_CASE("A merged row is random when a row that gave it a kind is", "[groups]")
{
	Row random{ .outfits = { 3, 4, 50 }, .random = true };
	OutfitRows::SetChance(random, 4, 150);
	OutfitRows::SetChance(random, 50, 70);
	Row fixed{ .outfits = { 5, 51 } };
	OutfitRows::SetChance(fixed, 51, 20);  // kept with random off, not read
	const std::vector<StoredRow> rows{
		{ "Everyone", "Default", fixed },
		{ "Guards", "Default", random },
		{ "Bandits", "Default", { .outfits = { 7 } } },
	};

	const auto guard = Merge(rows, { "Everyone", "Guards" })[0];
	CHECK(guard.outfits == std::vector<std::uint32_t>{ 3, 4, 50 });
	CHECK(guard.random);
	CHECK(OutfitRows::ChanceOf(guard, 4) == 150);
	CHECK(OutfitRows::ChanceOf(guard, 50) == 70);
	CHECK(guard.chosen == 0);
	CHECK(guard.chosenLayer == 0);

	// The bandits' one base, always worn, under everyone's one layer.
	const auto bandit = Merge(rows, { "Everyone", "Bandits" })[0];
	CHECK(bandit == Row{ .outfits = { 7, 51 }, .chosen = 7, .chosenLayer = 51 });

	// A base from a row with random off beside a random row's layers: one outfit at the default chance.
	const std::vector<StoredRow> mixed{
		{ "Everyone", "Default", { .outfits = { 50, 51 }, .random = true, .chances = { { 51, 30 } } } },
		{ "Guards", "Default", { .outfits = { 3, 4 }, .chances = { { 3, 10 } } } },
	};
	const auto both = Merge(mixed, { "Everyone", "Guards" })[0];
	CHECK(both.outfits == std::vector<std::uint32_t>{ 3, 50, 51 });
	CHECK(both.random);
	CHECK(OutfitRows::ChanceOf(both, 3) == OutfitRows::kDefaultChance);
	CHECK(OutfitRows::ChanceOf(both, 51) == 30);
}

TEST_CASE("Each outfit given leaves off the items it leaves off on the giving row", "[groups]")
{
	Row everyone{ .outfits = { 1, 50 } };
	OutfitRows::SetExcluded(everyone, 1, { 0x11 });
	OutfitRows::SetExcluded(everyone, 50, { 0x52, 0x51 });
	Row guards{ .outfits = { 3, 4 }, .random = true };
	OutfitRows::SetExcluded(guards, 4, { 0x41 });
	const std::vector<StoredRow> rows{
		{ "Everyone", "Default", everyone },
		{ "Guards", "Default", guards },
	};

	const auto guard = Merge(rows, { "Everyone", "Guards" })[0];
	CHECK(guard.outfits == std::vector<std::uint32_t>{ 3, 4, 50 });
	CHECK(OutfitRows::ExcludedOf(guard, 3).empty());
	CHECK(OutfitRows::ExcludedOf(guard, 4) == std::vector<std::uint32_t>{ 0x41 });
	CHECK(OutfitRows::ExcludedOf(guard, 50) == std::vector<std::uint32_t>{ 0x51, 0x52 });
	CHECK(OutfitRows::ExcludedOf(guard, 1).empty());  // the base everyone's row gave no one

	const auto commoner = Merge(rows, { "Everyone" })[0];
	CHECK(OutfitRows::ExcludedOf(commoner, 1) == std::vector<std::uint32_t>{ 0x11 });
}

TEST_CASE("A random merged row keeps the member's picks while they are on its list", "[groups]")
{
	const std::vector<StoredRow> rows{ { "Guards", "Default", { .outfits = { 3, 4, 50, 51 }, .random = true } } };
	Rows                         previous;
	previous[0].chosen = 4;
	previous[0].chosenLayer = 51;
	auto merged = Merge(rows, { "Guards" }, previous)[0];
	CHECK(merged.chosen == 4);
	CHECK(merged.chosenLayer == 51);

	previous[0].chosen = 9;       // no longer on the list
	previous[0].chosenLayer = 3;  // a base now
	merged = Merge(rows, { "Guards" }, previous)[0];
	CHECK(merged.chosen == 0);
	CHECK(merged.chosenLayer == 0);
}

TEST_CASE("An outfit gone from the library gives nothing", "[groups]")
{
	const std::vector<StoredRow> rows{
		{ "Everyone", "Default", { .outfits = { 1 } } },
		{ "Guards", "Default", { .outfits = { 99 } } },
		{ "Guards", "Town", { .outfits = { 99 } } },
	};
	const auto merged = Merge(rows, { "Everyone", "Guards" });
	CHECK(merged[0] == Row{ .outfits = { 1 }, .chosen = 1 });
	CHECK_FALSE(OutfitRows::HoldsAny(merged[1]));
}

TEST_CASE("The group found as a kind's giver is the one Merge took it from", "[groups]")
{
	const std::vector<StoredRow> rows{
		{ "Everyone", "Default", { .outfits = { 1, 50 } } },
		{ "Everyone", "Rain", { .outfits = { 51 } } },
		{ "Guards", "Default", { .outfits = { 3 } } },
		{ "Guards", "Town", { .outfits = { 99 } } },
		{ "Guards", "user:9", { .outfits = { 4 } } },
	};
	const std::vector<std::string> fitting{ "Everyone", "Guards" };
	CHECK(FindGiver(rows, fitting, 0, false) == "Guards");
	CHECK(FindGiver(rows, fitting, 0, true) == "Everyone");
	CHECK(FindGiver(rows, fitting, 2, true) == "Everyone");
	CHECK(FindGiver(rows, fitting, 2, false) == std::nullopt);
	CHECK(FindGiver(rows, fitting, 1, false) == std::nullopt);  // the guards' outfit left the library
	CHECK(FindGiver(rows, { "Guards", "Everyone" }, 0, false) == "Everyone");
	CHECK(FindGiver(rows, {}, 0, false) == std::nullopt);
}

TEST_CASE("Nothing on a group's row is a base like any outfit", "[groups][nothing]")
{
	constexpr auto kNothing = OutfitRows::kNothing;
	// As Library::IsKnown and Library::IsLayer: Nothing is no layer and never gone.
	const auto isLayer = [](std::uint32_t a_outfit) { return a_outfit != kNothing && IsLayer(a_outfit); };
	const auto known = [](std::uint32_t a_outfit) { return a_outfit == kNothing || InLibrary(a_outfit); };

	const std::vector<StoredRow> rows{
		{ "Everyone", "Default", { .outfits = { 1, 50 } } },
		{ "Guards", "Default", { .outfits = { kNothing } } },
	};
	const std::vector<std::string> fitting{ "Everyone", "Guards" };
	const auto                     merged = GroupMerge::Merge(rows, fitting, Rows{}, RowOf, isLayer, known);
	CHECK(merged[0] == Row{ .outfits = { kNothing, 50 }, .chosen = kNothing, .chosenLayer = 50 });  // nothing under everyone's cloak
	CHECK(GroupMerge::FindGiver(rows, fitting, 0, false, RowOf, isLayer, known) == "Guards");
}
