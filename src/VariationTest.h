// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

namespace RE
{
	class TESObjectARMO;
}

// A testing aid for the Dress page's Variations ([Debug] VariationTest, docs/DEVELOPMENT.md,
// docs/wardrobe-storage.md §8.6): the armor the plugins it lists define, counted as held by an
// outfit so the rules can be tried on real plugins, and a list of that armor written to a file.
// Writes nothing Livery reads.
namespace VariationTest
{
	// Reads the armor the listed plugins define, keeps the ones an outfit could hold (HeldArmor),
	// writes every one to LiveryArmorList.tsv beside Livery.log and logs the counts per plugin;
	// does nothing while [Debug] VariationTest lists none.
	// Contract: game thread, once, at kDataLoaded (the forms are loaded and Strings is).
	void Load();

	// The listed plugins' armor an outfit could hold: playable, named, on a body slot; empty while
	// [Debug] VariationTest lists none. Contract: game thread, after Load.
	const std::vector<RE::TESObjectARMO*>& HeldArmor();
}
