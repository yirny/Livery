#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "StorageRules.h"

namespace
{
	using StorageRules::Identity;

	constexpr std::uint32_t kCuirass = 0x00013ED9;
	constexpr std::uint32_t kBoots = 0x00013ED7;
	constexpr std::uint32_t kEnchantment = 0xFF000D62;
}

TEST_CASE("StorageRules: an item is the same one by its armor, enchantment, tempering and name", "[storage-rules]")
{
	const Identity item{ .item = kCuirass, .enchantment = kEnchantment, .health = 1.2f, .name = "Dawn" };
	CHECK(StorageRules::SameItem(item, item));
	CHECK_FALSE(StorageRules::SameItem(item, { .item = kBoots, .enchantment = kEnchantment, .health = 1.2f, .name = "Dawn" }));
	CHECK_FALSE(StorageRules::SameItem(item, { .item = kCuirass, .health = 1.2f, .name = "Dawn" }));
	CHECK_FALSE(StorageRules::SameItem(item, { .item = kCuirass, .enchantment = kEnchantment, .health = 1.3f, .name = "Dawn" }));
	CHECK_FALSE(StorageRules::SameItem(item, { .item = kCuirass, .enchantment = kEnchantment, .health = 1.2f }));
}

TEST_CASE("StorageRules: tempering read twice is the same within the tolerance", "[storage-rules]")
{
	CHECK(StorageRules::SameHealth(1.2f, 1.1f + 0.1f));
	CHECK(StorageRules::SameHealth(1.0f, 1.0004f));
	CHECK_FALSE(StorageRules::SameHealth(1.1f, 1.2f));
}

TEST_CASE("StorageRules: a plain item has no enchantment, tempering or name of its own", "[storage-rules]")
{
	CHECK(StorageRules::IsPlain({ .item = kCuirass }));
	CHECK_FALSE(StorageRules::IsPlain({ .item = kCuirass, .enchantment = kEnchantment }));
	CHECK_FALSE(StorageRules::IsPlain({ .item = kCuirass, .health = 1.1f }));
	CHECK_FALSE(StorageRules::IsPlain({ .item = kCuirass, .name = "Dawn" }));
}

TEST_CASE("StorageRules: the designated item is known by its armor, enchantment and name, tempered or not", "[storage-rules]")
{
	const Identity designated{ .item = kCuirass, .enchantment = kEnchantment, .name = "Dawn" };
	CHECK(StorageRules::Designates(designated, { .item = kCuirass, .enchantment = kEnchantment, .health = 1.3f, .name = "Dawn" }));
	CHECK_FALSE(StorageRules::Designates(designated, { .item = kCuirass, .enchantment = kEnchantment }));
	CHECK_FALSE(StorageRules::Designates(designated, { .item = kCuirass, .enchantment = kEnchantment + 1, .name = "Dawn" }));
	CHECK_FALSE(StorageRules::Designates(designated, { .item = kBoots, .enchantment = kEnchantment, .name = "Dawn" }));
}

TEST_CASE("StorageRules: a piece wears its designated item, then the most tempered, never another enchanted one", "[storage-rules]")
{
	const Identity designated{ .item = kCuirass, .enchantment = kEnchantment };
	const auto     ranked = StorageRules::RankFor({ .item = kCuirass, .enchantment = kEnchantment, .health = 1.0f }, &designated);
	const auto     tempered = StorageRules::RankFor({ .item = kCuirass, .health = 1.5f }, &designated);
	const auto     plain = StorageRules::RankFor({ .item = kCuirass }, &designated);
	REQUIRE(ranked);
	REQUIRE(tempered);
	REQUIRE(plain);
	CHECK(StorageRules::Outranks(*ranked, *tempered));
	CHECK(StorageRules::Outranks(*tempered, *plain));
	CHECK_FALSE(StorageRules::Outranks(*plain, *plain));
	CHECK_FALSE(StorageRules::RankFor({ .item = kCuirass, .enchantment = kEnchantment + 1, .health = 2.0f }, &designated));
	CHECK_FALSE(StorageRules::RankFor({ .item = kCuirass, .enchantment = kEnchantment }, nullptr));
	CHECK(StorageRules::RankFor({ .item = kCuirass, .name = "Renamed" }, nullptr));
}

