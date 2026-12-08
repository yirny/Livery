// SPDX-License-Identifier: GPL-3.0-or-later
//
// Other mods' scenes and baths, which Livery waits out; see SceneMods.h. Each form below is one
// that mod puts on the actor from before it undresses them until after it dresses them again, as
// read in its scripts (2026-12-08): OStim NG's source, Bathing in Skyrim Renewed 2.7.11's and Dirt
// and Blood 2.38's Papyrus. None of them undresses with prevent-equip.
#include "PCH.h"

#include "SceneMods.h"

namespace
{
	constexpr auto kOStim = "OStim"sv;
	constexpr auto kBathingInSkyrim = "Bathing in Skyrim"sv;
	constexpr auto kDirtAndBlood = "Dirt and Blood"sv;

	// OStim NG adds everyone in a scene, the player included, to this faction as it sets them up,
	// before it undresses them, and takes them out as it frees them (Core/ThreadActor.cpp,
	// Core/Core.cpp). Its scene package goes to NPCs only.
	RE::TESFaction* g_ostimScene = nullptr;
	// Bathing in Skyrim adds this spell as a bath starts (mzinBatheQuest.WashActor); its effect
	// undresses them, dresses them again and then removes it (mzinPlayBathingAnimation).
	RE::SpellItem* g_bathingInSkyrimBath = nullptr;
	// Dirt and Blood adds the bather to this list before it undresses them and takes them out after
	// it dresses them again (Dirty_BathingQuest.PlayBatheAnimation).
	RE::BGSListForm* g_dirtAndBloodBathers = nullptr;
}

namespace SceneMods
{
	void LoadForms()
	{
		auto* data = RE::TESDataHandler::GetSingleton();
		if (!data) {
			return;
		}
		constexpr RE::FormID kOStimExcitementFaction = 0xD93;
		constexpr RE::FormID kPlayBathingAnimation = 0x03D;  // mzinPlayBathingAnimation
		constexpr RE::FormID kBathingActors = 0xDC4;         // Dirty_BathingActors
		g_ostimScene = data->LookupForm<RE::TESFaction>(kOStimExcitementFaction, "OStim.esp"sv);
		g_bathingInSkyrimBath = data->LookupForm<RE::SpellItem>(kPlayBathingAnimation, "Bathing in Skyrim.esp"sv);
		g_dirtAndBloodBathers = data->LookupForm<RE::BGSListForm>(kBathingActors, "Dirt and Blood - Dynamic Visuals.esp"sv);

		std::string found;
		const auto  add = [&found](bool a_loaded, std::string_view a_mod) {
			if (a_loaded) {
				found += (found.empty() ? ""sv : ", "sv);
				found += a_mod;
			}
		};
		add(g_ostimScene, kOStim);
		add(g_bathingInSkyrimBath, kBathingInSkyrim);
		add(g_dirtAndBloodBathers, kDirtAndBlood);
		logger::info("Scenes and baths Livery waits out: {}", found.empty() ? "none of the mods it knows is loaded"sv : std::string_view{ found });
	}

	std::string_view FindHoldingMod(const RE::Actor& a_actor)
	{
		if (g_ostimScene && a_actor.IsInFaction(g_ostimScene)) {
			return kOStim;
		}
		if (g_bathingInSkyrimBath && a_actor.HasSpell(g_bathingInSkyrimBath)) {
			return kBathingInSkyrim;
		}
		if (g_dirtAndBloodBathers && g_dirtAndBloodBathers->HasForm(&a_actor)) {
			return kDirtAndBlood;
		}
		return {};
	}
}
