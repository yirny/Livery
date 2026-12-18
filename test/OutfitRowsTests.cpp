#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "OutfitRows.h"

namespace
{
	using OutfitRows::Row;
	using Situations::Situation;

	using Ids = std::vector<std::uint32_t>;

	// A pick that must not be drawn: the row keeps what it has.
	std::size_t NoPick(std::size_t)
	{
		FAIL("no pick expected");
		return 0;
	}

	// OutfitRows' `a_isLayer` for rows of bases only.
	bool NoLayer(std::uint32_t)
	{
		return false;
	}

	// Pick's `a_candidate` that takes every outfit.
	bool Any(std::uint32_t)
	{
		return true;
	}

	// In the layer tests, ids from 100 up are layers.
	bool IsLayer(std::uint32_t a_outfit)
	{
		return a_outfit >= 100;
	}

	// OutfitRows' `a_wearable`: every layer has an item loaded.
	bool Loaded(std::uint32_t)
	{
		return true;
	}

	// A draw that hands out `values` in turn, each checked below the count asked.
	struct Draws
	{
		std::vector<std::size_t> values;
		std::vector<std::size_t> asked;

		std::size_t operator()(std::size_t a_count)
		{
			REQUIRE(asked.size() < values.size());
			const auto value = values[asked.size()];
			asked.push_back(a_count);
			REQUIRE(value < a_count);
			return value;
		}
	};
}

TEST_CASE("Give with random off replaces the chosen outfit in its place", "[rows]")
{
	Row row;
	OutfitRows::Give(row, 1, {}, NoLayer);  // an empty list: added
	CHECK(row.outfits == Ids{ 1 });
	CHECK(row.chosen == 1);

	OutfitRows::Give(row, 2, {}, NoLayer);  // takes the chosen one's place, which leaves
	CHECK(row.outfits == Ids{ 2 });
	CHECK(row.chosen == 2);

	Row hidden{ .outfits = { 3, 1, 2 }, .chosen = 1 };  // others on the list from random
	OutfitRows::Give(hidden, 4, {}, NoLayer);
	CHECK(hidden.outfits == Ids{ 3, 4, 2 });
	CHECK(hidden.chosen == 4);

	OutfitRows::Give(hidden, 2, {}, NoLayer);  // on the list already: chosen where it is
	CHECK(hidden.outfits == Ids{ 3, 4, 2 });
	CHECK(hidden.chosen == 2);

	Row none{ .outfits = { 1, 2 } };  // nothing chosen: added at the front
	OutfitRows::Give(none, 3, {}, NoLayer);
	CHECK(none.outfits == Ids{ 3, 1, 2 });
	CHECK(none.chosen == 3);

	OutfitRows::Give(none, 0, {}, NoLayer);  // not an outfit
	CHECK(none.outfits == Ids{ 3, 1, 2 });
	CHECK(none.chosen == 3);
}

TEST_CASE("Give with random on adds to the list and leaves chosen", "[rows]")
{
	Row row{ .outfits = { 1 }, .random = true, .chosen = 1 };
	OutfitRows::Give(row, 2, {}, NoLayer);
	CHECK(row.outfits == Ids{ 2, 1 });
	CHECK(row.chosen == 1);
}

TEST_CASE("Place with random on puts the outfit at the drop place, moving it when on the list", "[rows]")
{
	Row row{ .outfits = { 1, 2, 3 }, .random = true };
	OutfitRows::Place(row, 1, 2, NoLayer);  // between 2 and 3
	CHECK(row.outfits == Ids{ 2, 1, 3 });
	OutfitRows::Place(row, 3, 0, NoLayer);
	CHECK(row.outfits == Ids{ 3, 2, 1 });
	OutfitRows::Place(row, 3, 3, NoLayer);  // after the last
	CHECK(row.outfits == Ids{ 2, 1, 3 });
	OutfitRows::Place(row, 4, 1, NoLayer);  // not on the list yet
	CHECK(row.outfits == Ids{ 2, 4, 1, 3 });
	OutfitRows::Place(row, 5, 9, NoLayer);  // past the end: last
	CHECK(row.outfits == Ids{ 2, 4, 1, 3, 5 });
	CHECK(row.chosen == 0);  // random on leaves chosen

	Row off{ .outfits = { 1, 2 } };  // random off with nothing chosen: the place counts
	OutfitRows::Place(off, 3, 1, NoLayer);
	CHECK(off.outfits == Ids{ 1, 3, 2 });
	CHECK(off.chosen == 3);
	OutfitRows::Place(off, 0, 0, NoLayer);  // not an outfit
	CHECK(off.outfits == Ids{ 1, 3, 2 });
}

TEST_CASE("SetRandom off keeps the last pick, or chooses the first with none", "[rows]")
{
	Row row{ .outfits = { 1, 2 }, .random = true, .chosen = 2 };  // the pick worn last
	OutfitRows::SetRandom(row, false, NoLayer);
	CHECK_FALSE(row.random);
	CHECK(row.chosen == 2);

	Row fresh{ .outfits = { 3, 4 }, .random = true };  // never worn
	OutfitRows::SetRandom(fresh, false, NoLayer);
	CHECK(fresh.chosen == 3);

	Row empty{ .random = true };
	OutfitRows::SetRandom(empty, false, NoLayer);
	CHECK(empty.chosen == 0);

	OutfitRows::SetRandom(row, true, NoLayer);
	CHECK(row.random);
	CHECK(row.chosen == 2);  // kept for the next off
}

TEST_CASE("Take removes the outfit and clears chosen only when it was that", "[rows]")
{
	Row row{ .outfits = { 2, 1 }, .chosen = 2 };
	OutfitRows::Take(row, 1);
	CHECK(row.outfits == Ids{ 2 });
	CHECK(row.chosen == 2);

	OutfitRows::Take(row, 2);
	CHECK(row.outfits.empty());
	CHECK(row.chosen == 0);

	Row hidden{ .outfits = { 2, 1 }, .chosen = 2 };
	OutfitRows::Take(hidden, 2);  // the outfit hidden behind it is not chosen in its place
	CHECK(hidden.outfits == Ids{ 1 });
	CHECK(hidden.chosen == 0);
}

TEST_CASE("WithoutGone leaves out the outfits the library lacks, KeepGone puts them back", "[rows]")
{
	const auto inLibrary = [](std::uint32_t a_outfit) { return a_outfit < 10; };  // 10 and up are gone

	const Row stored{ .outfits = { 10, 1, 11 }, .chosen = 10 };
	const Row shown = OutfitRows::WithoutGone(stored, inLibrary);
	CHECK(shown.outfits == Ids{ 1 });
	CHECK(shown.chosen == 0);
	CHECK(OutfitRows::WithoutGone(Row{ .outfits = { 1, 2 }, .chosen = 2 }, inLibrary) == Row{ .outfits = { 1, 2 }, .chosen = 2 });

	const Row kept = OutfitRows::KeepGone(shown, stored, inLibrary);  // saved as shown
	CHECK(kept.outfits == Ids{ 1, 10, 11 });
	CHECK(kept.chosen == 10);

	Row edited = shown;
	OutfitRows::Give(edited, 2, {}, NoLayer);  // an outfit dropped where the gone one was chosen
	const Row replaced = OutfitRows::KeepGone(edited, stored, inLibrary);
	CHECK(replaced.outfits == Ids{ 2, 1, 10, 11 });
	CHECK(replaced.chosen == 2);

	const Row random{ .outfits = { 10, 1 }, .random = true, .chosen = 1 };
	const Row randomShown = OutfitRows::WithoutGone(random, inLibrary);
	CHECK(randomShown.outfits == Ids{ 1 });
	CHECK(randomShown.chosen == 1);
	CHECK(OutfitRows::KeepGone(randomShown, random, inLibrary) == Row{ .outfits = { 1, 10 }, .random = true, .chosen = 1 });
}