TEST_CASE("StorageRules: equal tempering is no reason to change items", "[storage-rules]")
{
	CHECK_FALSE(StorageRules::Outranks({ false, 1.2f }, { false, 1.1f + 0.1f }));
	CHECK(StorageRules::Outranks({ false, 1.3f }, { false, 1.2f }));
	CHECK(StorageRules::Outranks({ true, 1.0f }, { false, 2.0f }));
}

TEST_CASE("StorageRules: the storage lends an item only when it outranks theirs, a plain one only to the player", "[storage-rules]")
{
	using StorageRules::Rank;
	CHECK(StorageRules::ShouldLend(Rank{ true, 1.0f }, std::nullopt, false));
	CHECK(StorageRules::ShouldLend(Rank{ true, 1.0f }, Rank{ false, 1.5f }, false));
	CHECK_FALSE(StorageRules::ShouldLend(Rank{ true, 1.0f }, Rank{ true, 1.0f }, true));
	CHECK(StorageRules::ShouldLend(Rank{ false, 1.2f }, Rank{ false, 1.0f }, false));
	CHECK_FALSE(StorageRules::ShouldLend(Rank{ false, 1.2f }, Rank{ false, 1.2f }, false));
	CHECK_FALSE(StorageRules::ShouldLend(Rank{ false, 1.0f }, std::nullopt, false));
	CHECK(StorageRules::ShouldLend(Rank{ false, 1.0f }, std::nullopt, true));
	CHECK_FALSE(StorageRules::ShouldLend(Rank{ false, 1.0f }, Rank{ false, 1.0f }, true));
}

