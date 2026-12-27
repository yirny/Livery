// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "Strings.h"

// An outfit's icon (docs/design.md §9): a piece icon PNG, named by PieceIcons' key, tinted with
// one of kColors, named by its key. The tables set the order of the icon picker (Choose icon)
// and of the outfit lists' icon sort. Pure data and logic with no ImGui or SKSE, so the unit
// tests build it.
namespace OutfitIcons
{
	constexpr std::string_view kDefaultKey = "skyui/icons_item_psychosteve/armor_body";

	// The picker's icons in order: SkyUI's by slot (helmet, circlet, body, hands, feet,
	// necklace, ring, shield), each slot heavy, light, then clothing; Jelidity's cloak and
	// backpack; then SkyUI's other items: weapons, the schools of magic (in the game's order)
	// and magic effect, the elements, book, potion and misc; then BOOBIES' from head to feet.
	// Only those whose PNG is loaded show. Icons drawn the same as one listed are left out:
	// SkyUI's forearms and calves (its hands and feet), BOOBIES' torso, ring and circlet
	// (SkyUI's body, ring and circlet).
	constexpr auto kKeys = std::to_array<std::string_view>({
		"skyui/icons_item_psychosteve/armor_head",
		"skyui/icons_item_psychosteve/lightarmor_head",
		"skyui/icons_item_psychosteve/clothing_head",
		"skyui/icons_item_psychosteve/armor_circlet",
		"skyui/icons_item_psychosteve/armor_body",
		"skyui/icons_item_psychosteve/lightarmor_body",
		"skyui/icons_item_psychosteve/clothing_body",
		"skyui/icons_item_psychosteve/armor_hands",
		"skyui/icons_item_psychosteve/lightarmor_hands",
		"skyui/icons_item_psychosteve/clothing_hands",
		"skyui/icons_item_psychosteve/armor_feet",
		"skyui/icons_item_psychosteve/lightarmor_feet",
		"skyui/icons_item_psychosteve/clothing_feet",
		"skyui/icons_item_psychosteve/armor_amulet",
		"skyui/icons_item_psychosteve/armor_ring",
		"skyui/icons_item_psychosteve/armor_shield",
		"skyui/icons_item_psychosteve/lightarmor_shield",
		"skyui/icons_item_psychosteve/clothing_shield",
		"i4iconaddon/icons/clothing_cloak",
		"i4iconaddon/icons/clothing_backpack",
		"skyui/icons_item_psychosteve/weapon_sword",
		"skyui/icons_item_psychosteve/weapon_staff",
		"skyui/icons_item_psychosteve/weapon_bow",
		"skyui/icons_item_psychosteve/weapon_pickaxe",
		"skyui/icons_item_psychosteve/weapon_fishingrod",
		"skyui/icons_item_psychosteve/default_alteration",
		"skyui/icons_item_psychosteve/default_conjuration",
		"skyui/icons_item_psychosteve/default_destruction",
		"skyui/icons_item_psychosteve/default_illusion",
		"skyui/icons_item_psychosteve/default_restoration",
		"skyui/icons_item_psychosteve/default_effect",
		"skyui/icons_item_psychosteve/magic_fire",
		"skyui/icons_item_psychosteve/magic_frost",
		"skyui/icons_item_psychosteve/magic_shock",
		"skyui/icons_item_psychosteve/magic_sun",
		"skyui/icons_item_psychosteve/magic_wind",
		"skyui/icons_item_psychosteve/magic_water",
		"skyui/icons_item_psychosteve/magic_earth",
		"skyui/icons_item_psychosteve/default_book",
		"skyui/icons_item_psychosteve/default_potion",
		"skyui/icons_item_psychosteve/default_misc",
		"skyui/icons_item_psychosteve/misc_gem",
		"skyui/icons_item_psychosteve/misc_ingot",
		"skyui/icons_item_psychosteve/misc_dwarvenscrap",
		"skyui/icons_item_psychosteve/misc_remains",
		"skyui/icons_item_psychosteve/misc_tool",
		"skyui/icons_item_psychosteve/misc_toy",
		"skyui/icons_item_psychosteve/misc_instrument",
		"skyui/icons_item_psychosteve/misc_housepart",
		"skyui/icons_item_psychosteve/misc_camping",
		"boobies immersive icons/bodyparts/armor_hat",
		"boobies immersive icons/bodyparts/armor_horns",
		"boobies immersive icons/bodyparts/armor_ears",
		"boobies immersive icons/bodyparts/armor_dragonmask",
		"boobies immersive icons/bodyparts/armor_fullmask",
		"boobies immersive icons/bodyparts/armor_facemask",
		"boobies immersive icons/bodyparts/armor_eyemask",
		"boobies immersive icons/bodyparts/armor_earrings",
		"boobies immersive icons/bodyparts/armor_piercing",
		"boobies immersive icons/bodyparts/armor_choker",
		"boobies immersive icons/bodyparts/armor_scarf",
		"boobies immersive icons/bodyparts/armor_shoulder",
		"boobies immersive icons/bodyparts/armor_pauldron",
		"boobies immersive icons/bodyparts/armor_armlets",
		"boobies immersive icons/bodyparts/armor_bra",
		"boobies immersive icons/bodyparts/armor_abs",
		"boobies immersive icons/bodyparts/armor_tattoo",
		"boobies immersive icons/bodyparts/armor_belt",
		"boobies immersive icons/bodyparts/armor_bandolier",
		"boobies immersive icons/bodyparts/armor_pouch",
		"boobies immersive icons/bodyparts/armor_lantern",
		"boobies immersive icons/bodyparts/armor_tasset",
		"boobies immersive icons/bodyparts/armor_cuisse",
		"boobies immersive icons/bodyparts/armor_greaves",
		"boobies immersive icons/bodyparts/armor_skirt",
		"boobies immersive icons/bodyparts/armor_trousers",
		"boobies immersive icons/bodyparts/armor_panties",
		"boobies immersive icons/bodyparts/armor_underwears",
		"boobies immersive icons/bodyparts/armor_stockings",
		"boobies immersive icons/bodyparts/armor_tail",
		"boobies immersive icons/bodyparts/armor_rose",
		"boobies immersive icons/bodyparts/armor_daedricshield",
	});