TEST_CASE("Holds is chosen with random off and the list with random on", "[rows]")
{
	const Row off{ .outfits = { 2, 1 }, .chosen = 2 };
	CHECK(OutfitRows::Holds(off, 2));
	CHECK_FALSE(OutfitRows::Holds(off, 1));  // hidden
	CHECK_FALSE(OutfitRows::Holds(off, 0));
	CHECK(OutfitRows::HoldsAny(off));

	const Row none{ .outfits = { 1 } };
	CHECK_FALSE(OutfitRows::Holds(none, 1));
	CHECK_FALSE(OutfitRows::HoldsAny(none));

	const Row random{ .outfits = { 2, 1 }, .random = true };
	CHECK(OutfitRows::Holds(random, 1));
	CHECK(OutfitRows::Holds(random, 2));
	CHECK(OutfitRows::HoldsAny(random));
	CHECK_FALSE(OutfitRows::HoldsAny(Row{ .random = true, .chosen = 1 }));
}

TEST_CASE("Wears gives chosen, or a random row's kept pick, or a new pick", "[rows]")
{
	CHECK(OutfitRows::Wears(Row{ .outfits = { 2, 1 }, .chosen = 1 }, 2, NoPick, NoLayer) == 1);
	CHECK(OutfitRows::Wears(Row{ .outfits = { 1 } }, 1, NoPick, NoLayer) == 0);

	const Row random{ .outfits = { 3, 2, 1 }, .random = true };
	CHECK(OutfitRows::Wears(random, 2, NoPick, NoLayer) == 2);  // kept while on the list
	std::size_t asked = 0;
	const auto  pickLast = [&asked](std::size_t a_count) {
		asked = a_count;
		return a_count - 1;
	};
	CHECK(OutfitRows::Wears(random, 9, pickLast, NoLayer) == 1);  // gone from the list: picks again
	CHECK(asked == 3 * OutfitRows::kDefaultChance);
	CHECK(OutfitRows::Wears(random, 0, pickLast, NoLayer) == 1);
	CHECK(OutfitRows::Wears(Row{ .random = true }, 0, NoPick, NoLayer) == 0);
}

TEST_CASE("Each situation's row is at its id; a row not stored is empty", "[rows]")
{
	for (const auto situation : Situations::Order()) {
		CHECK(OutfitRows::RowOf(situation) == static_cast<std::size_t>(situation));
	}

	OutfitRows::Rows rows;
	const auto&      view = rows;
	CHECK(view[OutfitRows::RowOf(Situation::kCold)] == Row{});
	CHECK(rows.size() == 0);
	rows[OutfitRows::RowOf(Situation::kHome)].chosen = 1;
	CHECK(rows.size() == OutfitRows::RowOf(Situation::kHome) + 1);
	CHECK(view[OutfitRows::RowOf(Situation::kHome)].chosen == 1);
	CHECK(view[OutfitRows::RowOf(Situation::kCold)] == Row{});
}

TEST_CASE("Resolve takes the first situation whose row holds an outfit", "[rows]")
{
	OutfitRows::Rows rows{};
	rows[OutfitRows::RowOf(Situation::kDefault)] = { .outfits = { 1 }, .chosen = 1 };
	rows[OutfitRows::RowOf(Situation::kTown)] = { .outfits = { 2 }, .chosen = 2 };
	rows[OutfitRows::RowOf(Situation::kCold)] = { .outfits = { 3 } };  // nothing chosen

	Situations::Applicable now;
	CHECK(OutfitRows::Resolve(rows, now, NoLayer) == Situation::kDefault);
	now.Add(Situation::kCold);
	now.Add(Situation::kTown);
	CHECK(OutfitRows::Resolve(rows, now, NoLayer) == Situation::kTown);

	rows[OutfitRows::RowOf(Situation::kCold)].random = true;
	CHECK(OutfitRows::Resolve(rows, now, NoLayer) == Situation::kCold);

	Situations::Applicable home;
	home.Add(Situation::kHome);
	CHECK(OutfitRows::Resolve(rows, home, NoLayer) == Situation::kDefault);
}

TEST_CASE("SetExcluded keeps each outfit's items sorted and drops an empty one", "[rows][excluded]")
{
	Row row{ .outfits = { 5, 2 }, .chosen = 5 };
	OutfitRows::SetExcluded(row, 5, { 30, 10, 30 });
	OutfitRows::SetExcluded(row, 2, { 20 });
	CHECK(row.excluded == std::vector<OutfitRows::Exclusion>{ { .outfit = 2, .armor = { 20 } }, { .outfit = 5, .armor = { 10, 30 } } });
	CHECK(OutfitRows::ExcludedOf(row, 5) == Ids{ 10, 30 });
	CHECK(OutfitRows::ExcludedOf(row, 7).empty());

	OutfitRows::SetExcluded(row, 5, {});  // all its items worn again
	CHECK(OutfitRows::ExcludedOf(row, 5).empty());
	CHECK(row.excluded.size() == 1);

	Row same{ .outfits = { 5, 2 }, .chosen = 5 };
	CHECK(same != row);  // the items left off count in a row's equality
	OutfitRows::SetExcluded(same, 2, { 20 });
	CHECK(same == row);
}

TEST_CASE("Give sets the items the outfit leaves off; a replaced or taken outfit loses its own", "[rows][excluded]")
{
	Row row;
	OutfitRows::Give(row, 1, { 11 }, NoLayer);
	CHECK(OutfitRows::ExcludedOf(row, 1) == Ids{ 11 });

	OutfitRows::Give(row, 1, {}, NoLayer);  // given again with all its items
	CHECK(row.excluded.empty());

	OutfitRows::Give(row, 1, { 11 }, NoLayer);
	OutfitRows::Give(row, 2, { 22 }, NoLayer);  // random off: takes 1's place, which leaves with its items
	CHECK(row.outfits == Ids{ 2 });
	CHECK(OutfitRows::ExcludedOf(row, 1).empty());
	CHECK(OutfitRows::ExcludedOf(row, 2) == Ids{ 22 });

	Row random{ .outfits = { 1, 2 }, .random = true };
	OutfitRows::SetExcluded(random, 1, { 11 });
	OutfitRows::Place(random, 1, 2, NoLayer);  // reordered: keeps its items
	CHECK(OutfitRows::ExcludedOf(random, 1) == Ids{ 11 });
	OutfitRows::Take(random, 1);
	CHECK(random.excluded.empty());
}

TEST_CASE("WithoutGone hides a gone outfit's items and KeepGone brings them back", "[rows][excluded]")
{
	const auto inLibrary = [](std::uint32_t a_outfit) { return a_outfit != 9; };
	Row        stored{ .outfits = { 1, 9 }, .random = true };
	OutfitRows::SetExcluded(stored, 1, { 11 });
	OutfitRows::SetExcluded(stored, 9, { 99 });

	auto shown = OutfitRows::WithoutGone(stored, inLibrary);
	CHECK(shown.outfits == Ids{ 1 });
	CHECK(shown.excluded.size() == 1);

	OutfitRows::SetExcluded(shown, 1, { 12 });  // the edit
	const auto kept = OutfitRows::KeepGone(shown, stored, inLibrary);
	CHECK(kept.outfits == Ids{ 1, 9 });
	CHECK(OutfitRows::ExcludedOf(kept, 1) == Ids{ 12 });
	CHECK(OutfitRows::ExcludedOf(kept, 9) == Ids{ 99 });
}