TEST_CASE("StorageRules: the item a dressing is told to put on comes before any other, its tempering too", "[storage-rules]")
{
	using StorageRules::PieceRule;
	const Identity  designated{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity  fine{ .item = kCuirass, .health = 1.1f };
	const PieceRule rule{ .armor = kCuirass, .designated = designated, .exact = fine };
	const auto      exact = StorageRules::RankFor(fine, rule);
	const auto      superior = StorageRules::RankFor({ .item = kCuirass, .health = 1.2f }, rule);
	const auto      ranked = StorageRules::RankFor({ .item = kCuirass, .enchantment = kEnchantment }, rule);
	REQUIRE(exact);
	REQUIRE(superior);
	REQUIRE(ranked);
	CHECK(exact->exact);
	CHECK(StorageRules::Outranks(*exact, *ranked));
	CHECK(StorageRules::Outranks(*ranked, *superior));
	CHECK_FALSE(StorageRules::Outranks(*superior, *exact));

	// An enchanted item the piece never wears goes on when it is the one named.
	const Identity other{ .item = kCuirass, .enchantment = kEnchantment + 1 };
	CHECK_FALSE(StorageRules::RankFor(other, PieceRule{ .armor = kCuirass, .designated = designated }));
	CHECK(StorageRules::RankFor(other, PieceRule{ .armor = kCuirass, .designated = designated, .exact = other }));
}

TEST_CASE("StorageRules: the storage lends the item a dressing is told to put on to anyone, unless they carry it", "[storage-rules]")
{
	using StorageRules::Rank;
	CHECK(StorageRules::ShouldLend(Rank{ .exact = true }, std::nullopt, false));
	CHECK(StorageRules::ShouldLend(Rank{ .exact = true }, Rank{ true, 1.5f }, false));
	CHECK_FALSE(StorageRules::ShouldLend(Rank{ .exact = true }, Rank{ .exact = true }, true));
}

TEST_CASE("StorageRules: a plain item is lent to the player alone", "[storage-rules]")
{
	CHECK(StorageRules::MayLend({ .item = kCuirass }, true));
	CHECK_FALSE(StorageRules::MayLend({ .item = kCuirass }, false));
	CHECK(StorageRules::MayLend({ .item = kCuirass, .health = 1.2f }, false));
	CHECK(StorageRules::MayLend({ .item = kCuirass, .enchantment = kEnchantment }, false));
	CHECK(StorageRules::MayLend({ .item = kCuirass, .name = "Renamed" }, false));
}

TEST_CASE("StorageRules: an enchanted item the outfit does not designate is the user's change, an unenchanted one perhaps a substitute", "[storage-rules]")
{
	using StorageRules::ItemChange;
	const Identity designated{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity tempered{ .item = kCuirass, .enchantment = kEnchantment, .health = 1.3f };
	const Identity renamed{ .item = kCuirass, .enchantment = kEnchantment, .name = "Dawn" };
	const Identity other{ .item = kCuirass, .enchantment = kEnchantment + 1 };
	const Identity plain{ .item = kCuirass };
	const Identity temperedPlain{ .item = kCuirass, .health = 1.3f };
	CHECK(StorageRules::ChangeOf(tempered, &designated) == ItemChange::kNone);
	CHECK(StorageRules::ChangeOf(other, &designated) == ItemChange::kPlayerChosen);
	CHECK(StorageRules::ChangeOf(renamed, &designated) == ItemChange::kPlayerChosen);
	CHECK(StorageRules::ChangeOf(plain, &designated) == ItemChange::kUnenchanted);
	CHECK(StorageRules::ChangeOf(plain, nullptr) == ItemChange::kNone);
	CHECK(StorageRules::ChangeOf(temperedPlain, nullptr) == ItemChange::kNone);
	CHECK(StorageRules::ChangeOf(other, nullptr) == ItemChange::kPlayerChosen);
}

TEST_CASE("StorageRules: the first designations take each worn enchanted item, none where two fit one piece", "[storage-rules]")
{
	using StorageRules::Designation;
	constexpr std::uint32_t        kOutfit = 7;
	constexpr std::uint32_t        kOther = 8;
	const std::vector<Designation> worn{
		{ kOutfit, { .item = kCuirass, .enchantment = kEnchantment, .health = 1.2f } },
		{ kOutfit, { .item = kCuirass, .enchantment = kEnchantment, .health = 1.4f } },  // the same item, tempered otherwise
		{ kOutfit, { .item = kBoots, .enchantment = kEnchantment } },
		{ kOutfit, { .item = kBoots, .enchantment = kEnchantment + 1 } },  // two items fit the boots
		{ kOther, { .item = kBoots, .enchantment = kEnchantment } },
		{ kOther, { .item = kCuirass, .health = 1.5f } },  // no player enchantment
	};
	const std::vector<Designation> existing{ { kOther, { .item = kBoots, .enchantment = kEnchantment + 2 } } };
	const auto                     added = StorageRules::FirstDesignations(worn, existing);
	REQUIRE(added.size() == 1);
	CHECK(added[0].outfit == kOutfit);
	CHECK(added[0].item.item == kCuirass);
}

TEST_CASE("StorageRules: a save stores what is not worn and keeps what is worn on loan, a replaceable plain one replaced", "[storage-rules]")
{
	using StorageRules::SaveMove;
	const Identity plain{ .item = kCuirass };
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity tempered{ .item = kCuirass, .health = 1.2f };

	CHECK(StorageRules::OnSave(plain, false, false, false, false) == SaveMove::kStore);
	CHECK(StorageRules::OnSave(plain, false, true, false, false) == SaveMove::kStore);
	CHECK(StorageRules::OnSave(enchanted, true, false, false, false) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(tempered, true, false, false, false) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(plain, true, false, false, false) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(plain, true, true, false, false) == SaveMove::kReplace);
	CHECK(StorageRules::OnSave(enchanted, true, true, false, false) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(tempered, true, true, false, false) == SaveMove::kKeepOnLoan);
}

TEST_CASE("StorageRules: a save counts what goes into the storage, not what stays on loan", "[storage-rules]")
{
	using StorageRules::SaveMove;
	const Identity plain{ .item = kCuirass };
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };

	// No dressing: what is stored or replaced now.
	CHECK(StorageRules::GoesIntoStorage(enchanted, SaveMove::kStore, false, false));
	CHECK(StorageRules::GoesIntoStorage(plain, SaveMove::kReplace, false, true));
	CHECK_FALSE(StorageRules::GoesIntoStorage(enchanted, SaveMove::kKeepOnLoan, false, false));
	CHECK_FALSE(StorageRules::GoesIntoStorage(plain, SaveMove::kNone, false, false));
	// A dressing puts the unworn items on: the player's stay on loan, an NPC's plain one is replaced.
	CHECK_FALSE(StorageRules::GoesIntoStorage(plain, SaveMove::kStore, true, false));
	CHECK_FALSE(StorageRules::GoesIntoStorage(enchanted, SaveMove::kStore, true, true));
	CHECK(StorageRules::GoesIntoStorage(plain, SaveMove::kStore, true, true));
	// A plain item an NPC wears becomes Livery's piece as the outfit goes on, and is replaced too.
	CHECK(StorageRules::GoesIntoStorage(plain, SaveMove::kKeepOnLoan, true, true));
	CHECK_FALSE(StorageRules::GoesIntoStorage(enchanted, SaveMove::kKeepOnLoan, true, true));
	CHECK_FALSE(StorageRules::GoesIntoStorage(plain, SaveMove::kKeepOnLoan, true, false));
	CHECK_FALSE(StorageRules::GoesIntoStorage(plain, SaveMove::kNone, true, true));
	CHECK(StorageRules::GoesIntoStorage(plain, SaveMove::kReplace, true, true));
}

TEST_CASE("StorageRules: a save leaves an item on loan as it is", "[storage-rules]")
{
	using StorageRules::SaveMove;
	const Identity plain{ .item = kCuirass };
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };

	CHECK(StorageRules::OnSave(enchanted, true, false, true, false) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(enchanted, false, false, true, false) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(plain, true, true, true, false) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(plain, true, true, true, true) == SaveMove::kNone);
}

