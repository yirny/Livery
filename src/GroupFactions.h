// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupRules.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The factions and presets Livery ships for NPC groups (docs/npc-groups.md §7, §10), read from
// Skyrim.esm and Dragonborn.esm on 2026-11-20 and 2026-11-24; the editor ID of each is in its
// comment, as the engine keeps none for a faction.
namespace GroupFactions
{
	// A faction in a plugin, by its FormID within that plugin.
	struct FactionRef
	{
		std::string_view plugin;
		std::uint32_t    localID;
	};

	// The factions whose members fit no group while the hostile setting is off (§7). No relation
	// to PlayerFaction marks them in the plugins (hostility comes from aggression), so the list is
	// Livery's own. Dragonborn's Reavers are BanditFaction's.
	inline constexpr std::array<FactionRef, 7> kHostile{ {
		{ "Skyrim.esm", 0x01BCC0 },      // BanditFaction
		{ "Skyrim.esm", 0x043599 },      // ForswornFaction
		{ "Skyrim.esm", 0x034B74 },      // NecromancerFaction
		{ "Skyrim.esm", 0x027242 },      // VampireFaction
		{ "Skyrim.esm", 0x026724 },      // WarlockFaction
		{ "Skyrim.esm", 0x0AA0A4 },      // SilverHandFaction
		{ "Dragonborn.esm", 0x034FBC },  // DLC2CultistFaction
	} };

	// A preset as installed: its key, which is its name in English until the user renames it, and
	// the one Skyrim.esm faction its Faction row lists, or 0 for a Sex row of both values, which
	// fits everyone. No preset has an outfit, so none dresses anyone until the user gives it one.
	struct Preset
	{
		std::string_view key;
		std::uint32_t    faction;
		std::string_view editorID;  // the faction's, as the file names it for people reading it
	};

	// The installed order, top to bottom: the lowest that fits gives a row (§5), so Everyone wins
	// over none and a trade wins over Merchants, which most shopkeepers are in too.
	inline constexpr std::array<Preset, 12> kPresets{ {
		{ "Everyone", 0, {} },
		{ "Farmers", 0x051591, "JobFarmerFaction" },
		{ "Miners", 0x051597, "JobMinerFaction" },
		{ "Merchants", 0x051596, "JobMerchantFaction" },
		{ "Innkeepers", 0x05091B, "JobInnkeeperFaction" },
		{ "Blacksmiths", 0x05091D, "JobBlacksmithFaction" },
		{ "Guards", 0x086EEE, "IsGuardFaction" },
		{ "Imperial Legion", 0x02BF9A, "CWImperialFaction" },
		{ "Stormcloaks", 0x02BF9B, "CWSonsFaction" },
		{ "Thalmor", 0x039F26, "ThalmorFaction" },
		{ "Bandits", 0x01BCC0, "BanditFaction" },
		{ "Forsworn", 0x043599, "ForswornFaction" },
	} };

	// A preset's conditions as installed.
	inline std::vector<GroupRules::Row> PresetRows(const Preset& a_preset)
	{
		if (a_preset.faction == 0) {
			return { { .kind = GroupRules::Kind::kSex, .values = GroupRules::kMale | GroupRules::kFemale } };
		}
		GroupRules::Form form{ .ref = { .plugin = "Skyrim.esm", .localID = a_preset.faction, .name = std::string{ a_preset.editorID } } };
		return { { .kind = GroupRules::Kind::kFaction, .forms = { std::move(form) } } };
	}
}
