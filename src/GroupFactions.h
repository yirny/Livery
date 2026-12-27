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

	// A preset as installed: its key, which is its name in English until the user renames it, its
	// colour and its conditions. No preset has an outfit, so none dresses anyone until the user
	// gives it one.
	struct Preset
	{
		std::string_view key;
		std::string_view color;  // an OutfitIcons palette key
		Rule             rule;
		FactionRef       faction{};  // kFaction's
	};

	// The installed order, top to bottom: the lowest that fits gives a row (§5), so Everyone wins
	// over none and Commoners over Everyone alone.
	inline constexpr std::array<Preset, 4> kPresets{ {
		{ "Everyone", "bone-white", Rule::kEveryone },
		{ "Commoners", "jazbay-blue", Rule::kCommoners },
		{ "Guards", "dwarven-gold", Rule::kFaction, { "Skyrim.esm", 0x086EEE, "IsGuardFaction" } },
		{ "Bandits", "snowberry-red", Rule::kFaction, { "Skyrim.esm", 0x01BCC0, "BanditFaction" } },
	} };

	// The faction the picker names Current Follower (§3): an NPC is in it while they are the
	// player's teammate (Actor::IsPlayerTeammate, as the hotkey's access tiers tell followers),
	// not by the faction itself, which follower mods may not use.
	inline constexpr FactionRef kCurrentFollower{ "Skyrim.esm", 0x05C84E, "CurrentFollowerFaction" };

	// The faction picker's sections, in its order (§9), a gap between two: the hostile ones are
	// offered only with the hostile setting, and kOthers holds the factions Livery does not ship
	// (those of the window's NPC, those the groups hold).
	enum class Section : std::uint8_t
	{
		kFollowers,
		kSoldiers,
		kGuilds,
		kHolds,
		kJobs,
		kHostile,
		kOthers
	};

	// Whether the picker orders a section's factions by their labels as shown, which differ by
	// language; the others keep kShipped's order.
	constexpr bool SortedByLabel(Section a_section)
	{
		return a_section >= Section::kHolds;
	}

	// A faction Livery names by a label of its own, in the chosen language: the plugins name few.
	struct ShippedFaction
	{
		FactionRef    faction;
		Strings::Text label;
		Section       section;
	};

	// Every faction Livery names (§9, §10), section by section in the faction picker's order
	// (Section); within a section SortedByLabel names, by their English labels here. It holds
	// every faction of kHostile, kNotCommoners and kPresets, so the conditions of every preset
	// show labels.
	inline constexpr std::array<ShippedFaction, 42> kShipped{ {
		{ kCurrentFollower, Strings::Text::kFactionCurrentFollower, Section::kFollowers },
		{ { "Skyrim.esm", 0x086EEE, "IsGuardFaction" }, Strings::Text::kFactionGuards, Section::kSoldiers },
		{ { "Dragonborn.esm", 0x0195AD, "DLC2RavenRockGuardFaction" }, Strings::Text::kFactionRavenRockGuards, Section::kSoldiers },
		{ { "Skyrim.esm", 0x02BF9A, "CWImperialFaction" }, Strings::Text::kFactionImperialLegion, Section::kSoldiers },
		{ { "Skyrim.esm", 0x02584B, "PenitusOculatusFaction" }, Strings::Text::kFactionPenitusOculatus, Section::kSoldiers },
		{ { "Skyrim.esm", 0x02BF9B, "CWSonsFaction" }, Strings::Text::kFactionStormcloaks, Section::kSoldiers },
		{ { "Skyrim.esm", 0x039F26, "ThalmorFaction" }, Strings::Text::kFactionThalmor, Section::kSoldiers },
		{ { "Skyrim.esm", 0x048362, "CompanionsFaction" }, Strings::Text::kFactionCompanions, Section::kGuilds },
		{ { "Skyrim.esm", 0x01F259, "CollegeofWinterholdFaction" }, Strings::Text::kFactionCollege, Section::kGuilds },
		{ { "Skyrim.esm", 0x029DA9, "ThievesGuildFaction" }, Strings::Text::kFactionThievesGuild, Section::kGuilds },
		{ { "Skyrim.esm", 0x01BDB3, "DarkBrotherhoodFaction" }, Strings::Text::kFactionDarkBrotherhood, Section::kGuilds },
		{ { "Skyrim.esm", 0x0EB091, "KhajiitCaravanFaction" }, Strings::Text::kFactionKhajiitCaravans, Section::kGuilds },
		{ { "Dawnguard.esm", 0x003375, "DLC1HunterFaction" }, Strings::Text::kFactionDawnguard, Section::kGuilds },
		{ { "Skyrim.esm", 0x0267E3, "CrimeFactionEastmarch" }, Strings::Text::kFactionEastmarch, Section::kHolds },
		{ { "Skyrim.esm", 0x028170, "CrimeFactionFalkreath" }, Strings::Text::kFactionFalkreath, Section::kHolds },
		{ { "Skyrim.esm", 0x029DB0, "CrimeFactionHaafingar" }, Strings::Text::kFactionHaafingar, Section::kHolds },
		{ { "Skyrim.esm", 0x02816D, "CrimeFactionHjaalmarch" }, Strings::Text::kFactionHjaalmarch, Section::kHolds },
		{ { "Skyrim.esm", 0x02816E, "CrimeFactionPale" }, Strings::Text::kFactionPale, Section::kHolds },
		{ { "Skyrim.esm", 0x02816C, "CrimeFactionReach" }, Strings::Text::kFactionReach, Section::kHolds },
		{ { "Skyrim.esm", 0x02816B, "CrimeFactionRift" }, Strings::Text::kFactionRift, Section::kHolds },
		{ { "Skyrim.esm", 0x0267EA, "CrimeFactionWhiterun" }, Strings::Text::kFactionWhiterun, Section::kHolds },
		{ { "Skyrim.esm", 0x02816F, "CrimeFactionWinterhold" }, Strings::Text::kFactionWinterhold, Section::kHolds },
		{ { "Skyrim.esm", 0x05091C, "JobApothecaryFaction" }, Strings::Text::kFactionApothecaries, Section::kJobs },
		{ { "Skyrim.esm", 0x053514, "JobBardFaction" }, Strings::Text::kFactionBards, Section::kJobs },
		{ { "Skyrim.esm", 0x05091D, "JobBlacksmithFaction" }, Strings::Text::kFactionBlacksmiths, Section::kJobs },
		{ { "Skyrim.esm", 0x05091E, "JobCourtWizardFaction" }, Strings::Text::kFactionCourtWizards, Section::kJobs },
		{ { "Skyrim.esm", 0x051591, "JobFarmerFaction" }, Strings::Text::kFactionFarmers, Section::kJobs },
		{ { "Skyrim.esm", 0x05091F, "JobHousecarlFaction" }, Strings::Text::kFactionHousecarls, Section::kJobs },
		{ { "Skyrim.esm", 0x05091B, "JobInnkeeperFaction" }, Strings::Text::kFactionInnkeepers, Section::kJobs },
		{ { "Skyrim.esm", 0x050920, "JobJarlFaction" }, Strings::Text::kFactionJarls, Section::kJobs },
		{ { "Skyrim.esm", 0x051595, "JobLumberjackFaction" }, Strings::Text::kFactionLumberjacks, Section::kJobs },
		{ { "Skyrim.esm", 0x051596, "JobMerchantFaction" }, Strings::Text::kFactionMerchants, Section::kJobs },
		{ { "Skyrim.esm", 0x051597, "JobMinerFaction" }, Strings::Text::kFactionMiners, Section::kJobs },
		{ { "Skyrim.esm", 0x05159A, "JobPriestFaction" }, Strings::Text::kFactionPriests, Section::kJobs },
		{ { "Skyrim.esm", 0x050922, "JobStewardFaction" }, Strings::Text::kFactionStewards, Section::kJobs },
		{ { "Skyrim.esm", 0x01BCC0, "BanditFaction" }, Strings::Text::kFactionBandits, Section::kHostile },
		{ { "Skyrim.esm", 0x043599, "ForswornFaction" }, Strings::Text::kFactionForsworn, Section::kHostile },
		{ { "Skyrim.esm", 0x026724, "WarlockFaction" }, Strings::Text::kFactionWarlocks, Section::kHostile },
		{ { "Dragonborn.esm", 0x034FBC, "DLC2CultistFaction" }, Strings::Text::kFactionCultists, Section::kHostile },
		{ { "Skyrim.esm", 0x034B74, "NecromancerFaction" }, Strings::Text::kFactionNecromancers, Section::kHostile },
		{ { "Skyrim.esm", 0x0AA0A4, "SilverHandFaction" }, Strings::Text::kFactionSilverHand, Section::kHostile },
		{ { "Skyrim.esm", 0x027242, "VampireFaction" }, Strings::Text::kFactionVampires, Section::kHostile },
	} };

	// Factions the picker never offers though they have a name, read from the plugins'
	// English names on 2026-11-29: those whose names are the developers' notes or quest codes,
	// which say nothing of who an NPC is. Factions only creatures are in are left out, as the
	// picker never meets them.
	inline constexpr std::array<FactionRef, 147> kNotOffered{ {
		// Spell effects (Charm Faction, met on the player in game).
		{ "Skyrim.esm", 0x08F3E8, "MagicCharmFaction" },
		{ "Skyrim.esm", 0x09E0C9, "MagicAllegianceFaction" },
		{ "Dragonborn.esm", 0x01FF1D, "DLC2BendWillFollowerFaction" },
		// Lines of dialogue: "Guard Faction (for dialogue)", "Dialogue Faction for ... Guards"
		// (Solitude's and Dragon Bridge's named Falkreath's); a hold's guards are Guards and the hold.
		{ "Skyrim.esm", 0x02BE3B, "GuardDialogueFaction" },
		{ "Skyrim.esm", 0x0D27F3, "GuardFactionWindhelm" },
		{ "Skyrim.esm", 0x0D27F2, "GuardFactionRiften" },
		{ "Skyrim.esm", 0x03B693, "GuardFactionDawnstar" },
		{ "Skyrim.esm", 0x0367BA, "GuardFactionHaafingar" },
		{ "Skyrim.esm", 0x02EBEE, "GuardFactionSolitude" },
		{ "Skyrim.esm", 0x02EBED, "GuardFactionDragonbridge" },
		{ "Skyrim.esm", 0x02EBEC, "GuardFactionFalkreath" },
		{ "Skyrim.esm", 0x0AB7B9, "CWSoldierNoGuardDialogueFaction" },
		{ "Skyrim.esm", 0x0750B8, "WIFollowerCommentFaction" },
		{ "Skyrim.esm", 0x071444, "WIKill04ThankFaction" },
		{ "Skyrim.esm", 0x0F1AC9, "CWBuddies" },
		{ "Skyrim.esm", 0x0A4A40, "MQ104SonsFaction" },
		{ "Skyrim.esm", 0x0BA53B, "DialogueOrcHuntersFaction" },
		{ "Skyrim.esm", 0x0F0A17, "MQSovngardeCombatDialogueFaction" },
		{ "Skyrim.esm", 0x0BA0B2, "WEThalmorDialogueWithPrisonerFaction" },
		{ "Skyrim.esm", 0x0B5E12, "WEThalmorDialogueSuspiciousFaction" },
		{ "Skyrim.esm", 0x04CFA6, "DGIntimidateFaction" },
		{ "Dawnguard.esm", 0x010EC1, "DLC1DawnguardExteriorGuardFaction" },
		{ "Dawnguard.esm", 0x00C3CC, "DLC1RadiantQuestgiverTopicFaction" },
		// Switches for the AI, scenes and scripts.
		{ "Skyrim.esm", 0x10E4FE, "DummyFaction" },
		{ "Skyrim.esm", 0x10A195, "NotIsCasualIdles" },
		{ "Skyrim.esm", 0x01C1EE, "ProtectedFaction" },
		{ "Skyrim.esm", 0x047A01, "MarriageExcludedFaction" },
		{ "Skyrim.esm", 0x03692E, "RadiantQuestFaction" },
		{ "Skyrim.esm", 0x0ABDAE, "WINeverFillAliasesFaction" },
		{ "Skyrim.esm", 0x01365C, "WINoTavernFaction" },
		{ "Skyrim.esm", 0x01365B, "WINoGreetingFaction" },
		{ "Skyrim.esm", 0x038C72, "WICorpseWontTriggerScenes" },
		{ "Skyrim.esm", 0x09653A, "WINoBodyCleanupFaction" },
		{ "Skyrim.esm", 0x0D7534, "WIKill04ExclusionFaction" },
		{ "Skyrim.esm", 0x07038B, "WISpectatorFaction" },
		{ "Skyrim.esm", 0x0522B6, "WIGenericCrimeFaction" },
		{ "Skyrim.esm", 0x108232, "dunPOIWitchAniseCrimeFaction" },
		{ "Skyrim.esm", 0x0BFC5C, "MQWindhelmPalaceAvoidFaction" },
		{ "Skyrim.esm", 0x091AE6, "DA07MehrunesRazorImmuneFaction" },
		{ "Skyrim.esm", 0x10FD8E, "SolitudeOpeningPrisonerFaction" },
		{ "Skyrim.esm", 0x0DAB6D, "SolitudeOpeningFaction" },
		{ "Skyrim.esm", 0x0B80F9, "WEPrisonerFreedFaction" },
		{ "Skyrim.esm", 0x0B80FE, "WEPrisonerFreedCombatPrisonerFaction" },
		{ "Skyrim.esm", 0x0B80FD, "WEPrisonerFreedCombatCaptorFaction" },
		{ "Dawnguard.esm", 0x01459E, "DLC1VampireSeductionBoostFaction" },
		{ "Dawnguard.esm", 0x0142E6, "DLC1PotentialVampireFaction" },
		{ "Dragonborn.esm", 0x0279EB, "DLC2BBReward3Exclude" },
		{ "Dragonborn.esm", 0x0200E7, "DLC2BendWillImmuneFaction" },
		// The civil war's machinery: "NPC faction (creates hostility to enemy)", forts, allies,
		// sieges, field commanders.
		{ "Skyrim.esm", 0x01C9FD, "CWSonsFactionNPC" },
		{ "Skyrim.esm", 0x01C9FC, "CWImperialFactionNPC" },
		{ "Skyrim.esm", 0x0D5EB3, "CWWhiterunGuardNeutralFaction" },
		{ "Skyrim.esm", 0x04B58F, "CWSonsAlly" },
		{ "Skyrim.esm", 0x04B58E, "CWImperialAlly" },
		{ "Skyrim.esm", 0x06BB1E, "CWFortFaction" },
		{ "Skyrim.esm", 0x0E8261, "CWCastleHideFaction" },
		{ "Skyrim.esm", 0x08F3FF, "CWPotentialAllyFaction" },
		{ "Skyrim.esm", 0x08F313, "CWAlliesRiftFaction" },
		{ "Skyrim.esm", 0x08F312, "CWAlliesEastmarchFaction" },
		{ "Skyrim.esm", 0x08F311, "CWAlliesWinterholdFaction" },
		{ "Skyrim.esm", 0x08F310, "CWAlliesPaleFaction" },
		{ "Skyrim.esm", 0x08F30F, "CWAlliesFalkreathFaction" },
		{ "Skyrim.esm", 0x08F30E, "CWAlliesWhiterunFaction" },
		{ "Skyrim.esm", 0x08F30D, "CWAlliesHjaalmarchFaction" },
		{ "Skyrim.esm", 0x08F30C, "CWAlliesReachFaction" },
		{ "Skyrim.esm", 0x08F30B, "CWAlliesHaafingarFaction" },
		{ "Skyrim.esm", 0x0C7B42, "CWAlliesSonsOnlyFaction" },
		{ "Skyrim.esm", 0x0C7B41, "CWAlliesImperialsOnlyFaction" },
		{ "Skyrim.esm", 0x077D99, "CWMission07BlackMailedFaction" },
		{ "Skyrim.esm", 0x0BECF3, "CWFieldCOSuccessfulMissionFaction" },
		{ "Skyrim.esm", 0x0BECF2, "CWFieldCOFailedMissionFaction" },
		{ "Skyrim.esm", 0x0BECF1, "CWFieldCOHooksAcceptedFaction" },
		{ "Skyrim.esm", 0x0BECF0, "CWFieldCOActiveMissionFaction" },
		{ "Skyrim.esm", 0x0BECEF, "CWFieldCOPotentialMission2Faction" },
		{ "Skyrim.esm", 0x0BECEE, "CWFieldCOPotentialMission1Faction" },
		// The crime factions of the sides and of the Thieves Guild, whose members are in the
		// shipped Imperial Legion, Stormcloaks and Thieves Guild.
		{ "Skyrim.esm", 0x028848, "CrimeFactionImperial" },
		{ "Skyrim.esm", 0x028849, "CrimeFactionSons" },
		{ "Skyrim.esm", 0x10A794, "CrimeFactionThievesGuild" },
		// Whom an NPC is friendly or hostile to, or what the player did to them.
		{ "Skyrim.esm", 0x0D263E, "PredatorFriendFaction" },
		{ "Skyrim.esm", 0x0D25A6, "CreatureFriendFaction" },
		{ "Skyrim.esm", 0x0E0CD9, "BanditAllyFaction" },
		{ "Skyrim.esm", 0x0E0CDA, "WarlockAllyFaction" },
		{ "Skyrim.esm", 0x0E0CDB, "DraugrAllyFaction" },
		{ "Skyrim.esm", 0x05A1A4, "DunPlayerAllyFaction" },
		{ "Skyrim.esm", 0x0C4DE0, "VampirePCFaction" },
		{ "Skyrim.esm", 0x037FB2, "WIAssaultedFaction" },
		{ "Skyrim.esm", 0x0B5E16, "WEThalmorPlayerEnemyFaction" },
		{ "Skyrim.esm", 0x095FA8, "RiftenRatwayFactionEnemy" },
		{ "Skyrim.esm", 0x095F80, "RiftenRatwayFactionNeutral" },
		{ "Skyrim.esm", 0x094001, "RiftenEsbernVaultFaction" },
		{ "Dawnguard.esm", 0x0142E7, "DLC1TurningIntoVampireFaction" },
		{ "Dawnguard.esm", 0x00588D, "DLC1PlayerTurnedVampire" },
		// A quest's own, named by its code or for its scene.
		{ "Skyrim.esm", 0x10BEDB, "MQ101SoldierFaction" },
		{ "Skyrim.esm", 0x0F3E6B, "MQ101TemporaryAlduinFaction" },
		{ "Skyrim.esm", 0x0B4054, "MQ101TemporaryFriendsFaction" },
		{ "Skyrim.esm", 0x05B4D5, "MQ101CaptiveFaction" },
		{ "Skyrim.esm", 0x01BC9D, "MQ103SonsOfSkyrimSoldierFaction" },
		{ "Skyrim.esm", 0x01BC97, "MQ103ImperialSoldierFaction" },
		{ "Skyrim.esm", 0x054AEC, "MQ104SoldierFaction" },
		{ "Skyrim.esm", 0x0423A5, "MQ201ExteriorGuardFaction" },
		{ "Skyrim.esm", 0x042398, "MQ201PartyGuardFaction" },
		{ "Skyrim.esm", 0x0665E6, "MQ201PartyGuestFaction" },
		{ "Skyrim.esm", 0x069FAE, "MQ201PartyLoadDoorFaction" },
		{ "Skyrim.esm", 0x06B2FC, "MQ201ThalmorFooledFaction" },
		{ "Skyrim.esm", 0x039F27, "MQ201ThalmorCombatFaction" },
		{ "Skyrim.esm", 0x0B18E2, "DA02GuardFaction" },
		{ "Skyrim.esm", 0x0B3E60, "DA02EscortedFaction" },
		{ "Skyrim.esm", 0x0E16CB, "DA16PriestFaction" },
		{ "Skyrim.esm", 0x07A509, "DA16VaerminaDreamFaction" },
		{ "Skyrim.esm", 0x07A50A, "DA16VaerminaHostileFaction" },
		{ "Skyrim.esm", 0x0BA1E9, "DA16OrcDreamFaction" },
		{ "Skyrim.esm", 0x04D251, "MG03CallerFaction" },
		{ "Skyrim.esm", 0x0F7F44, "MS08SaadiaFaction" },
		{ "Skyrim.esm", 0x05633F, "TG02AringothPlayerNeutralFaction" },
		{ "Skyrim.esm", 0x056340, "TG02AringothPlayerEnemyFaction" },
		{ "Skyrim.esm", 0x0CAB94, "TG04GulumEiPlayerFriendFaction" },
		{ "Skyrim.esm", 0x075929, "TG07ValdFactionHatesPlayer" },
		{ "Skyrim.esm", 0x0DEED6, "TG09NightingaleNeutralFaction" },
		{ "Skyrim.esm", 0x0DEED5, "TG09NightingaleEnemyFaction" },
		{ "Skyrim.esm", 0x0F4FDF, "TGTQ04NiranyeAttacksFaction" },
		{ "Skyrim.esm", 0x03D4D3, "dunRavenscarFaction" },
		{ "Skyrim.esm", 0x0D059E, "DBGiannaFaction" },
		{ "Skyrim.esm", 0x0D059D, "DBAttackGiannaFaction" },
		{ "Skyrim.esm", 0x0C4EB3, "DBAttackPlayerFaction" },
		{ "Skyrim.esm", 0x0E7C27, "DBCrimeFactionMaro" },
		{ "Skyrim.esm", 0x0E7B9E, "DBRecuringTarget1CrimeFaction" },
		{ "Skyrim.esm", 0x0E7B9F, "DBRecuringTarget2CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA0, "DBRecuringTarget3CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA1, "DBRecuringTarget4CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA2, "DBRecuringTarget5CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA3, "DBRecuringTarget6CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA4, "DBRecuringTarget7CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA5, "DBRecuringTarget8CrimeFaction" },
		{ "Skyrim.esm", 0x0E7BA6, "DBRecuringTarget9CrimeFaction" },
		{ "Skyrim.esm", 0x0E7B9D, "DBRecuringTarget10CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDDE, "DBRecuringContact1CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDDD, "DBRecuringContact2CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDDC, "DBRecuringContact3CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDDB, "DBRecuringContact4CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDDA, "DBRecuringContact5CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDD9, "DBRecuringContact6CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDD8, "DBRecuringContact7CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDD7, "DBRecuringContact8CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDD6, "DBRecuringContact9CrimeFaction" },
		{ "Skyrim.esm", 0x0EDDDF, "DBRecuringContact10CrimeFaction" },
		{ "Dawnguard.esm", 0x005E37, "DLC1VampireIntroEnemyFaction" },
		{ "Dragonborn.esm", 0x03D3AE, "DLC2RR01VelethAllyFaction" },
		{ "Dragonborn.esm", 0x02BC5D, "DLC2MiraakFaction" },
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
