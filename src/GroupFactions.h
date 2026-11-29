// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupRules.h"
#include "Strings.h"

#include <algorithm>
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

	// The faction the picker names Current Follower (§3): an NPC is in it while they are the
	// player's teammate (Actor::IsPlayerTeammate, as the hotkey's access tiers tell followers),
	// not by the faction itself, which follower mods may not use.
	inline constexpr FactionRef kCurrentFollower{ "Skyrim.esm", 0x05C84E, "CurrentFollowerFaction" };

	// A faction Livery names by a label of its own, in the chosen language: the plugins name few.
	struct ShippedFaction
	{
		FactionRef    faction;
		Strings::Text label;
	};

	// Every faction Livery names (§9, §10), in the faction picker's order: followers, soldiers,
	// guilds, the court, trades, holds, then the hostile ones, which the picker offers only with
	// the hostile setting. It holds every faction of kHostile, kNotCommoners and kPresets, so the
	// conditions of every preset show labels.
	inline constexpr std::array<ShippedFaction, 41> kShipped{ {
		{ kCurrentFollower, Strings::Text::kFactionCurrentFollower },
		{ { "Skyrim.esm", 0x086EEE, "IsGuardFaction" }, Strings::Text::kFactionGuards },
		{ { "Skyrim.esm", 0x02BF9A, "CWImperialFaction" }, Strings::Text::kFactionImperialLegion },
		{ { "Skyrim.esm", 0x02BF9B, "CWSonsFaction" }, Strings::Text::kFactionStormcloaks },
		{ { "Skyrim.esm", 0x039F26, "ThalmorFaction" }, Strings::Text::kFactionThalmor },
		{ { "Skyrim.esm", 0x02584B, "PenitusOculatusFaction" }, Strings::Text::kFactionPenitusOculatus },
		{ { "Dawnguard.esm", 0x003375, "DLC1HunterFaction" }, Strings::Text::kFactionDawnguard },
		{ { "Dragonborn.esm", 0x0195AD, "DLC2RavenRockGuardFaction" }, Strings::Text::kFactionRavenRockGuards },
		{ { "Skyrim.esm", 0x048362, "CompanionsFaction" }, Strings::Text::kFactionCompanions },
		{ { "Skyrim.esm", 0x01F259, "CollegeofWinterholdFaction" }, Strings::Text::kFactionCollege },
		{ { "Skyrim.esm", 0x01BDB3, "DarkBrotherhoodFaction" }, Strings::Text::kFactionDarkBrotherhood },
		{ { "Skyrim.esm", 0x0EB091, "KhajiitCaravanFaction" }, Strings::Text::kFactionKhajiitCaravans },
		{ { "Skyrim.esm", 0x050920, "JobJarlFaction" }, Strings::Text::kFactionJarls },
		{ { "Skyrim.esm", 0x050922, "JobStewardFaction" }, Strings::Text::kFactionStewards },
		{ { "Skyrim.esm", 0x05091E, "JobCourtWizardFaction" }, Strings::Text::kFactionCourtWizards },
		{ { "Skyrim.esm", 0x05091F, "JobHousecarlFaction" }, Strings::Text::kFactionHousecarls },
		{ { "Skyrim.esm", 0x05091D, "JobBlacksmithFaction" }, Strings::Text::kFactionBlacksmiths },
		{ { "Skyrim.esm", 0x05091B, "JobInnkeeperFaction" }, Strings::Text::kFactionInnkeepers },
		{ { "Skyrim.esm", 0x051596, "JobMerchantFaction" }, Strings::Text::kFactionMerchants },
		{ { "Skyrim.esm", 0x05091C, "JobApothecaryFaction" }, Strings::Text::kFactionApothecaries },
		{ { "Skyrim.esm", 0x051591, "JobFarmerFaction" }, Strings::Text::kFactionFarmers },
		{ { "Skyrim.esm", 0x051595, "JobLumberjackFaction" }, Strings::Text::kFactionLumberjacks },
		{ { "Skyrim.esm", 0x051597, "JobMinerFaction" }, Strings::Text::kFactionMiners },
		{ { "Skyrim.esm", 0x05159A, "JobPriestFaction" }, Strings::Text::kFactionPriests },
		{ { "Skyrim.esm", 0x053514, "JobBardFaction" }, Strings::Text::kFactionBards },
		{ { "Skyrim.esm", 0x0267EA, "CrimeFactionWhiterun" }, Strings::Text::kFactionWhiterun },
		{ { "Skyrim.esm", 0x0267E3, "CrimeFactionEastmarch" }, Strings::Text::kFactionEastmarch },
		{ { "Skyrim.esm", 0x028170, "CrimeFactionFalkreath" }, Strings::Text::kFactionFalkreath },
		{ { "Skyrim.esm", 0x029DB0, "CrimeFactionHaafingar" }, Strings::Text::kFactionHaafingar },
		{ { "Skyrim.esm", 0x02816D, "CrimeFactionHjaalmarch" }, Strings::Text::kFactionHjaalmarch },
		{ { "Skyrim.esm", 0x02816E, "CrimeFactionPale" }, Strings::Text::kFactionPale },
		{ { "Skyrim.esm", 0x02816C, "CrimeFactionReach" }, Strings::Text::kFactionReach },
		{ { "Skyrim.esm", 0x02816B, "CrimeFactionRift" }, Strings::Text::kFactionRift },
		{ { "Skyrim.esm", 0x02816F, "CrimeFactionWinterhold" }, Strings::Text::kFactionWinterhold },
		{ { "Skyrim.esm", 0x01BCC0, "BanditFaction" }, Strings::Text::kFactionBandits },
		{ { "Skyrim.esm", 0x043599, "ForswornFaction" }, Strings::Text::kFactionForsworn },
		{ { "Skyrim.esm", 0x034B74, "NecromancerFaction" }, Strings::Text::kFactionNecromancers },
		{ { "Skyrim.esm", 0x027242, "VampireFaction" }, Strings::Text::kFactionVampires },
		{ { "Skyrim.esm", 0x026724, "WarlockFaction" }, Strings::Text::kFactionWarlocks },
		{ { "Skyrim.esm", 0x0AA0A4, "SilverHandFaction" }, Strings::Text::kFactionSilverHand },
		{ { "Dragonborn.esm", 0x034FBC, "DLC2CultistFaction" }, Strings::Text::kFactionCultists },
	} };

	// Factions the picker never offers though they have a name: the game's own, which say nothing
	// of who an NPC is (Charm Faction, met on the player in game).
	inline constexpr std::array<FactionRef, 1> kNotOffered{ {
		{ "Skyrim.esm", 0x08F3E8, "MagicCharmFaction" },
	} };

	// The same faction: the same plugin and FormID within it.
	constexpr bool SameFaction(const FactionRef& a_left, const FactionRef& a_right)
	{
		return a_left.localID == a_right.localID && a_left.plugin == a_right.plugin;
	}

	// Whether `a_faction` is one of kHostile.
	constexpr bool IsHostile(const FactionRef& a_faction)
	{
		return std::ranges::any_of(kHostile, [&a_faction](const FactionRef& a_hostile) { return SameFaction(a_hostile, a_faction); });
	}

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
