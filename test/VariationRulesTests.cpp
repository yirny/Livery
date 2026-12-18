#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "VariationRules.h"

namespace
{
	using VariationRules::Relation;

	constexpr std::uint32_t kBody = 1u << 2;    // slot 32
	constexpr std::uint32_t kCloak = 1u << 14;  // slot 46
	constexpr std::uint32_t kHead = 1u << 0;    // slot 30

	// Armor classes, as the game numbers them.
	constexpr std::uint32_t kLight = 0;
	constexpr std::uint32_t kHeavy = 1;
	constexpr std::uint32_t kClothing = 2;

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
	CHECK(VariationRules::BaseName("[CoS - Winter] Burlap Cloak") == "burlap cloak");
	CHECK(VariationRules::BaseName("Cloak (Green) - Hooded") == "cloak");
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

TEST_CASE("VariationRules: words leave out the brackets and split at what is no letter", "[variation-rules]")
{
	using Words = std::vector<std::string>;
	CHECK(VariationRules::Words("Cloak - Brown Linen") == Words{ "cloak", "brown", "linen" });
	CHECK(VariationRules::Words("Simple Bear Skin Cloak: Snow") == Words{ "simple", "bear", "skin", "cloak", "snow" });
	CHECK(VariationRules::Words("Fur-Lined Boots (Old)") == Words{ "fur", "lined", "boots" });
	CHECK(VariationRules::Words("Savior's Hide") == Words{ "savior's", "hide" });
	CHECK(VariationRules::Words("Cloak \xE2\x80\x93 Green") == Words{ "cloak", "green" });
	CHECK(VariationRules::Words(kGreenMantle) == Words{ kMantleText });
	CHECK(VariationRules::Words(kMantleColonGreen) == Words{ kMantleText, "\xE7\xB7\x91" });
	CHECK(VariationRules::Words("").empty());
}

TEST_CASE("VariationRules: a plugin's frequent words are in a fifth of its 20 or more names", "[variation-rules]")
{
	std::vector<std::string> names;
	for (int i = 0; i < 15; ++i) {
		names.push_back("Cloak - Burlap " + std::to_string(i));
	}
	names.front() = "Wolf Wolf Wolf Wolf Cloak - Burlap";  // a word counts once in a name
	for (int i = 0; i < 5; ++i) {
		names.push_back("Cloak - Linen " + std::to_string(i));
	}
	CHECK(VariationRules::FrequentWords(names) == std::vector<std::string>{ "burlap", "cloak", "linen" });
	names.pop_back();
	CHECK(VariationRules::FrequentWords(names).empty());
}

TEST_CASE("VariationRules: a name's strong words leave out the common and the frequent ones, unless nothing is left", "[variation-rules]")
{
	const std::vector<std::string> cloaks{ "cape", "cloak", "linen" };
	const auto                     burlap = VariationRules::ReadNames("Cloak - Brown Burlap", cloaks);
	CHECK(burlap.name == "cloak - brown burlap");
	CHECK(burlap.baseName == "cloak");
	CHECK(burlap.frequent == std::vector<std::string>{ "cloak" });
	CHECK(burlap.strong == std::vector<std::string>{ "burlap" });
	CHECK(burlap.firstStrong == "burlap");

	const auto linen = VariationRules::ReadNames("Cloak - Brown Linen", cloaks);
	CHECK(linen.strong == std::vector<std::string>{ "linen" });

	const auto clothes = VariationRules::ReadNames("Clothes", {});
	CHECK(clothes.strong.empty());
	CHECK(clothes.firstStrong.empty());

	const auto vagabond = VariationRules::ReadNames("Vagabond Crimson Armor", {});
	CHECK(vagabond.strong == std::vector<std::string>{ "crimson", "vagabond" });
	CHECK(vagabond.firstStrong == "vagabond");
}

namespace
{
	// An armor for Relate: its plugin in its FormID's top byte, its names read with the words its
	// plugin uses often, a look of its own unless `a_addon` gives one it shares, and an armor class
	// (kLight unless given).
	class TestArmor
	{
	public:
		TestArmor(std::uint32_t a_formID, std::uint32_t a_slots, std::string_view a_name, const std::vector<std::string>& a_frequent = {}, std::uint32_t a_addon = 0,
			std::uint32_t a_class = kLight) :
			_formID(a_formID), _slots(a_slots), _class(a_class), _addon(a_addon != 0 ? a_addon : a_formID ^ 0x00F00000u), _names(VariationRules::ReadNames(a_name, a_frequent))
		{}
		TestArmor(const TestArmor&) = delete;
		TestArmor& operator=(const TestArmor&) = delete;