TEST_CASE("StorageRules: a save refuses a plain item while the Wardrobe manages one of its armor", "[storage-rules]")
{
	using StorageRules::SaveMove;
	const Identity plain{ .item = kCuirass };
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity tempered{ .item = kCuirass, .health = 1.2f };
	const Identity named{ .item = kCuirass, .name = "Renamed" };

	CHECK(StorageRules::OnSave(plain, false, false, false, true) == SaveMove::kRefused);
	CHECK(StorageRules::OnSave(plain, true, false, false, true) == SaveMove::kRefused);
	CHECK(StorageRules::OnSave(plain, true, true, false, true) == SaveMove::kRefused);
	CHECK(StorageRules::OnSave(enchanted, false, false, false, true) == SaveMove::kStore);
	CHECK(StorageRules::OnSave(tempered, true, false, false, true) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(named, false, false, false, true) == SaveMove::kStore);
	CHECK_FALSE(StorageRules::Moves(SaveMove::kRefused));
	CHECK_FALSE(StorageRules::Moves(SaveMove::kNone));
	CHECK(StorageRules::Moves(SaveMove::kKeepOnLoan));
	// What the limit refuses stays with its owner: the window counts nothing for it.
	CHECK_FALSE(StorageRules::GoesIntoStorage(plain, SaveMove::kRefused, false, false));
	CHECK_FALSE(StorageRules::GoesIntoStorage(plain, SaveMove::kRefused, true, true));
}

TEST_CASE("StorageRules: each item of an NPC's own answers one loan of it", "[storage-rules]")
{
	using StorageRules::Owned;
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity tempered{ .item = kCuirass, .health = 1.2f };
	const Identity boots{ .item = kBoots };

	// One of theirs on loan, one lent from the storage, one of theirs stored.
	const std::vector<Identity> loans{ enchanted, boots };
	const std::vector<Owned>    owned{ { tempered, false }, { enchanted, true } };
	const auto                  paired = StorageRules::PairOwned(loans, owned);
	CHECK(paired.loans == std::vector<bool>{ true, false });
	CHECK(paired.owned == std::vector<bool>{ false, true });

	// Two loans alike and one entry: the entry answers the first alone.
	const std::vector<Identity> twice{ enchanted, enchanted };
	const std::vector<Owned>    once{ { enchanted, true } };
	const auto                  one = StorageRules::PairOwned(twice, once);
	CHECK(one.loans == std::vector<bool>{ true, false });
	CHECK(one.owned == std::vector<bool>{ true });

	// An item tempered since is no longer the one recorded.
	const std::vector<Identity> changed{ { .item = kCuirass, .enchantment = kEnchantment, .health = 1.1f } };
	CHECK(StorageRules::PairOwned(changed, once).loans == std::vector<bool>{ false });
}