	// A colour of the picker: the key outfits.json keeps, the name its tooltip shows, its tint.
	// An outfit keeps the key, so a tint changed here shows on every outfit that has it.
	struct Color
	{
		std::string_view key;   // ASCII lower case, never changed once shipped
		Strings::Text    name;  // shown to the player
		std::uint32_t    rgb;   // 0xRRGGBB
	};

	// The picker's colours in order, in four rows of ten: the colours, then each lighter
	// ("- Light"), darker ("- Dark") and greyer ("- Muted"). The leftmost of those rows are
	// Nordic silver, Ash grey and Ebony black. Each row is white (grey below), then red, pink,
	// purple, blue, cyan, teal, green, yellow and gold.
	constexpr auto kColors = std::to_array<Color>({
		{ "bone-white", Strings::Text::kColorBoneWhite, 0xEAEAEA },
		{ "snowberry-red", Strings::Text::kColorSnowberryRed, 0xB5414F },
		{ "sheogorath-pink", Strings::Text::kColorSheogorathPink, 0xC45CA7 },
		{ "deathbell-purple", Strings::Text::kColorDeathbellPurple, 0x615EBC },
		{ "jazbay-blue", Strings::Text::kColorJazbayBlue, 0x4A76AC },
		{ "coldharbour-cyan", Strings::Text::kColorColdharbourCyan, 0x65A3B4 },
		{ "glass-teal", Strings::Text::kColorGlassTeal, 0x449E94 },
		{ "spriggan-green", Strings::Text::kColorSprigganGreen, 0x86C15C },
		{ "luna-yellow", Strings::Text::kColorLunaYellow, 0xCDCD65 },
		{ "dwarven-gold", Strings::Text::kColorDwarvenGold, 0xCCA436 },
		{ "bone-white-light", Strings::Text::kColorNordicSilver, 0xA4AFAF },
		{ "snowberry-red-light", Strings::Text::kColorSnowberryRedLight, 0xC86D7A },
		{ "sheogorath-pink-light", Strings::Text::kColorSheogorathPinkLight, 0xD387C0 },
		{ "deathbell-purple-light", Strings::Text::kColorDeathbellPurpleLight, 0x8987CE },
		{ "jazbay-blue-light", Strings::Text::kColorJazbayBlueLight, 0x83A5CB },
		{ "coldharbour-cyan-light", Strings::Text::kColorColdharbourCyanLight, 0x87CADB },
		{ "glass-teal-light", Strings::Text::kColorGlassTealLight, 0x6EC7BC },
		{ "spriggan-green-light", Strings::Text::kColorSprigganGreenLight, 0xB5DA7B },
		{ "luna-yellow-light", Strings::Text::kColorLunaYellowLight, 0xDDDD90 },
		{ "dwarven-gold-light", Strings::Text::kColorDwarvenGoldLight, 0xDABE65 },
		{ "bone-white-muted", Strings::Text::kColorAshGrey, 0x827E8F },
		{ "snowberry-red-dark", Strings::Text::kColorSnowberryRedDark, 0x83454C },
		{ "sheogorath-pink-dark", Strings::Text::kColorSheogorathPinkDark, 0x94497D },
		{ "deathbell-purple-dark", Strings::Text::kColorDeathbellPurpleDark, 0x504F88 },
		{ "jazbay-blue-dark", Strings::Text::kColorJazbayBlueDark, 0x38547B },
		{ "coldharbour-cyan-dark", Strings::Text::kColorColdharbourCyanDark, 0x467684 },
		{ "glass-teal-dark", Strings::Text::kColorGlassTealDark, 0x386C62 },
		{ "spriggan-green-dark", Strings::Text::kColorSprigganGreenDark, 0x6F9E52 },
		{ "luna-yellow-dark", Strings::Text::kColorLunaYellowDark, 0xB5B561 },
		{ "dwarven-gold-dark", Strings::Text::kColorDwarvenGoldDark, 0xA8863A },
		{ "ink-black", Strings::Text::kColorEbonyBlack, 0x555768 },
		{ "snowberry-red-muted", Strings::Text::kColorSnowberryRedMuted, 0xB2858B },
		{ "sheogorath-pink-muted", Strings::Text::kColorSheogorathPinkMuted, 0xC39EB9 },
		{ "deathbell-purple-muted", Strings::Text::kColorDeathbellPurpleMuted, 0x9392BB },
		{ "jazbay-blue-muted", Strings::Text::kColorJazbayBlueMuted, 0x8094B0 },
		{ "coldharbour-cyan-muted", Strings::Text::kColorColdharbourCyanMuted, 0x91B8C2 },
		{ "glass-teal-muted", Strings::Text::kColorGlassTealMuted, 0x7BAEA9 },
		{ "spriggan-green-muted", Strings::Text::kColorSprigganGreenMuted, 0xB0C7A0 },
		{ "luna-yellow-muted", Strings::Text::kColorLunaYellowMuted, 0xB7B78F },
		{ "dwarven-gold-muted", Strings::Text::kColorDwarvenGoldMuted, 0x9F9575 },
	});

