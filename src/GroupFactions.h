// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupRules.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The factions and presets Livery ships for NPC groups (docs/npc-groups.md §7, §10), read from
// the plugins on 2026-11-20 and 2026-11-24. A faction is named by its editor ID, which the
// engine does not keep, so the file names it so for people reading it.
namespace GroupFactions
{
	// A faction in a plugin, by its FormID within that plugin.
	struct FactionRef
	{
		std::string_view plugin;
		std::uint32_t    localID;
		std::string_view editorID;
	};

	// The factions whose members fit no group while the hostile setting is off (§7). No relation
	// to PlayerFaction marks them in the plugins (hostility comes from aggression), so the list is
	// Livery's own. Dragonborn's Reavers are BanditFaction's.
	inline constexpr std::array<FactionRef, 7> kHostile{ {
		{ "Skyrim.esm", 0x01BCC0, "BanditFaction" },
		{ "Skyrim.esm", 0x043599, "ForswornFaction" },
		{ "Skyrim.esm", 0x034B74, "NecromancerFaction" },
		{ "Skyrim.esm", 0x027242, "VampireFaction" },
		{ "Skyrim.esm", 0x026724, "WarlockFaction" },
		{ "Skyrim.esm", 0x0AA0A4, "SilverHandFaction" },
		{ "Dragonborn.esm", 0x034FBC, "DLC2CultistFaction" },
	} };

	// Who Commoners leaves out besides the hostile factions: soldiers, and the court (no faction
	// marks the nobility; the jarls' courts stand for it).
	inline constexpr std::array<FactionRef, 11> kNotCommoners{ {
		{ "Skyrim.esm", 0x086EEE, "IsGuardFaction" },
		{ "Skyrim.esm", 0x02BF9A, "CWImperialFaction" },
		{ "Skyrim.esm", 0x02BF9B, "CWSonsFaction" },
		{ "Skyrim.esm", 0x039F26, "ThalmorFaction" },
		{ "Skyrim.esm", 0x02584B, "PenitusOculatusFaction" },
		{ "Dawnguard.esm", 0x003375, "DLC1HunterFaction" },  // the Dawnguard
		{ "Dragonborn.esm", 0x0195AD, "DLC2RavenRockGuardFaction" },
		{ "Skyrim.esm", 0x050920, "JobJarlFaction" },
		{ "Skyrim.esm", 0x050922, "JobStewardFaction" },
		{ "Skyrim.esm", 0x05091E, "JobCourtWizardFaction" },
		{ "Skyrim.esm", 0x05091F, "JobHousecarlFaction" },
	} };

	// What a preset's conditions hold (PresetRows).
	enum class Rule : std::uint8_t
	{
		kEveryone,   // a Sex row of both values
		kCommoners,  // a Faction row turned around: none of kHostile and kNotCommoners
		kFaction     // a Faction row of its faction
	};

	// A preset as installed: its key, which is its name in English until the user renames it, and
	// its conditions. No preset has an outfit, so none dresses anyone until the user gives it one.
	struct Preset
	{
		std::string_view key;
		Rule             rule;
		FactionRef       faction{};  // kFaction's
	};

	// The installed order, top to bottom: the lowest that fits gives a row (§5), so Everyone wins
	// over none, Commoners over Everyone alone, and a trade over Merchants, which most
	// shopkeepers are in too.
	inline constexpr std::array<Preset, 13> kPresets{ {
		{ "Everyone", Rule::kEveryone },
		{ "Commoners", Rule::kCommoners },
		{ "Farmers", Rule::kFaction, { "Skyrim.esm", 0x051591, "JobFarmerFaction" } },
		{ "Miners", Rule::kFaction, { "Skyrim.esm", 0x051597, "JobMinerFaction" } },
		{ "Merchants", Rule::kFaction, { "Skyrim.esm", 0x051596, "JobMerchantFaction" } },
		{ "Innkeepers", Rule::kFaction, { "Skyrim.esm", 0x05091B, "JobInnkeeperFaction" } },
		{ "Blacksmiths", Rule::kFaction, { "Skyrim.esm", 0x05091D, "JobBlacksmithFaction" } },
		{ "Guards", Rule::kFaction, { "Skyrim.esm", 0x086EEE, "IsGuardFaction" } },
		{ "Imperial Legion", Rule::kFaction, { "Skyrim.esm", 0x02BF9A, "CWImperialFaction" } },
		{ "Stormcloaks", Rule::kFaction, { "Skyrim.esm", 0x02BF9B, "CWSonsFaction" } },
		{ "Thalmor", Rule::kFaction, { "Skyrim.esm", 0x039F26, "ThalmorFaction" } },
		{ "Bandits", Rule::kFaction, { "Skyrim.esm", 0x01BCC0, "BanditFaction" } },
		{ "Forsworn", Rule::kFaction, { "Skyrim.esm", 0x043599, "ForswornFaction" } },
	} };

	inline GroupRules::Form FormOf(const FactionRef& a_faction)
	{
		return { .ref = { .plugin = std::string{ a_faction.plugin }, .localID = a_faction.localID, .name = std::string{ a_faction.editorID } } };
	}

	// A preset's conditions as installed.
	inline std::vector<GroupRules::Row> PresetRows(const Preset& a_preset)
	{
		switch (a_preset.rule) {
		case Rule::kEveryone:
			return { { .kind = GroupRules::Kind::kSex, .values = GroupRules::kMale | GroupRules::kFemale } };
		case Rule::kCommoners:
			{
				GroupRules::Row row{ .kind = GroupRules::Kind::kFaction, .negated = true };
				for (const auto list : { std::span<const FactionRef>{ kHostile }, std::span<const FactionRef>{ kNotCommoners } }) {
					for (const auto& faction : list) {
						row.forms.push_back(FormOf(faction));
					}
				}
				return { std::move(row) };
			}
		case Rule::kFaction:
			break;
		}
		return { { .kind = GroupRules::Kind::kFaction, .forms = { FormOf(a_preset.faction) } } };
	}
}