TEST_CASE("SetDesignation keeps one item per piece, sorted, without its tempering", "[rows][designations]")
{
	using StorageRules::Identity;
	Row row{ .outfits = { 5, 2 }, .chosen = 5 };
	OutfitRows::SetDesignation(row, 5, 30, Identity{ .item = 30, .enchantment = 7, .health = 1.4f });
	OutfitRows::SetDesignation(row, 5, 10, Identity{ .item = 10, .name = "Dawn" });
	OutfitRows::SetDesignation(row, 2, 20, Identity{ .item = 20, .enchantment = 8 });
	REQUIRE(row.designations.size() == 3);
	CHECK(row.designations[0].outfit == 2);
	CHECK(row.designations[1].item.item == 10);
	CHECK(row.designations[2].item.item == 30);
	const auto kept = OutfitRows::DesignationOf(row, 5, 30);
	REQUIRE(kept);
	CHECK(kept->enchantment == 7);
	CHECK(kept->health == Catch::Approx(1.0f));
	CHECK_FALSE(OutfitRows::DesignationOf(row, 2, 30));

	OutfitRows::SetDesignation(row, 5, 30, Identity{ .item = 30, .enchantment = 9 });  // another item for the piece
	CHECK(row.designations.size() == 3);
	CHECK(OutfitRows::DesignationOf(row, 5, 30)->enchantment == 9);
	OutfitRows::SetDesignation(row, 5, 30, std::nullopt);  // the outfit's own again
	CHECK(row.designations.size() == 2);
}

TEST_CASE("A row's designations go with its outfit: a replaced or taken one loses them, a move carries them", "[rows][designations]")
{
	using StorageRules::Identity;
	Row row;
	OutfitRows::Give(row, 1, {}, NoLayer);
	OutfitRows::SetDesignation(row, 1, 11, Identity{ .item = 11, .enchantment = 7 });
	OutfitRows::Give(row, 1, {}, NoLayer);  // given again: keeps them
	CHECK(OutfitRows::DesignationOf(row, 1, 11));
	OutfitRows::Give(row, 2, {}, NoLayer);  // random off: takes 1's place, which leaves with them
	CHECK(row.designations.empty());

	Row random{ .outfits = { 1, 2 }, .random = true };
	OutfitRows::SetDesignation(random, 1, 11, Identity{ .item = 11, .enchantment = 7 });
	const auto carried = OutfitRows::DesignationsOf(random, 1);
	OutfitRows::Take(random, 1);
	CHECK(random.designations.empty());
	Row target{ .outfits = { 1 }, .chosen = 1 };
	OutfitRows::SetDesignations(target, 1, carried);
	CHECK(OutfitRows::DesignationOf(target, 1, 11));
}

TEST_CASE("WithoutGone hides a gone outfit's designations and KeepGone brings them back", "[rows][designations]")
{
	using StorageRules::Identity;
	const auto inLibrary = [](std::uint32_t a_outfit) { return a_outfit != 9; };
	Row        stored{ .outfits = { 1, 9 }, .random = true };
	OutfitRows::SetDesignation(stored, 1, 11, Identity{ .item = 11, .enchantment = 7 });
	OutfitRows::SetDesignation(stored, 9, 99, Identity{ .item = 99, .enchantment = 8 });

	const auto shown = OutfitRows::WithoutGone(stored, inLibrary);
	CHECK(shown.designations.size() == 1);
	const auto kept = OutfitRows::KeepGone(shown, stored, inLibrary);
	CHECK(OutfitRows::DesignationOf(kept, 9, 99));
	CHECK(OutfitRows::DesignationOf(kept, 1, 11));
}

TEST_CASE("ForgetArmor drops the outfit's items left off and designated for armor it no longer holds", "[rows][excluded][designations]")
{
	using StorageRules::Identity;
	Row row{ .outfits = { 1, 2 }, .random = true };
	OutfitRows::SetExcluded(row, 1, { 11, 12 });
	OutfitRows::SetExcluded(row, 2, { 11 });
	OutfitRows::SetDesignation(row, 1, 11, Identity{ .item = 11, .enchantment = 7 });
	OutfitRows::SetDesignation(row, 1, 13, Identity{ .item = 13, .enchantment = 8 });
	OutfitRows::SetDesignation(row, 2, 11, Identity{ .item = 11, .enchantment = 9 });

	CHECK(OutfitRows::ForgetArmor(row, 1, Ids{ 11 }));
	CHECK(OutfitRows::ExcludedOf(row, 1) == Ids{ 12 });
	CHECK(OutfitRows::ExcludedOf(row, 2) == Ids{ 11 });  // another outfit keeps its own
	CHECK_FALSE(OutfitRows::DesignationOf(row, 1, 11));
	CHECK(OutfitRows::DesignationOf(row, 1, 13));
	CHECK(OutfitRows::DesignationOf(row, 2, 11));

	CHECK(OutfitRows::ForgetArmor(row, 1, Ids{ 12, 13 }));  // its last item left off: the entry goes
	CHECK(OutfitRows::ExcludedOf(row, 1).empty());
	CHECK(row.excluded.size() == 1);
	CHECK_FALSE(OutfitRows::DesignationOf(row, 1, 13));
	CHECK_FALSE(OutfitRows::ForgetArmor(row, 1, Ids{ 11 }));  // nothing left to forget
}

TEST_CASE("KeepHeldArmor keeps only the items left off and designated for armor each outfit still holds", "[rows][excluded][designations]")
{
	using StorageRules::Identity;
	Row row{ .outfits = { 1, 2, 3 }, .random = true };
	OutfitRows::SetExcluded(row, 1, { 11, 12 });
	OutfitRows::SetExcluded(row, 2, { 21 });
	OutfitRows::SetExcluded(row, 3, { 31 });
	OutfitRows::SetDesignation(row, 1, 11, Identity{ .item = 11, .enchantment = 7 });
	OutfitRows::SetDesignation(row, 1, 13, Identity{ .item = 13, .enchantment = 8 });
	OutfitRows::SetDesignation(row, 3, 31, Identity{ .item = 31, .enchantment = 9 });
	// Outfit 1 holds 11 and 13, outfit 2 none of its own any more; outfit 3 is not known, so it keeps all.
	const auto holds = [](std::uint32_t a_outfit, std::uint32_t a_armor) {
		switch (a_outfit) {
		case 1:
			return a_armor == 11 || a_armor == 13;
		case 2:
			return false;
		default:
			return true;
		}
	};

	CHECK(OutfitRows::KeepHeldArmor(row, holds) == 2);  // 12 and 21 left off
	CHECK(OutfitRows::ExcludedOf(row, 1) == Ids{ 11 });
	CHECK(OutfitRows::ExcludedOf(row, 2).empty());
	CHECK(row.excluded.size() == 2);  // outfit 2's entry went with its last armor
	CHECK(OutfitRows::ExcludedOf(row, 3) == Ids{ 31 });
	CHECK(OutfitRows::DesignationOf(row, 1, 11));
	CHECK(OutfitRows::DesignationOf(row, 1, 13));
	CHECK(OutfitRows::DesignationOf(row, 3, 31));

	const auto onlyEleven = [](std::uint32_t, std::uint32_t a_armor) { return a_armor == 11; };
	CHECK(OutfitRows::KeepHeldArmor(row, onlyEleven) == 3);  // 31 left off, 13 and 31 designated
	CHECK(OutfitRows::ExcludedOf(row, 1) == Ids{ 11 });
	CHECK(row.excluded.size() == 1);
	CHECK(OutfitRows::DesignationOf(row, 1, 11));
	CHECK_FALSE(OutfitRows::DesignationOf(row, 1, 13));
	CHECK_FALSE(OutfitRows::DesignationOf(row, 3, 31));
	CHECK(OutfitRows::KeepHeldArmor(row, onlyEleven) == 0);  // nothing left to drop
}

