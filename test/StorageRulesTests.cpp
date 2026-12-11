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

TEST_CASE("StorageRules: one plain item of each armor is stored, the others without limit", "[storage-rules]")
{
	const std::vector<Identity> stored{
		{ .item = kCuirass },
		{ .item = kBoots, .health = 1.1f },
	};
	CHECK_FALSE(StorageRules::MayStore({ .item = kCuirass }, stored));
	CHECK(StorageRules::MayStore({ .item = kBoots }, stored));  // the stored boots are tempered
	CHECK(StorageRules::MayStore({ .item = kCuirass, .health = 1.1f }, stored));
	CHECK(StorageRules::MayStore({ .item = kBoots, .health = 1.1f }, stored));  // the same again
	CHECK(StorageRules::MayStore({ .item = kCuirass, .enchantment = kEnchantment }, stored));
	CHECK(StorageRules::MayStore({ .item = kCuirass }, {}));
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
	const Identity              plain{ .item = kCuirass };
	const Identity              enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const Identity              tempered{ .item = kCuirass, .health = 1.2f };
	const std::vector<Identity> none;

	CHECK(StorageRules::OnSave(plain, false, false, false, none) == SaveMove::kStore);
	CHECK(StorageRules::OnSave(plain, false, true, false, none) == SaveMove::kStore);
	CHECK(StorageRules::OnSave(enchanted, true, false, false, none) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(tempered, true, false, false, none) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(plain, true, false, false, none) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(plain, true, true, false, none) == SaveMove::kReplace);
	CHECK(StorageRules::OnSave(enchanted, true, true, false, none) == SaveMove::kKeepOnLoan);
	CHECK(StorageRules::OnSave(tempered, true, true, false, none) == SaveMove::kKeepOnLoan);
}

TEST_CASE("StorageRules: a save leaves an item on loan, and a plain one past the limit", "[storage-rules]")
{
	using StorageRules::SaveMove;
	const Identity              plain{ .item = kCuirass };
	const Identity              enchanted{ .item = kCuirass, .enchantment = kEnchantment };
	const std::vector<Identity> plainStored{ plain };

	CHECK(StorageRules::OnSave(enchanted, true, false, true, {}) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(enchanted, false, false, true, {}) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(plain, false, false, false, plainStored) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(plain, true, false, false, plainStored) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(plain, true, true, false, plainStored) == SaveMove::kNone);
	CHECK(StorageRules::OnSave(enchanted, false, false, false, plainStored) == SaveMove::kStore);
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
