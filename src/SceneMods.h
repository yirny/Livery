// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace RE
{
	class Actor;
}

// The other mods that undress an actor for a while and dress them again themselves: an OStim NG
// scene, a Bathing in Skyrim or Dirt and Blood bath. While one of them has an actor, Livery leaves
// them as they are (docs/design.md §2, Other mods' scenes and baths). Each is told by a form that
// mod puts on the actor for that time; a mod not loaded is never found.
namespace SceneMods
{
	// Looks up those forms and logs which of the mods were found.
	// Contract: call once at kDataLoaded, when the plugins' forms resolve.
	void LoadForms();

	// The name of the mod that has the actor in a scene or a bath now, for the log; empty while
	// none has. Contract: game thread.
	std::string_view FindHoldingMod(const RE::Actor& a_actor);
}