TEST_CASE("WornPieces leaves out the items left off, or none when that leaves nothing", "[rows][excluded]")
{
	const Ids  pieces{ 10, 20, 30 };
	const auto self = [](std::uint32_t a_armor) { return a_armor; };
	CHECK(OutfitRows::WornPieces(pieces, Ids{ 20 }, self) == Ids{ 10, 30 });
	CHECK(OutfitRows::WornPieces(pieces, Ids{ 40 }, self) == pieces);  // an item no longer in the outfit
	CHECK(OutfitRows::WornPieces(pieces, Ids{ 10, 20, 30 }, self) == pieces);
	CHECK(OutfitRows::WornPieces(pieces, Ids{}, self) == pieces);
}

TEST_CASE("SetChance keeps each outfit's chance sorted, drops the default and caps the value", "[rows][chance]")
{
	Row row{ .outfits = { 5, 2, 7 }, .random = true };
	CHECK(OutfitRows::ChanceOf(row, 5) == OutfitRows::kDefaultChance);
	OutfitRows::SetChance(row, 5, 50);
	OutfitRows::SetChance(row, 2, 0);
	OutfitRows::SetChance(row, 7, 255);  // past the top
	CHECK(row.chances == std::vector<OutfitRows::Chance>{ { .outfit = 2, .value = 0 }, { .outfit = 5, .value = 50 }, { .outfit = 7, .value = OutfitRows::kMaxChance } });
	CHECK(OutfitRows::ChanceOf(row, 2) == 0);

	OutfitRows::SetChance(row, 5, OutfitRows::kDefaultChance);  // back to the default: not stored
	CHECK(row.chances.size() == 2);
	CHECK(OutfitRows::ChanceOf(row, 5) == OutfitRows::kDefaultChance);

	Row same{ .outfits = { 5, 2, 7 }, .random = true };
	CHECK(same != row);  // the chances count in a row's equality
	OutfitRows::SetChance(same, 7, OutfitRows::kMaxChance);
	OutfitRows::SetChance(same, 2, 0);
	CHECK(same == row);
}

TEST_CASE("Pick draws in proportion to the chances, never one at 0", "[rows][chance]")
{
	Row row{ .outfits = { 1, 2, 3 }, .random = true };
	OutfitRows::SetChance(row, 1, 200);
	OutfitRows::SetChance(row, 3, 0);
	std::size_t total = 0;
	std::size_t drawn = 0;
	const auto  draw = [&](std::size_t a_total) {
		total = a_total;
		return drawn;
	};
	drawn = 0;
	CHECK(OutfitRows::Pick(row, draw, Any) == 1);
	CHECK(total == 300);
	drawn = 199;
	CHECK(OutfitRows::Pick(row, draw, Any) == 1);
	drawn = 200;
	CHECK(OutfitRows::Pick(row, draw, Any) == 2);
	drawn = 299;
	CHECK(OutfitRows::Pick(row, draw, Any) == 2);

	drawn = 0;
	CHECK(OutfitRows::Pick(row, draw, [](std::uint32_t a_outfit) { return a_outfit != 1; }) == 2);  // 3 is at 0: 2 is all that is left
	CHECK(total == 100);
	OutfitRows::SetChance(row, 2, 0);
	CHECK(OutfitRows::Pick(row, NoPick, [](std::uint32_t a_outfit) { return a_outfit != 1; }) == 0);  // nothing left to draw from
	CHECK(OutfitRows::Pick(Row{ .random = true }, NoPick, Any) == 0);
}

TEST_CASE("ChanceTotal sums the chances Pick draws from", "[rows][chance]")
{
	Row row{ .outfits = { 1, 2, 3 }, .random = true };
	OutfitRows::SetChance(row, 1, 200);
	OutfitRows::SetChance(row, 3, 0);
	CHECK(OutfitRows::ChanceTotal(row, Any) == 300);
	CHECK(OutfitRows::ChanceTotal(Row{ .random = true }, Any) == 0);
	CHECK(OutfitRows::ChanceTotal(row, [](std::uint32_t a_outfit) { return a_outfit != 1; }) == 100);  // the others' kind only
}

TEST_CASE("LayerDrawChance is the chance DrawLayer draws a layer at all", "[rows][chance][layer]")
{
	Row row{ .outfits = { 1, 2 }, .random = true };
	OutfitRows::SetChance(row, 1, 70);
	OutfitRows::SetChance(row, 2, 0);
	CHECK(OutfitRows::LayerDrawChance(row, Any) == Catch::Approx(0.7));  // alone at 70 (2 at 0 never)
	OutfitRows::SetChance(row, 2, 50);
	CHECK(OutfitRows::LayerDrawChance(row, Any) == Catch::Approx(0.85));  // 1 - 0.3 * 0.5
	OutfitRows::SetChance(row, 2, 150);
	CHECK(OutfitRows::LayerDrawChance(row, Any) == Catch::Approx(1.0));  // one at 100 or above: always
	CHECK(OutfitRows::LayerDrawChance(row, [](std::uint32_t a_outfit) { return a_outfit == 1; }) == Catch::Approx(0.7));
	CHECK(OutfitRows::LayerDrawChance(Row{ .random = true }, Any) == 0.0);
}

TEST_CASE("A random row whose outfits are all at 0 is passed over but still held", "[rows][chance]")
{
	Row zero{ .outfits = { 3, 4 }, .random = true };
	OutfitRows::SetChance(zero, 3, 0);
	CHECK(OutfitRows::PicksBase(zero, NoLayer));
	OutfitRows::SetChance(zero, 4, 0);
	CHECK_FALSE(OutfitRows::PicksBase(zero, NoLayer));
	CHECK(OutfitRows::HoldsAny(zero));                        // the window still shows its list, and Evaluate reads it
	CHECK(OutfitRows::Wears(zero, 3, NoPick, NoLayer) == 3);  // a pick worn stays on
	CHECK(OutfitRows::Wears(zero, 0, NoPick, NoLayer) == 0);

	CHECK(OutfitRows::PicksBase(Row{ .outfits = { 3 }, .chosen = 3 }, NoLayer));  // random off: chances do not count
	OutfitRows::SetRandom(zero, false, NoLayer);
	CHECK(OutfitRows::PicksBase(zero, NoLayer));

	OutfitRows::Rows rows{};
	rows[OutfitRows::RowOf(Situation::kDefault)] = { .outfits = { 1 }, .chosen = 1 };
	rows[OutfitRows::RowOf(Situation::kTown)] = { .outfits = { 2 }, .chosen = 2 };
	rows[OutfitRows::RowOf(Situation::kCold)] = { .outfits = { 3 }, .random = true };
	OutfitRows::SetChance(rows[OutfitRows::RowOf(Situation::kCold)], 3, 0);
	Situations::Applicable now;
	now.Add(Situation::kCold);
	now.Add(Situation::kTown);
	CHECK(OutfitRows::Resolve(rows, now, NoLayer) == Situation::kTown);
}

TEST_CASE("An outfit keeps its chance on the list and loses it as it leaves", "[rows][chance]")
{
	Row random{ .outfits = { 1, 2 }, .random = true };
	OutfitRows::SetChance(random, 1, 150);
	OutfitRows::Place(random, 1, 2, NoLayer);  // reordered
	CHECK(OutfitRows::ChanceOf(random, 1) == 150);
	OutfitRows::SetRandom(random, false, NoLayer);  // hidden, kept for random on again
	OutfitRows::SetRandom(random, true, NoLayer);
	CHECK(OutfitRows::ChanceOf(random, 1) == 150);
	OutfitRows::Take(random, 1);
	CHECK(random.chances.empty());

	Row off{ .outfits = { 1 }, .chosen = 1 };
	OutfitRows::SetChance(off, 1, 40);
	OutfitRows::Give(off, 2, {}, NoLayer);  // random off: takes 1's place, which leaves with its chance
	CHECK(off.chances.empty());
	CHECK(OutfitRows::ChanceOf(off, 2) == OutfitRows::kDefaultChance);
}

