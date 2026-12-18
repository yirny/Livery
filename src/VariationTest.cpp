// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Variations test mode; see VariationTest.h. An armor belongs to the plugin that defined it
// (GetFile(0)), as VariationRules::PluginOf tells by its FormID, so an override in another plugin
// changes nothing. The list file has one armor per line, tab-separated, in UTF-8 as the game's
// names are, rewritten at each start.
#include "PCH.h"

#include "VariationTest.h"

#include "ArmorInfo.h"
#include "Settings.h"
#include "Strings.h"
#include "Utils.h"
#include "VariationRules.h"

#include <format>
#include <fstream>
#include <string>
#include <string_view>

namespace
{
	// Contract: game thread; filled once by Load.
	std::vector<RE::TESObjectARMO*> g_held;

	// The listed plugin that defined `a_armor`, or nullptr for none of them.
	const std::string* ListedPluginOf(const RE::TESObjectARMO& a_armor, std::span<const std::string> a_plugins)
	{
		const auto* file = a_armor.IsDynamicForm() ? nullptr : a_armor.GetFile(0);
		if (!file) {
			return nullptr;
		}
		const auto found = std::ranges::find_if(a_plugins, [file](const std::string& a_plugin) { return ExampleMod::CaseInsensitiveEqual(a_plugin, file->GetFilename()); });
		return found != a_plugins.end() ? &*found : nullptr;
	}

	// Whether an outfit could hold `a_armor`: playable (PieceFile::ToPieces refuses the rest), named
	// and on a body slot.
	bool OutfitCouldHold(const RE::TESObjectARMO& a_armor)
	{
		const auto* name = a_armor.GetName();
		return (a_armor.formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) == 0 && name && *name && a_armor.GetSlotMask().underlying() != 0;
	}

	// `a_text` with its tabs and line breaks made spaces, for one cell of the list.
	std::string Cell(std::string_view a_text)
	{
		std::string cell{ a_text };
		for (auto& c : cell) {
			if (c == '\t' || c == '\r' || c == '\n') {
				c = ' ';
			}
		}
		return cell;
	}

	// The body slots of `a_armor` by number, lowest first ("32, 34").
	std::string SlotsText(const RE::TESObjectARMO& a_armor)
	{
		constexpr int kFirstSlot = 30;  // bit 0 is body slot 30
		const auto    mask = static_cast<std::uint32_t>(a_armor.GetSlotMask().underlying());
		std::string   text;
		for (int bit = 0; bit < 32; ++bit) {
			if ((mask >> bit) & 1u) {
				text += std::format("{}{}", text.empty() ? "" : ", ", kFirstSlot + bit);
			}
		}
		return text;
	}

	// The armor class of `a_armor`, in English.
	std::string_view ClassText(const RE::TESObjectARMO& a_armor)
	{
		switch (a_armor.GetArmorType()) {
		case RE::BIPED_MODEL::ArmorType::kLightArmor:
			return "Light";
		case RE::BIPED_MODEL::ArmorType::kHeavyArmor:
			return "Heavy";
		case RE::BIPED_MODEL::ArmorType::kClothing:
			return "Clothing";
		default:
			return "";
		}
	}

	// One line of the list: Plugin, FormID, Name, BaseName, Slots, Type, Playable, Enchantment,
	// Template, ArmorAddons, ArmorClass (the columns' header in Load).
	std::string ListLine(const RE::TESObjectARMO& a_armor, std::string_view a_plugin)
	{
		const auto* name = a_armor.GetName();
		const auto  shown = name ? std::string_view{ name } : std::string_view{};
		const auto  type = ArmorInfo::TypeOf(a_armor);
		const auto* enchantment = a_armor.formEnchanting ? a_armor.formEnchanting->GetName() : nullptr;
		std::string addons;
		for (const auto* addon : a_armor.armorAddons) {
			if (addon) {
				addons += std::format("{}{:08X}", addons.empty() ? "" : " ", addon->GetFormID());
			}
		}
		return std::format("{}\t{:08X}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\n", Cell(a_plugin), a_armor.GetFormID(), Cell(shown), Cell(VariationRules::BaseName(shown)),
			SlotsText(a_armor), type.name ? Strings::English(*type.name) : "",
			(a_armor.formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) == 0 ? "yes" : "no", Cell(enchantment ? enchantment : ""),
			a_armor.templateArmor ? std::format("{:08X}", a_armor.templateArmor->GetFormID()) : std::string{}, addons, ClassText(a_armor));
	}
}

namespace VariationTest
{
	void Load()
	{
		const auto plugins = Settings::VariationTestPlugins();
		auto*      dataHandler = RE::TESDataHandler::GetSingleton();
		if (plugins.empty() || !dataHandler) {
			return;
		}
		std::string              list = "Plugin\tFormID\tName\tBaseName\tSlots\tType\tPlayable\tEnchantment\tTemplate\tArmorAddons\tArmorClass\n";
		std::vector<std::size_t> listed(plugins.size(), 0);
		std::vector<std::size_t> held(plugins.size(), 0);
		for (auto* armor : dataHandler->GetFormArray<RE::TESObjectARMO>()) {
			const auto* plugin = armor ? ListedPluginOf(*armor, plugins) : nullptr;
			if (!plugin) {
				continue;
			}
			const auto index = static_cast<std::size_t>(plugin - plugins.data());
			list += ListLine(*armor, *plugin);
			++listed[index];
			if (OutfitCouldHold(*armor)) {
				g_held.push_back(armor);
				++held[index];
			}
		}
		for (std::size_t i = 0; i < plugins.size(); ++i) {
			if (!dataHandler->LookupLoadedModByName(plugins[i]) && !dataHandler->LookupLoadedLightModByName(plugins[i])) {
				logger::info("VariationTest: {} is not loaded", plugins[i]);
			} else {
				logger::info("VariationTest: {} defines {} armor, {} counted as held by an outfit", plugins[i], listed[i], held[i]);
			}
		}
		const auto dir = logger::log_directory();
		if (!dir) {
			logger::warn("VariationTest: no log folder, so no armor list written");
			return;
		}
		const auto    path = *dir / "LiveryArmorList.tsv";
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file << list;
		if (!file) {
			logger::warn("VariationTest: could not write {}", path.string());
			return;
		}
		logger::info("VariationTest: wrote the list of their armor to {}", path.string());
	}

	const std::vector<RE::TESObjectARMO*>& HeldArmor()
	{
		return g_held;
	}
}
