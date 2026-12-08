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
