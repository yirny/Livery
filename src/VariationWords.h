// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace RE
{
	class TESObjectARMO;
}

// The game's side of the Dress page's Variations rules (VariationRules, docs/wardrobe-storage.md
// §8.6): the name of an armor's look, and the words each plugin uses often in its armor's names.
namespace VariationWords
{
	// The name of the look of `a_armor`: that of the armor it takes its look from (its template),
	// else its own; "" for none.
	std::string LookName(const RE::TESObjectARMO& a_armor);

	// The words of `a_lookName` (VariationRules::Words) that the plugin defining `a_formID` uses
	// often in the names of its armor (VariationRules::FrequentWords), ascending.
	// Contract: game thread, after kDataLoaded; the first call reads the names of every armor once.
	std::vector<std::string> FrequentIn(std::uint32_t a_formID, std::string_view a_lookName);
}