TEST_CASE("StorageRules: the loans mark as many items as they count, the worn ones first", "[storage-rules]")
{
	using StorageRules::Held;
	const Identity plain{ .item = kCuirass };
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };

	// One loan of a plain cuirass: the worn one stands for it, not the two carried alike.
	const std::vector<Held>     held{ { plain, false, 2 }, { plain, true, 1 } };
	const std::vector<Identity> one{ plain };
	CHECK(StorageRules::LentCounts(held, one) == std::vector<std::size_t>{ 0, 1 });

	// Two loans: the worn one, then one of those carried.
	const std::vector<Identity> two{ plain, plain };
	CHECK(StorageRules::LentCounts(held, two) == std::vector<std::size_t>{ 1, 1 });

	// No loan with their values marks nothing; a row with no items takes none.
	const std::vector<Identity> other{ enchanted };
	CHECK(StorageRules::LentCounts(held, other) == std::vector<std::size_t>{ 0, 0 });
	const std::vector<Held> none{ { plain, true, 0 }, { plain, false, 1 } };
	CHECK(StorageRules::LentCounts(none, one) == std::vector<std::size_t>{ 0, 1 });
}

TEST_CASE("StorageRules: Recently Saved puts the outfit saved first, once, and keeps the newest three", "[storage-rules]")
{
	using Saves = std::vector<StorageRules::RecentSave>;
	const auto outfit = [](std::uint32_t a_id) { return StorageRules::RecentSave{ .outfit = a_id }; };
	CHECK(StorageRules::NoteRecent({}, outfit(7)) == Saves{ outfit(7) });
	CHECK(StorageRules::NoteRecent({ outfit(3), outfit(2), outfit(1) }, outfit(4)) == Saves{ outfit(4), outfit(3), outfit(2) });
	CHECK(StorageRules::NoteRecent({ outfit(3), outfit(2), outfit(1) }, outfit(1)) == Saves{ outfit(1), outfit(3), outfit(2) });
	CHECK(StorageRules::NoteRecent({ outfit(3), outfit(2) }, outfit(3)) == Saves{ outfit(3), outfit(2) });
}

TEST_CASE("StorageRules: Recently Saved takes a collection's stored items as one save among the outfits", "[storage-rules]")
{
	using Saves = std::vector<StorageRules::RecentSave>;
	const auto                     outfit = [](std::uint32_t a_id) { return StorageRules::RecentSave{ .outfit = a_id }; };
	const StorageRules::Identity   cuirass{ .item = 0x10, .health = 1.2f };
	const StorageRules::Identity   boots{ .item = 0x20 };
	const StorageRules::RecentSave both{ .items = { cuirass, boots } };
	const StorageRules::RecentSave one{ .items = { boots } };

	// However many items it stored, it is one save, first.
	CHECK(StorageRules::NoteRecent({ outfit(2), outfit(1) }, both) == Saves{ both, outfit(2), outfit(1) });
	// It counts toward the three as an outfit does, and an outfit saved after it goes before it.
	CHECK(StorageRules::NoteRecent({ both, outfit(2), outfit(1) }, outfit(3)) == Saves{ outfit(3), both, outfit(2) });
	// Another storing is a save of its own; the same items stored again are listed once.
	CHECK(StorageRules::NoteRecent({ both, outfit(2) }, one) == Saves{ one, both, outfit(2) });
	CHECK(StorageRules::NoteRecent({ outfit(2), both }, both) == Saves{ both, outfit(2) });
}