TEST_CASE("WithoutGone hides a gone outfit's chance and KeepGone brings it back", "[rows][chance]")
{
	const auto inLibrary = [](std::uint32_t a_outfit) { return a_outfit != 9; };
	Row        stored{ .outfits = { 1, 9 }, .random = true };
	OutfitRows::SetChance(stored, 1, 20);
	OutfitRows::SetChance(stored, 9, 180);

	auto shown = OutfitRows::WithoutGone(stored, inLibrary);
	CHECK(shown.chances == std::vector<OutfitRows::Chance>{ { .outfit = 1, .value = 20 } });

	OutfitRows::SetChance(shown, 1, 60);  // the edit
	const auto kept = OutfitRows::KeepGone(shown, stored, inLibrary);
	CHECK(OutfitRows::ChanceOf(kept, 1) == 60);
	CHECK(OutfitRows::ChanceOf(kept, 9) == 180);
}

TEST_CASE("ChosenOf reads the base and the layer by what each outfit is now", "[rows][layer]")
{
	CHECK(OutfitRows::ChosenOf(Row{ .outfits = { 1, 101 }, .chosen = 1, .chosenLayer = 101 }, false, IsLayer) == 1);
	CHECK(OutfitRows::ChosenOf(Row{ .outfits = { 1, 101 }, .chosen = 1, .chosenLayer = 101 }, true, IsLayer) == 101);

	const Row turned{ .outfits = { 101 }, .chosen = 101 };  // given as a base, a layer since
	CHECK(OutfitRows::ChosenOf(turned, false, IsLayer) == 0);
	CHECK(OutfitRows::ChosenOf(turned, true, IsLayer) == 101);

	const Row twoLayers{ .outfits = { 101, 102 }, .chosen = 101, .chosenLayer = 102 };  // one is worn
	CHECK(OutfitRows::ChosenOf(twoLayers, true, IsLayer) == 102);
	CHECK(OutfitRows::ChosenOf(twoLayers, false, IsLayer) == 0);
}

TEST_CASE("Give with random off replaces only the outfit of its own kind", "[rows][layer]")
{
	Row row;
	OutfitRows::Give(row, 1, {}, IsLayer);
	OutfitRows::Give(row, 101, {}, IsLayer);  // a layer beside the base
	CHECK(row.outfits == Ids{ 101, 1 });
	CHECK(row.chosen == 1);
	CHECK(row.chosenLayer == 101);

	OutfitRows::Give(row, 102, { 7 }, IsLayer);  // takes the layer's place, which leaves
	CHECK(row.outfits == Ids{ 102, 1 });
	CHECK(row.chosenLayer == 102);
	OutfitRows::Give(row, 2, {}, IsLayer);  // takes the base's place
	CHECK(row.outfits == Ids{ 102, 2 });
	CHECK(row.chosen == 2);
	CHECK(row.chosenLayer == 102);
	CHECK(OutfitRows::ExcludedOf(row, 102) == Ids{ 7 });

	Row turned{ .outfits = { 101, 1 }, .chosen = 101 };  // 101 turned into a layer since
	OutfitRows::Give(turned, 2, {}, IsLayer);            // no base chosen: added, the layer stays
	CHECK(turned.outfits == Ids{ 2, 101, 1 });
	CHECK(turned.chosen == 2);
	CHECK(turned.chosenLayer == 101);

	Row twice{ .outfits = { 101, 102 }, .chosen = 101, .chosenLayer = 102 };
	OutfitRows::Place(twice, 101, 0, IsLayer);  // on the list: the layer worn, never chosen twice
	CHECK(twice.chosenLayer == 101);
	CHECK(twice.chosen == 0);
}

TEST_CASE("SetRandom off keeps or chooses one outfit of each kind", "[rows][layer]")
{
	Row fresh{ .outfits = { 101, 1, 2, 102 }, .random = true };
	OutfitRows::SetRandom(fresh, false, IsLayer);
	CHECK(fresh.chosen == 1);
	CHECK(fresh.chosenLayer == 101);

	Row worn{ .outfits = { 101, 1, 102 }, .random = true, .chosen = 1, .chosenLayer = 102 };
	OutfitRows::SetRandom(worn, false, IsLayer);
	CHECK(worn.chosen == 1);
	CHECK(worn.chosenLayer == 102);

	Row bases{ .outfits = { 1, 2 }, .random = true };
	OutfitRows::SetRandom(bases, false, IsLayer);
	CHECK(bases.chosenLayer == 0);
}

TEST_CASE("Take, WithoutGone and KeepGone treat the chosen layer as chosen", "[rows][layer]")
{
	Row row{ .outfits = { 1, 101 }, .chosen = 1, .chosenLayer = 101 };
	CHECK(OutfitRows::Holds(row, 101));
	CHECK(OutfitRows::HoldsAny(Row{ .outfits = { 101 }, .chosenLayer = 101 }));
	OutfitRows::Take(row, 101);
	CHECK(row.chosenLayer == 0);
	CHECK(row.chosen == 1);

	const auto inLibrary = [](std::uint32_t a_outfit) { return a_outfit != 109; };
	const Row  stored{ .outfits = { 1, 109 }, .chosen = 1, .chosenLayer = 109 };
	const Row  shown = OutfitRows::WithoutGone(stored, inLibrary);
	CHECK(shown.chosenLayer == 0);
	CHECK(OutfitRows::KeepGone(shown, stored, inLibrary) == stored);
}

TEST_CASE("Resolve and ResolveLayer take the base and the layer from rows apart", "[rows][layer]")
{
	OutfitRows::Rows rows{};
	rows[OutfitRows::RowOf(Situation::kDefault)] = { .outfits = { 1 }, .chosen = 1 };
	rows[OutfitRows::RowOf(Situation::kTown)] = { .outfits = { 101 }, .chosenLayer = 101 };  // a layer alone
	rows[OutfitRows::RowOf(Situation::kCold)] = { .outfits = { 2 }, .chosen = 2 };

	Situations::Applicable now;  // Cold outranks Town
	now.Add(Situation::kCold);
	now.Add(Situation::kTown);
	CHECK(OutfitRows::Resolve(rows, now, IsLayer) == Situation::kCold);
	CHECK(OutfitRows::ResolveLayer(rows, now, IsLayer, Loaded) == Situation::kTown);

	Situations::Applicable town;
	town.Add(Situation::kTown);
	CHECK(OutfitRows::Resolve(rows, town, IsLayer) == Situation::kDefault);  // Town has no base
	CHECK(OutfitRows::ResolveLayer(rows, town, IsLayer, Loaded) == Situation::kTown);

	const Situations::Applicable none;
	CHECK_FALSE(OutfitRows::ResolveLayer(rows, none, IsLayer, Loaded).has_value());
	rows[OutfitRows::RowOf(Situation::kDefault)] = { .outfits = { 1, 103 }, .chosen = 1, .chosenLayer = 103 };
	CHECK(OutfitRows::ResolveLayer(rows, none, IsLayer, Loaded) == Situation::kDefault);

	const auto notTown = [](std::uint32_t a_outfit) { return a_outfit != 101; };  // nothing of 101 loaded
	CHECK(OutfitRows::ResolveLayer(rows, town, IsLayer, notTown) == Situation::kDefault);

	rows[OutfitRows::RowOf(Situation::kCold)] = { .outfits = { 2, 104 }, .random = true };
	OutfitRows::SetChance(rows[OutfitRows::RowOf(Situation::kCold)], 104, 0);
	CHECK(OutfitRows::Resolve(rows, now, IsLayer) == Situation::kCold);
	// Cold's layers all at 0: it gives the layer, a draw of none, which ends the walk.
	CHECK(OutfitRows::ResolveLayer(rows, now, IsLayer, Loaded) == Situation::kCold);
	CHECK(OutfitRows::WearsLayer(rows[OutfitRows::RowOf(Situation::kCold)], std::nullopt, NoPick, IsLayer, Loaded) == 0);
}

