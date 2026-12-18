// SPDX-License-Identifier: GPL-3.0-or-later
//
// The words each plugin uses often in its armor's names; see VariationWords.h. An armor belongs to
// the plugin whose index its FormID holds (VariationRules::PluginOf), as Variations reads it.
#include "PCH.h"

#include "VariationWords.h"

#include "VariationRules.h"

#include <algorithm>
#include <unordered_map>

namespace
{
	// Contract: game thread; filled at the first FrequentIn, by VariationRules::PluginOf. A plugin
	// with no frequent word has no entry.
	std::unordered_map<std::uint32_t, std::vector<std::string>> g_frequent;
	bool                                                        g_read = false;

	// Whether `a_armor` counts toward its plugin's words: what an outfit could hold, playable
	// (PieceFile::ToPieces refuses the rest), named and on a body slot.
	bool CountsForWords(const RE::TESObjectARMO& a_armor)
	{
		const auto* name = a_armor.GetName();
		return (a_armor.formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) == 0 && name && *name && a_armor.GetSlotMask().underlying() != 0;
	}

	// Fills g_frequent from the look names of every armor that counts, once.
	void ReadPlugins()
	{
		g_read = true;
		auto* dataHandler = RE::TESDataHandler::GetSingleton();
		if (!dataHandler) {
			return;
		}
		std::unordered_map<std::uint32_t, std::vector<std::string>> names;
		for (const auto* armor : dataHandler->GetFormArray<RE::TESObjectARMO>()) {
			const auto plugin = armor && CountsForWords(*armor) ? VariationRules::PluginOf(armor->GetFormID()) : std::nullopt;
			if (plugin) {
				names[*plugin].push_back(VariationWords::LookName(*armor));
			}
		}
		for (const auto& [plugin, list] : names) {
			if (auto frequent = VariationRules::FrequentWords(list); !frequent.empty()) {
				g_frequent.emplace(plugin, std::move(frequent));
			}
		}
		logger::info("Variations: read the armor names of {} plugin(s), {} of them with words they use often", names.size(), g_frequent.size());
	}
}

namespace VariationWords
{
	std::string LookName(const RE::TESObjectARMO& a_armor)
	{
		const auto* look = a_armor.templateArmor ? a_armor.templateArmor->GetName() : nullptr;
		const auto* own = a_armor.GetName();
		return look && *look ? look : (own ? own : "");
	}

	std::vector<std::string> FrequentIn(std::uint32_t a_formID, std::string_view a_lookName)
	{
		if (!g_read) {
			ReadPlugins();
		}
		const auto plugin = VariationRules::PluginOf(a_formID);
		const auto found = plugin ? g_frequent.find(*plugin) : g_frequent.end();
		if (found == g_frequent.end()) {
			return {};
		}
		auto words = VariationRules::Words(a_lookName);
		std::erase_if(words, [&found](const std::string& a_word) { return !std::ranges::binary_search(found->second, a_word); });
		std::ranges::sort(words);
		const auto repeated = std::ranges::unique(words);
		words.erase(repeated.begin(), repeated.end());
		return words;
	}
}