		VariationRules::Armor operator*() const { return { .formID = _formID, .slots = _slots, .armorClass = _class, .look = { &_addon, 1 }, .names = &_names }; }

	private:
		std::uint32_t         _formID;
		std::uint32_t         _slots;
		std::uint32_t         _class;
		std::uint32_t         _addon;
		VariationRules::Names _names;
	};

	Relation Relate(const TestArmor& a_base, const TestArmor& a_other, bool a_sameCollection = false)
	{
		return VariationRules::Relate(*a_base, *a_other, a_sameCollection);
	}

	const std::vector<std::string> kCloaksWords{ "cape", "cloak", "linen" };
	const std::vector<std::string> kWinterWords{ "bear", "black", "cloak", "hood", "ice", "noble", "skin", "timber", "trim", "wolf" };
}

TEST_CASE("VariationRules: armor that looks the same or shares no slot never relates", "[variation-rules]")
{
	const TestArmor hide(0x00013911, kBody, "Hide Armor");
	const TestArmor healthy(0x00013912, kBody, "Hide Armor of Health", {}, 0x00013911 ^ 0x00F00000u);
	CHECK(Relate(hide, hide) == Relation::kNone);
	CHECK(Relate(hide, healthy) == Relation::kNone);
	CHECK(Relate(hide, healthy, true) == Relation::kNone);

	const TestArmor green(0x0A000800, kCloak, "Cloak - Green Burlap", kCloaksWords);
	const TestArmor hood(0x0A000802, kHead, "Cloak - Grey Burlap", kCloaksWords);
	CHECK(Relate(green, hood) == Relation::kNone);
	CHECK(Relate(green, hood, true) == Relation::kNone);
}

TEST_CASE("VariationRules: a collection relates any armor sharing a slot", "[variation-rules]")
{
	const TestArmor cloak(0x0A000800, kCloak, "Cloak - Green Burlap", kCloaksWords);
	const TestArmor other(0x0B000801, kCloak | kBody, "Hooded Robes");
	CHECK(Relate(cloak, other) == Relation::kNone);
	CHECK(Relate(cloak, other, true) == Relation::kCollection);

	const VariationRules::Armor unnamed{ .formID = 0x0A000804, .slots = kCloak };
	CHECK(VariationRules::Relate(unnamed, *other, true) == Relation::kCollection);
	CHECK(VariationRules::Relate(unnamed, *other, false) == Relation::kNone);
}

TEST_CASE("VariationRules: the same name relates, from any plugin", "[variation-rules]")
{
	const TestArmor clothes(0x000209A6, kBody, "Clothes");
	const TestArmor hooded(0x00017695, kBody | kHead, "Clothes");
	CHECK(Relate(clothes, hooded) == Relation::kSameName);

	const TestArmor steel(0x00013952, kBody, "Steel Armor");
	const TestArmor variant(0x17000800, kBody, "steel armor", { "armor", "helmet" });
	CHECK(Relate(steel, variant) == Relation::kSameName);

	const TestArmor made(0xFF000801, kBody, "Clothes");
	CHECK(Relate(made, clothes) == Relation::kNone);
}

TEST_CASE("VariationRules: the same base name relates only with a strong word in it", "[variation-rules]")
{
	const TestArmor snow(0x12000800, kCloak, "Simple Bear Skin Cloak: Snow", kWinterWords);
	const TestArmor brown(0x12000801, kCloak, "Simple Bear Skin Cloak: Brown", kWinterWords);
	CHECK(Relate(snow, brown) == Relation::kSameBaseName);

	const TestArmor ornate(0x12000802, kCloak, "Ornate Bear Skin Cloak: Snow", kWinterWords);
	CHECK(Relate(snow, ornate) == Relation::kNone);

	const TestArmor burlap(0x0A000800, kCloak, "Cloak - Brown Burlap", kCloaksWords);
	const TestArmor dwemer(0x0A000801, kCloak, "Cloak - Dwemer", kCloaksWords);
	CHECK(Relate(burlap, dwemer) == Relation::kNone);
}

TEST_CASE("VariationRules: words in order relate, from any plugin", "[variation-rules]")
{
	const TestArmor orcish(0x00013946, kHead, "Orcish Helmet");
	const TestArmor crested(0x17000801, kHead, "Orcish Crested Helmet", { "armor", "helmet" });
	CHECK(Relate(orcish, crested) == Relation::kWordsInOrder);
	CHECK(Relate(crested, orcish) == Relation::kWordsInOrder);

	const TestArmor steel(0x00013953, kHead, "Steel Helmet");
	const TestArmor hood(0x12000803, kHead, "Light Trim Steel Wolf Skin Hood: Ice", kWinterWords);
	CHECK(Relate(steel, hood) == Relation::kNone);

	const TestArmor clothes(0x000209A6, kBody, "Clothes");
	const TestArmor fine(0x000209A7, kBody, "Fine Clothes");
	CHECK(Relate(clothes, fine) == Relation::kNone);
}

TEST_CASE("VariationRules: shared strong words relate within one plugin", "[variation-rules]")
{
	const TestArmor crimson(0x15000D77, kBody, "Vagabond Crimson Armor");
	const TestArmor leather(0x15000D78, kBody, "Vagabond Leather Armor");
	CHECK(Relate(crimson, leather) == Relation::kSharedWords);

	const TestArmor hedge(0x15000D98, kHead, "Hedge Knight Helmet");
	const TestArmor imperial(0x15000D99, kHead, "Imperial Knight Helmet");
	CHECK(Relate(hedge, imperial) == Relation::kNone);

	const TestArmor cloak(0x0A000800, kCloak, "Cloak - Brown Linen", kCloaksWords);
	const TestArmor cape(0x0A000801, kCloak, "Cape - Brown Linen", kCloaksWords);
	const TestArmor burlap(0x0A000802, kCloak, "Cloak - Brown Burlap", kCloaksWords);
	CHECK(Relate(cloak, cape) == Relation::kSharedWords);
	CHECK(Relate(cloak, burlap) == Relation::kNone);

	const TestArmor armor(0x00013920, kBody, "Leather Armor");
	const TestArmor shirt(0x10000800, kBody, "DE Leather Pants Shirt", { "de" });
	CHECK(Relate(armor, shirt) == Relation::kNone);
}

TEST_CASE("VariationRules: a base name ends at with, whatever its case", "[variation-rules]")
{
	CHECK(VariationRules::BaseName("Common Robes with Scarf") == "common robes");
	CHECK(VariationRules::BaseName("DE Lord Armor With Collar") == "de lord armor");
	CHECK(VariationRules::BaseName("Withered Robes") == "withered robes");
	CHECK(VariationRules::BaseName("Robes with") == "robes with");
}

TEST_CASE("VariationRules: the same base name of weak words relates by one that is not common", "[variation-rules]")
{
	const std::vector<std::string> commonWords{ "and", "armor", "clothes", "common", "robes" };
	const TestArmor                robes(0x20000800, kBody, "Common Robes", commonWords, 0, kClothing);
	const TestArmor                scarf(0x20000801, kBody, "Common Robes with Scarf", commonWords, 0, kClothing);
	CHECK(Relate(robes, scarf) == Relation::kSameBaseName);
	CHECK(Relate(scarf, robes) == Relation::kSameBaseName);

	const TestArmor green(0x0A000800, kCloak, "Cloak (Green)", kCloaksWords);
	const TestArmor red(0x0A000801, kCloak, "Cloak (Red)", kCloaksWords);
	CHECK(Relate(green, red) == Relation::kNone);
}

TEST_CASE("VariationRules: shared words relate only armor of one armor class", "[variation-rules]")
{
	const TestArmor clothes(0x20000810, kBody, "Leather Clothes", {}, 0, kClothing);
	const TestArmor rugged(0x20000811, kBody, "Rugged Leather Armor", {}, 0, kLight);
	const TestArmor quilted(0x20000812, kBody, "Leather Tunic", {}, 0, kClothing);
	CHECK(Relate(clothes, rugged) == Relation::kNone);
	CHECK(Relate(clothes, quilted) == Relation::kSharedWords);

	const TestArmor light(0x20000813, kBody, "Vagabond Armor", {}, 0, kLight);
	const TestArmor heavy(0x20000814, kBody, "Vagabond Plate Armor", {}, 0, kHeavy);
	CHECK(Relate(light, heavy) == Relation::kWordsInOrder);
}