TEST_CASE("PicksBase and PicksLayer tell a random row's kinds apart", "[rows][layer]")
{
	Row layers{ .outfits = { 101, 102 }, .random = true };
	CHECK_FALSE(OutfitRows::PicksBase(layers, IsLayer));
	CHECK(OutfitRows::PicksLayer(layers, IsLayer, Loaded));
	OutfitRows::SetChance(layers, 101, 0);
	OutfitRows::SetChance(layers, 102, 0);
	CHECK(OutfitRows::PicksLayer(layers, IsLayer, Loaded));  // at 0 too: the row draws none

	Row mixed{ .outfits = { 1, 101 }, .random = true };
	OutfitRows::SetChance(mixed, 1, 0);
	CHECK_FALSE(OutfitRows::PicksBase(mixed, IsLayer));
	CHECK(OutfitRows::PicksLayer(mixed, IsLayer, Loaded));
	CHECK_FALSE(OutfitRows::PicksLayer(mixed, IsLayer, [](std::uint32_t) { return false; }));
}

// The name stays ASCII: ctest passes it on the Windows command line, which loses other text.
TEST_CASE("DrawLayer may draw no layer, at the product of (1 - c/100), and else picks by the chances", "[rows][layer]")
{
	Row one{ .outfits = { 1, 101 }, .random = true };  // the base is no candidate
	OutfitRows::SetChance(one, 101, 70);
	Draws worn{ .values = { 69, 0 } };
	CHECK(OutfitRows::DrawLayer(one, worn, IsLayer) == 101);
	CHECK(worn.asked == std::vector<std::size_t>{ 100, 70 });
	Draws none{ .values = { 70 } };
	CHECK(OutfitRows::DrawLayer(one, none, IsLayer) == 0);

	Row two{ .outfits = { 101, 102 }, .random = true };
	OutfitRows::SetChance(two, 101, 50);
	OutfitRows::SetChance(two, 102, 50);
	Draws second{ .values = { 60, 40, 60 } };  // the first trial fails, the second wins: then the ratio
	CHECK(OutfitRows::DrawLayer(two, second, IsLayer) == 102);
	CHECK(second.asked == std::vector<std::size_t>{ 100, 100, 100 });
	Draws neither{ .values = { 50, 99 } };
	CHECK(OutfitRows::DrawLayer(two, neither, IsLayer) == 0);

	Row sure{ .outfits = { 101, 102 }, .random = true };  // at 100 a layer is always worn: no trial
	OutfitRows::SetChance(sure, 102, 30);
	Draws ratio{ .values = { 110 } };
	CHECK(OutfitRows::DrawLayer(sure, ratio, IsLayer) == 102);
	CHECK(ratio.asked == std::vector<std::size_t>{ 130 });

	Row zero{ .outfits = { 101 }, .random = true };
	OutfitRows::SetChance(zero, 101, 0);
	CHECK(OutfitRows::DrawLayer(zero, NoPick, IsLayer) == 0);
}

TEST_CASE("WearsLayer keeps a draw of none or a kept layer while the row stays the layer row", "[rows][layer]")
{
	Row row{ .outfits = { 1, 101, 102 }, .random = true };
	CHECK(OutfitRows::WearsLayer(row, 0u, NoPick, IsLayer, Loaded) == 0);      // none kept
	CHECK(OutfitRows::WearsLayer(row, 102u, NoPick, IsLayer, Loaded) == 102);  // kept
	Draws again{ .values = { 50 } };                                           // 101 and 102 at 100: no trial
	CHECK(OutfitRows::WearsLayer(row, std::nullopt, again, IsLayer, Loaded) == 101);
	CHECK(again.asked == std::vector<std::size_t>{ 200 });
	const auto only101 = [](std::uint32_t a_outfit) { return a_outfit == 101; };
	Draws      unloaded{ .values = { 0 } };  // 102 has nothing loaded: drawn anew without it
	CHECK(OutfitRows::WearsLayer(row, 102u, unloaded, IsLayer, only101) == 101);
	Draws base{ .values = { 0 } };
	CHECK(OutfitRows::WearsLayer(row, 1u, base, IsLayer, only101) == 101);  // a base is no kept layer

	const Row off{ .outfits = { 1, 101 }, .chosen = 1, .chosenLayer = 101 };
	CHECK(OutfitRows::WearsLayer(off, std::nullopt, NoPick, IsLayer, Loaded) == 101);
	CHECK(OutfitRows::WearsLayer(off, std::nullopt, NoPick, IsLayer, [](std::uint32_t) { return false; }) == 0);
}

TEST_CASE("WearsLayer keeps a layer set to 0 while another is above 0, and wears none with all at 0", "[rows][layer][chance]")
{
	Row row{ .outfits = { 1, 101, 102 }, .random = true };
	OutfitRows::SetChance(row, 102, 0);
	CHECK(OutfitRows::WearsLayer(row, 102u, NoPick, IsLayer, Loaded) == 102);  // 101 is above 0
	OutfitRows::SetChance(row, 101, 0);
	CHECK(OutfitRows::WearsLayer(row, 102u, NoPick, IsLayer, Loaded) == 0);
	const auto only102 = [](std::uint32_t a_outfit) { return a_outfit == 102; };
	OutfitRows::SetChance(row, 101, OutfitRows::kDefaultChance);
	CHECK(OutfitRows::WearsLayer(row, 102u, NoPick, IsLayer, only102) == 0);  // 101 above 0 but nothing of it loaded

	const Row off{ .outfits = { 101 }, .chosenLayer = 101, .chances = { { .outfit = 101, .value = 0 } } };
	CHECK(OutfitRows::WearsLayer(off, std::nullopt, NoPick, IsLayer, Loaded) == 101);  // random off: chances do not count
}

TEST_CASE("Wears picks the base among the bases only", "[rows][layer]")
{
	const Row row{ .outfits = { 101, 1 }, .random = true };
	Draws     draws{ .values = { 99 } };
	CHECK(OutfitRows::Wears(row, 101, draws, IsLayer) == 1);  // a layer is no kept base
	CHECK(draws.asked == std::vector<std::size_t>{ 100 });
	CHECK(OutfitRows::Wears(Row{ .outfits = { 101 }, .chosen = 101 }, 0, NoPick, IsLayer) == 0);
}

TEST_CASE("Uncovered leaves out the base pieces sharing a body slot with a layer piece", "[rows][layer]")
{
	const auto slots = [](std::uint32_t a_mask) { return a_mask; };  // each piece is its slot mask
	const Ids  base{ 0b0001, 0b0110, 0b1000 };
	CHECK(OutfitRows::Uncovered(base, Ids{ 0b0100 }, slots) == Ids{ 0b0001, 0b1000 });
	CHECK(OutfitRows::Uncovered(base, Ids{}, slots) == base);
	CHECK(OutfitRows::Uncovered(base, Ids{ 0b1111 }, slots).empty());
}

TEST_CASE("LayerOver lets the layer win unless the base keeps its items", "[rows][layer]")
{
	const auto              slots = [](std::uint32_t a_mask) { return a_mask; };  // each piece is its slot mask
	constexpr std::uint32_t body = 0b0100;
	const Ids               base{ 0b0001, 0b1000 };    // a helmet, boots
	const Ids               layer{ 0b0001, 0b10000 };  // a hood, a cloak

	const auto over = OutfitRows::LayerOver(base, layer, false, body, slots);
	CHECK(over.base == Ids{ 0b1000 });
	CHECK(over.layer == layer);

	const auto kept = OutfitRows::LayerOver(base, layer, true, body, slots);
	CHECK(kept.base == base);
	CHECK(kept.layer == Ids{ 0b10000 });

	const auto alone = OutfitRows::LayerOver(Ids{}, layer, true, body, slots);
	CHECK(alone.layer == layer);
}