	constexpr std::string_view kDefaultColor = kColors[0].key;

	struct Icon
	{
		std::string key{ kDefaultKey };      // PieceIcons' key, ASCII lower case; one with no PNG draws kDefaultKey's
		std::string color{ kDefaultColor };  // a kColors key; one not there draws kDefaultColor's

		bool operator==(const Icon&) const = default;
	};

	// Its place in kKeys; kKeys.size() for a key not there, which sorts last.
	inline std::size_t KeyOrder(std::string_view a_key)
	{
		return static_cast<std::size_t>(std::ranges::find(kKeys, a_key) - kKeys.begin());
	}

	// A piece a new outfit may take its icon from: its body slot mask (BipedObjectSlot bits,
	// slot 30 in bit 0) and its PieceIcons key ("" for none).
	struct PieceKey
	{
		std::uint32_t    slots = 0;
		std::string_view key;
	};

	// The icon key the Save page's Create tab starts a new outfit with: the key of the first
	// piece the picker could choose (kKeys lists it and `a_loaded(key)`, its PNG is loaded),
	// looking at the pieces on the body slot first, then head (head, hair, long hair), circlet,
	// hands, feet, amulet, ring, then any, each in `a_pieces`' order; kDefaultKey for none.
	template <class Loaded>
	std::string_view SuggestKey(const std::vector<PieceKey>& a_pieces, Loaded a_loaded)
	{
		constexpr std::uint32_t kAny = 0xFFFFFFFFu;
		constexpr auto          kSlotOrder = std::to_array<std::uint32_t>({
			1u << 2,                       // body (32)
			1u << 0 | 1u << 1 | 1u << 11,  // head (30), hair (31), long hair (41)
			1u << 12,                      // circlet (42)
			1u << 3,                       // hands (33)
			1u << 7,                       // feet (37)
			1u << 5,                       // amulet (35)
			1u << 6,                       // ring (36)
			kAny,                          // a piece on no slot too
		});

		for (const auto slots : kSlotOrder) {
			for (const auto& piece : a_pieces) {
				if ((slots == kAny || (piece.slots & slots) != 0) && KeyOrder(piece.key) < kKeys.size() && a_loaded(piece.key)) {
					return piece.key;
				}
			}
		}
		return kDefaultKey;
	}

	// The colour's place in kColors; kColors.size() for a key not there, which sorts last.
	inline std::size_t ColorOrder(std::string_view a_color)
	{
		return static_cast<std::size_t>(std::ranges::find(kColors, a_color, &Color::key) - kColors.begin());
	}

	// The colour the key names; kDefaultColor's for a key not there.
	inline const Color& ColorOf(std::string_view a_color)
	{
		const auto order = ColorOrder(a_color);
		return kColors[order < kColors.size() ? order : 0];
	}
}
