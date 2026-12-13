#include <catch2/catch_test_macros.hpp>

#include <string>

#include "VariationRules.h"

namespace
{
	using VariationRules::Relation;

	constexpr std::uint32_t kBody = 1u << 2;    // slot 32
	constexpr std::uint32_t kCloak = 1u << 14;  // slot 46
	constexpr std::uint32_t kHead = 1u << 0;    // slot 30

	// Japanese names in UTF-8, escaped so the source stays ASCII: "mantle", green, black, red, "fixed".
	constexpr const char* kMantle = "\xE3\x83\x9E\xE3\x83\xB3\xE3\x83\x88";
	const std::string     kMantleText{ kMantle };
	const std::string     kGreenMantle = kMantleText + "\xEF\xBC\x88\xE7\xB7\x91\xEF\xBC\x89";
	const std::string     kBlackMantle = kMantleText + "\xEF\xBC\x88\xE9\xBB\x92\xEF\xBC\x89";
	const std::string     kFixedRedMantle = "\xE3\x80\x90\xE4\xBF\xAE\xE6\xAD\xA3\xE3\x80\x91" + kMantleText + "\xEF\xBC\xBB\xE8\xB5\xA4\xEF\xBC\xBD";
	const std::string     kMantleColonGreen = kMantleText + "\xEF\xBC\x9A\xE7\xB7\x91";
}

TEST_CASE("VariationRules: a base name leaves out the bracketed parts", "[variation-rules]")
{
	CHECK(VariationRules::BaseName("Cloak (Green)") == "cloak");
	CHECK(VariationRules::BaseName("Cloak (Muted Yellow Green)") == "cloak");
	CHECK(VariationRules::BaseName("[CoS] Burlap Cloak") == "burlap cloak");
	CHECK(VariationRules::BaseName("Hood (Black (Dark))") == "hood");
	CHECK(VariationRules::BaseName("Cloak (Green") == "cloak");
	CHECK(VariationRules::BaseName("Cloak(Green)Hood") == "cloak hood");
}

TEST_CASE("VariationRules: a base name leaves out the full-width bracketed parts", "[variation-rules]")
{
	CHECK(VariationRules::BaseName(kGreenMantle) == kMantleText);
	CHECK(VariationRules::BaseName(kBlackMantle) == kMantleText);
	CHECK(VariationRules::BaseName(kFixedRedMantle) == kMantleText);
}

TEST_CASE("VariationRules: a base name ends at a separator with spaces round it", "[variation-rules]")
{
	CHECK(VariationRules::BaseName("Cloak - Green") == "cloak");
	CHECK(VariationRules::BaseName("Cloak \xE2\x80\x93 Green") == "cloak");
	CHECK(VariationRules::BaseName("Cloak | Green") == "cloak");
	CHECK(VariationRules::BaseName("Cloak: Green") == "cloak");
	CHECK(VariationRules::BaseName(kMantleColonGreen) == kMantleText);
	CHECK(VariationRules::BaseName("Fur-Lined Cloak") == "fur-lined cloak");
	CHECK(VariationRules::BaseName("Cloak-Green") == "cloak-green");
}

TEST_CASE("VariationRules: a base name trims its spaces, makes each run one and lowers ASCII letters", "[variation-rules]")
{
	CHECK(VariationRules::BaseName("  Steel   Plate\tArmor ") == "steel plate armor");
	CHECK(VariationRules::BaseName("\xE3\x80\x80Steel\xE3\x80\x80"
								   "Armor") == "steel armor");
	CHECK(VariationRules::BaseName("(Green)").empty());
	CHECK(VariationRules::BaseName("").empty());
}

TEST_CASE("VariationRules: the plugin is the FormID's load order index, a light plugin's with its own index", "[variation-rules]")
{
	CHECK(VariationRules::PluginOf(0x00012E49) == 0x00u);
	CHECK(VariationRules::PluginOf(0x0A000800) == 0x0Au);
	CHECK(VariationRules::PluginOf(0xFE001800) == 0xFE001u);
	CHECK(VariationRules::PluginOf(0xFE002800) != VariationRules::PluginOf(0xFE001800));
	CHECK_FALSE(VariationRules::PluginOf(0xFF000ABF).has_value());
}

TEST_CASE("VariationRules: another armor relates through a collection, or its plugin and base name, sharing a slot", "[variation-rules]")
{
	const VariationRules::Armor green{ .formID = 0x0A000800, .slots = kCloak, .baseName = "cloak" };
	const VariationRules::Armor black{ .formID = 0x0A000801, .slots = kCloak, .baseName = "cloak" };
	CHECK(VariationRules::Relate(green, green, false) == Relation::kSameArmor);
	CHECK(VariationRules::Relate(green, black, false) == Relation::kName);
	CHECK(VariationRules::Relate(green, black, true) == Relation::kCollection);

	const VariationRules::Armor otherPlugin{ .formID = 0x0B000801, .slots = kCloak, .baseName = "cloak" };
	CHECK(VariationRules::Relate(green, otherPlugin, false) == Relation::kNone);
	CHECK(VariationRules::Relate(green, otherPlugin, true) == Relation::kCollection);

	const VariationRules::Armor hood{ .formID = 0x0A000802, .slots = kHead, .baseName = "cloak" };
	CHECK(VariationRules::Relate(green, hood, false) == Relation::kNone);
	CHECK(VariationRules::Relate(green, hood, true) == Relation::kNone);

	const VariationRules::Armor wider{ .formID = 0x0A000803, .slots = kCloak | kBody, .baseName = "cloak" };
	CHECK(VariationRules::Relate(green, wider, false) == Relation::kName);

	const VariationRules::Armor unnamed{ .formID = 0x0A000804, .slots = kCloak };
	CHECK(VariationRules::Relate(unnamed, { .formID = 0x0A000805, .slots = kCloak }, false) == Relation::kNone);

	const VariationRules::Armor made{ .formID = 0xFF000801, .slots = kCloak, .baseName = "cloak" };
	CHECK(VariationRules::Relate(made, { .formID = 0xFF000802, .slots = kCloak, .baseName = "cloak" }, false) == Relation::kNone);
}