TEST_CASE("LayerOver keeps the body armor beneath a layer that has none", "[rows][layer]")
{
	const auto              slots = [](std::uint32_t a_mask) { return a_mask; };
	constexpr std::uint32_t body = 0b0100;
	const Ids               base{ 0b0110, 0b0001 };  // a cuirass taking the forearms, a helmet

	const auto gloves = OutfitRows::LayerOver(base, Ids{ 0b0010, 0b0001 }, false, body, slots);
	CHECK(gloves.base == Ids{ 0b0110 });   // the hood takes the helmet's place
	CHECK(gloves.layer == Ids{ 0b0001 });  // the gloves stay off

	const auto robe = OutfitRows::LayerOver(base, Ids{ 0b0100, 0b0010 }, false, body, slots);
	CHECK(robe.base == Ids{ 0b0001 });  // a layer with body armor wins
	CHECK(robe.layer == Ids{ 0b0100, 0b0010 });
}

TEST_CASE("Nothing is a base that WithoutGone and KeepGone keep and every rule wears", "[rows][nothing]")
{
	constexpr auto kNothing = OutfitRows::kNothing;
	// As Library::IsKnown and Library::IsLayer: 1 to 9 in the library, 100 up layers, Nothing a base.
	const auto known = [](std::uint32_t a_outfit) { return a_outfit == kNothing || a_outfit < 10; };
	const auto isLayer = [](std::uint32_t a_outfit) { return a_outfit != kNothing && a_outfit >= 100; };

	const Row stored{ .outfits = { kNothing, 10 }, .random = true, .chosen = kNothing };
	const Row shown = OutfitRows::WithoutGone(stored, known);
	CHECK(shown.outfits == Ids{ kNothing });
	CHECK(shown.chosen == kNothing);
	CHECK(OutfitRows::KeepGone(shown, stored, known) == Row{ .outfits = { kNothing, 10 }, .random = true, .chosen = kNothing });

	// Given in the place of the base worn, under the layer, which stays.
	Row off{ .outfits = { 1, 101 }, .chosen = 1, .chosenLayer = 101 };
	OutfitRows::Give(off, kNothing, {}, isLayer);
	CHECK(off == Row{ .outfits = { kNothing, 101 }, .chosen = kNothing, .chosenLayer = 101 });
	CHECK(OutfitRows::ChosenOf(off, false, isLayer) == kNothing);
	CHECK(OutfitRows::ChosenOf(off, true, isLayer) == 101);

	// A situation row with Nothing alone has a base: it is worn, and Wears gives Nothing.
	OutfitRows::Rows rows{};
	rows[OutfitRows::RowOf(Situation::kDefault)] = { .outfits = { 1 }, .chosen = 1 };
	rows[OutfitRows::RowOf(Situation::kTown)] = { .outfits = { kNothing }, .chosen = kNothing };
	Situations::Applicable now;
	now.Add(Situation::kTown);
	CHECK(OutfitRows::Resolve(rows, now, isLayer) == Situation::kTown);
	CHECK(OutfitRows::Wears(rows[OutfitRows::RowOf(Situation::kTown)], 0, NoPick, isLayer) == kNothing);

	// Picked by its chance among the bases of a random row.
	Row random{ .outfits = { 1, kNothing }, .random = true };
	OutfitRows::SetChance(random, 1, 0);
	CHECK(OutfitRows::Wears(random, 0, [](std::size_t) -> std::size_t { return 0; }, isLayer) == kNothing);
}

TEST_CASE("A row's pieces are held and worn while it has no base, under its layer", "[rows][pieces]")
{
	const Row pieces{ .pieces = { 0x800, 0x801 } };
	CHECK(OutfitRows::HoldsAny(pieces));
	CHECK(OutfitRows::PicksBase(pieces, IsLayer));
	CHECK(OutfitRows::Wears(pieces, 0, NoPick, IsLayer) == 0);  // no outfit: the pieces

	// Random on with layers alone: the pieces are the base, a layer goes over them.
	const Row random{ .outfits = { 101 }, .random = true, .pieces = { 0x800 } };
	CHECK(OutfitRows::PicksBase(random, IsLayer));
	CHECK(OutfitRows::PicksLayer(random, IsLayer, Loaded));
	CHECK(OutfitRows::Wears(random, 0, NoPick, IsLayer) == 0);

	// A row with pieces is worn ahead of the Default (the rule; Assignments gives only the
	// Default any).
	OutfitRows::Rows rows{};
	rows[OutfitRows::RowOf(Situation::kDefault)] = { .outfits = { 1 }, .chosen = 1 };
	rows[OutfitRows::RowOf(Situation::kTown)] = pieces;
	Situations::Applicable now;
	now.Add(Situation::kTown);
	CHECK(OutfitRows::Resolve(rows, now, IsLayer) == Situation::kTown);
}

TEST_CASE("GivePieces takes every base off the row and keeps its layers and random", "[rows][pieces]")
{
	Row off{ .outfits = { 1, 2, 101 }, .chosen = 1, .chosenLayer = 101 };
	OutfitRows::SetExcluded(off, 1, { 7 });
	OutfitRows::SetChance(off, 2, 50);
	OutfitRows::GivePieces(off, { 0x800 }, IsLayer);
	CHECK(off == Row{ .outfits = { 101 }, .chosenLayer = 101, .pieces = { 0x800 } });

	Row random{ .outfits = { 1, 101 }, .random = true, .chosen = 1, .pieces = { 0x900 } };
	OutfitRows::GivePieces(random, { 0x800, 0x801 }, IsLayer);
	CHECK(random == Row{ .outfits = { 101 }, .random = true, .pieces = { 0x800, 0x801 } });

	// Nothing is a base: the pieces take its place.
	const auto isLayer = [](std::uint32_t a_outfit) { return a_outfit != OutfitRows::kNothing && a_outfit >= 100; };
	Row        nothing{ .outfits = { OutfitRows::kNothing }, .chosen = OutfitRows::kNothing };
	OutfitRows::GivePieces(nothing, { 0x800 }, isLayer);
	CHECK(nothing == Row{ .pieces = { 0x800 } });
}

TEST_CASE("A base given to a row drops its pieces; a layer goes over them", "[rows][pieces]")
{
	Row layer{ .pieces = { 0x800 } };
	OutfitRows::Give(layer, 101, {}, IsLayer);
	CHECK(layer == Row{ .outfits = { 101 }, .chosenLayer = 101, .pieces = { 0x800 } });

	Row off{ .pieces = { 0x800 } };
	OutfitRows::Give(off, 1, {}, IsLayer);
	CHECK(off == Row{ .outfits = { 1 }, .chosen = 1 });

	Row random{ .random = true, .pieces = { 0x800 } };
	OutfitRows::Place(random, 1, 0, IsLayer);
	CHECK(random == Row{ .outfits = { 1 }, .random = true });
}

TEST_CASE("SetRandom off keeps the pieces worn, unless a base is kept on", "[rows][pieces]")
{
	// No pick recorded: no base is chosen over the pieces (a row from before GivePieces took the bases off).
	Row fresh{ .outfits = { 1, 101 }, .random = true, .pieces = { 0x800 } };
	OutfitRows::SetRandom(fresh, false, IsLayer);
	CHECK(fresh.chosen == 0);
	CHECK(fresh.chosenLayer == 101);
	CHECK(fresh.pieces == Ids{ 0x800 });

	// The last pick stays on and drops the pieces.
	Row picked{ .outfits = { 1 }, .random = true, .chosen = 1, .pieces = { 0x800 } };
	OutfitRows::SetRandom(picked, false, IsLayer);
	CHECK(picked == Row{ .outfits = { 1 }, .chosen = 1 });
}