TEST_CASE("StorageRules: a kind leaves the tempering out, and the plain kind has no enchantment or name", "[storage-rules]")
{
	const Identity tempered{ .item = kCuirass, .enchantment = kEnchantment, .health = 1.3f, .name = "Dawn" };
	CHECK(StorageRules::KindOf(tempered) == Identity{ .item = kCuirass, .enchantment = kEnchantment, .name = "Dawn" });
	CHECK(StorageRules::IsPlainKind(StorageRules::KindOf({ .item = kCuirass, .health = 1.3f })));
	CHECK_FALSE(StorageRules::IsPlainKind({ .item = kCuirass, .name = "Dawn" }));
	CHECK_FALSE(StorageRules::IsPlainKind({ .item = kCuirass, .enchantment = kEnchantment }));
}

TEST_CASE("StorageRules: the window's pick is the one a dressing puts on", "[storage-rules]")
{
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity named{ .item = kCuirass, .name = "Dawn" };
	const Identity tempered{ .item = kCuirass, .health = 1.3f };
	const Identity plain{ .item = kCuirass };

	// The designated kind first, whatever the tempering of the others.
	const std::vector<Identity> items{ plain, tempered, enchanted };
	CHECK(StorageRules::PickedFor(items, enchanted) == 2u);
	// None designated: the most tempered with no player enchantment; another enchantment never.
	CHECK(StorageRules::PickedFor(items, std::nullopt) == 1u);
	const std::vector<Identity> enchantedOnly{ enchanted };
	CHECK(StorageRules::PickedFor(enchantedOnly, std::nullopt) == std::nullopt);
	// The designated kind away: its stand-in, by tempering; a name of the player's is no enchantment.
	const std::vector<Identity> others{ named, plain };
	CHECK(StorageRules::PickedFor(others, enchanted) == 0u);
	CHECK(StorageRules::PickedFor(others, named) == 0u);
}

TEST_CASE("StorageRules: the player's outfits need their designated kind while one is available, else an unenchanted item", "[storage-rules]")
{
	using StorageRules::Need;
	using StorageRules::Wanted;
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment, .health = 1.2f };
	const Identity plain{ .item = kCuirass };

	const std::vector<Wanted>   wanted{ { kCuirass, enchanted }, { kCuirass, enchanted }, { kBoots, std::nullopt } };
	const std::vector<Identity> withIt{ enchanted, plain };
	const auto                  needs = StorageRules::NeedsOf(wanted, withIt);
	REQUIRE(needs.size() == 2);  // once per armor and kind
	CHECK(needs[0] == Need{ .armor = kCuirass, .kind = Identity{ .item = kCuirass, .enchantment = kEnchantment } });
	CHECK(needs[1] == Need{ .armor = kBoots });

	// The designated kind away: its stand-in, an unenchanted item, is what they need.
	const std::vector<Identity> without{ plain };
	CHECK(StorageRules::NeedsOf(wanted, without).front() == Need{ .armor = kCuirass });
}

TEST_CASE("StorageRules: an NPC's dressing leaves the last item the player needs", "[storage-rules]")
{
	using StorageRules::Need;
	const Identity enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity tempered{ .item = kCuirass, .health = 1.3f };
	const Identity plain{ .item = kCuirass };
	const Need     needEnchanted{ .armor = kCuirass, .kind = enchanted };
	const Need     needUnenchanted{ .armor = kCuirass };

	// The last of the designated kind stays; with a second one, one may go.
	const std::vector<Need> designated{ needEnchanted };
	CHECK(StorageRules::KeptForPlayer(enchanted, designated, std::vector<Identity>{ enchanted, plain }));
	CHECK_FALSE(StorageRules::KeptForPlayer(enchanted, designated, std::vector<Identity>{ enchanted, enchanted }));
	// The plain item counts as the one that remains, so a tempered one may go while it is there.
	const std::vector<Need> unenchanted{ needUnenchanted };
	CHECK_FALSE(StorageRules::KeptForPlayer(tempered, unenchanted, std::vector<Identity>{ tempered, plain }));
	CHECK(StorageRules::KeptForPlayer(tempered, unenchanted, std::vector<Identity>{ tempered, enchanted }));
	// No need of that armor: nothing stays.
	CHECK_FALSE(StorageRules::KeptForPlayer(enchanted, std::vector<Need>{ { .armor = kBoots } }, std::vector<Identity>{ enchanted }));
}