TEST_CASE("WithoutGone and KeepGone keep a row's pieces", "[rows][pieces]")
{
	const auto known = [](std::uint32_t a_outfit) { return a_outfit < 10 || a_outfit >= 100; };
	const Row  stored{ .outfits = { 101, 10 }, .random = true, .pieces = { 0x800 } };
	const Row  shown = OutfitRows::WithoutGone(stored, known);
	CHECK(shown.pieces == Ids{ 0x800 });
	CHECK(OutfitRows::KeepGone(shown, stored, known) == stored);
}

namespace
{
	// In the adjustment tests each piece is its slot mask, and its armor FormID too.
	std::uint32_t Self(std::uint32_t a_piece)
	{
		return a_piece;
	}
}

TEST_CASE("IsFor matches the base row and outfit and the layer row and layer", "[rows][adjustment]")
{
	const OutfitRows::Adjustment adjustment{ .row = Situation::kTown, .outfit = 1, .layerRow = Situation::kDefault, .layer = 101 };
	CHECK(OutfitRows::IsFor(adjustment, Situation::kTown, 1, Situation::kDefault, 101));
	CHECK_FALSE(OutfitRows::IsFor(adjustment, Situation::kDefault, 1, Situation::kDefault, 101));
	CHECK_FALSE(OutfitRows::IsFor(adjustment, Situation::kTown, 2, Situation::kDefault, 101));
	CHECK_FALSE(OutfitRows::IsFor(adjustment, Situation::kTown, 1, Situation::kTown, 101));
	CHECK_FALSE(OutfitRows::IsFor(adjustment, Situation::kTown, 1, std::nullopt, 0));
	CHECK_FALSE(OutfitRows::IsFor(adjustment, Situation::kTown, 1, Situation::kDefault, 0));  // a draw of none

	const OutfitRows::Adjustment noLayer{ .outfit = 1 };
	CHECK(OutfitRows::IsFor(noLayer, Situation::kDefault, 1, std::nullopt, 0));
	CHECK_FALSE(OutfitRows::IsFor(noLayer, Situation::kDefault, 1, Situation::kDefault, 0));
}

TEST_CASE("SetTicks adds the ticked items not due and leaves off the due ones unticked", "[rows][adjustment]")
{
	OutfitRows::Adjustment adjustment{ .added = { 0x40 }, .leftOff = { 0x80 } };
	OutfitRows::SetTicks(adjustment, Ids{ 0x1, 0x2, 0x4 }, Ids{ 0x20, 0x2, 0x10 }, Self);
	CHECK(adjustment.added == Ids{ 0x20, 0x10 });  // in the order ticked
	CHECK(adjustment.leftOff == Ids{ 0x1, 0x4 });

	OutfitRows::SetTicks(adjustment, Ids{ 0x1, 0x2 }, Ids{ 0x2, 0x1 }, Self);  // as the rows put them on
	CHECK(adjustment.added.empty());
	CHECK(adjustment.leftOff.empty());

	OutfitRows::SetTicks(adjustment, Ids{ 0x1 }, Ids{}, Self);
	CHECK(adjustment.leftOff == Ids{ 0x1 });
}

TEST_CASE("Adjusted puts the added items first and leaves off what they cover or the adjustment names", "[rows][adjustment]")
{
	const Ids due{ 0b0001, 0b0110, 0b1000 };  // a helmet, a cuirass taking the forearms, boots
	CHECK(OutfitRows::Adjusted(due, Ids{}, Ids{}, Self, Self) == due);
	CHECK(OutfitRows::Adjusted(due, Ids{}, Ids{ 0b1000 }, Self, Self) == Ids{ 0b0001, 0b0110 });
	// Gloves push the cuirass off; a hood, the helmet.
	CHECK(OutfitRows::Adjusted(due, Ids{ 0b0010 }, Ids{}, Self, Self) == Ids{ 0b0010, 0b0001, 0b1000 });
	CHECK(OutfitRows::Adjusted(due, Ids{ 0b10000, 0b100001 }, Ids{ 0b1000 }, Self, Self) == Ids{ 0b10000, 0b100001, 0b0110 });
	// Over Nothing.
	CHECK(OutfitRows::Adjusted(Ids{}, Ids{ 0b0001 }, Ids{}, Self, Self) == Ids{ 0b0001 });
}

TEST_CASE("ExcludedByTicks writes nothing while no item of the outfit is ticked", "[rows][adjustment]")
{
	const Ids outfit{ 0b0001, 0b0010 };
	CHECK_FALSE(OutfitRows::ExcludedByTicks(outfit, Ids{ 0b0010 }, Ids{}, Self, Self).has_value());
	CHECK_FALSE(OutfitRows::ExcludedByTicks(outfit, Ids{}, Ids{ 0b0100 }, Self, Self).has_value());  // another item only
	CHECK_FALSE(OutfitRows::ExcludedByTicks(outfit, Ids{}, Ids{ 0b0011 }, Self, Self).has_value());  // one covering both
}

TEST_CASE("ExcludedByTicks leaves off the unticked items nothing covers, as ticked now", "[rows][adjustment]")
{
	const Ids outfit{ 0b0001, 0b0010, 0b0100 };
	CHECK(OutfitRows::ExcludedByTicks(outfit, Ids{}, Ids{ 0b0001, 0b0010, 0b0100 }, Self, Self) == Ids{});
	CHECK(OutfitRows::ExcludedByTicks(outfit, Ids{}, Ids{ 0b0010 }, Self, Self) == Ids{ 0b0001, 0b0100 });
	CHECK(OutfitRows::ExcludedByTicks(outfit, Ids{ 0b0001 }, Ids{ 0b0001, 0b0010 }, Self, Self) == Ids{ 0b0100 });  // ticked again: worn
	// An item no longer in the outfit, or not loaded, is not kept.
	CHECK(OutfitRows::ExcludedByTicks(outfit, Ids{ 0b1000 }, Ids{ 0b0001, 0b0010, 0b0100 }, Self, Self) == Ids{});
}

TEST_CASE("ExcludedByTicks keeps an item another ticked piece covers as it was", "[rows][adjustment]")
{
	const Ids outfit{ 0b0001, 0b0010, 0b0100 };  // a helmet, gloves, a cuirass
	// A hat over the helmet: the helmet stays worn on the row, or left off when it was.
	CHECK(OutfitRows::ExcludedByTicks(outfit, Ids{}, Ids{ 0b10001, 0b0010, 0b0100 }, Self, Self) == Ids{});
	CHECK(OutfitRows::ExcludedByTicks(outfit, Ids{ 0b0001 }, Ids{ 0b10001, 0b0010, 0b0100 }, Self, Self) == Ids{ 0b0001 });
	// Another item of the outfit covers nothing of it: the unticked one is left off.
	CHECK(OutfitRows::ExcludedByTicks(Ids{ 0b0001, 0b0011 }, Ids{}, Ids{ 0b0011 }, Self, Self) == Ids{ 0b0001 });
}

TEST_CASE("ExcludedByTicks reads a base and the layer over it alike", "[rows][adjustment]")
{
	const Ids base{ 0b0001, 0b0100, 0b10000 };  // a helmet, a cuirass, a cloak
	const Ids layer{ 0b100001, 0b110000 };      // a hood, a cloak
	const Ids ticked{ 0b100001, 0b0100 };       // the layer's hood, the base's cuirass
	// The hood covers the helmet, which the base keeps as it was; the layer's cloak unticked
	// covers nothing now, so the base's cloak beneath it is left off too.
	CHECK(OutfitRows::ExcludedByTicks(base, Ids{}, ticked, Self, Self) == Ids{ 0b10000 });
	CHECK(OutfitRows::ExcludedByTicks(layer, Ids{}, ticked, Self, Self) == Ids{ 0b110000 });
}
