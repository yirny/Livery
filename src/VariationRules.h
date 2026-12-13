// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Which armor the Dress page's Variations lists beside an item ticked (docs/wardrobe-storage.md
// §8.6). The rules need no game, so the unit tests reach them; CaptureWindow.cpp applies them to
// the window's pieces.
namespace VariationRules
{
	// How an armor relates to one ticked, the closest first: the order Variations lists them in.
	enum class Relation
	{
		kSameArmor,   // the armor itself: its other items (player enchantment, tempering, name)
		kCollection,  // in a collection with it, sharing a body slot
		kName,        // from the plugin that defined it, sharing a body slot, with the same base name (BaseName)
		kNone
	};

	// An armor as the rules read it.
	struct Armor
	{
		std::uint32_t    formID = 0;
		std::uint32_t    slots = 0;  // its body slot mask
		std::string_view baseName;   // BaseName of the armor's own name, never the one the player gave an item
	};

	namespace Detail
	{
		struct Bracket
		{
			std::string_view open;
			std::string_view close;
		};

		// (), [] and their full-width forms (U+FF08/FF09, U+FF3B/FF3D), and the lenticular
		// brackets (U+3010/3011), in UTF-8.
		inline constexpr std::array<Bracket, 5> kBrackets{ { { "(", ")" },
			{ "[", "]" },
			{ "\xEF\xBC\x88", "\xEF\xBC\x89" },
			{ "\xEF\xBC\xBB", "\xEF\xBC\xBD" },
			{ "\xE3\x80\x90", "\xE3\x80\x91" } } };

		// What a modifier follows: a hyphen, an en dash or a bar with a space on each side, a colon
		// with one after it, or a full-width colon (U+FF1A). A hyphen inside a word (Fur-Lined) is none.
		inline constexpr std::array<std::string_view, 5> kSeparators{ " - ", " \xE2\x80\x93 ", " | ", ": ", "\xEF\xBC\x9A" };

		inline constexpr std::string_view kWideSpace = "\xE3\x80\x80";  // U+3000

		// `a_text` without its bracketed parts, a bracket inside one of its own kind included; an
		// opening bracket never closed takes the rest with it.
		inline std::string WithoutBrackets(std::string_view a_text)
		{
			std::string kept;
			std::size_t at = 0;
			while (at < a_text.size()) {
				const Bracket* opened = nullptr;
				for (const auto& bracket : kBrackets) {
					if (a_text.substr(at).starts_with(bracket.open)) {
						opened = &bracket;
						break;
					}
				}
				if (!opened) {
					kept += a_text[at++];
					continue;
				}
				int depth = 0;
				while (at < a_text.size()) {
					const auto rest = a_text.substr(at);
					if (rest.starts_with(opened->open)) {
						++depth;
						at += opened->open.size();
					} else if (rest.starts_with(opened->close)) {
						at += opened->close.size();
						if (--depth == 0) {
							break;
						}
					} else {
						++at;
					}
				}
				kept += ' ';  // "Cloak(Green)Hood" keeps its words apart
			}
			return kept;
		}
	}

	// A name without what tells one variant from another: what follows the first separator
	// (Detail::kSeparators), then the bracketed parts (Detail::kBrackets), spaces trimmed and each
	// run of them (U+3000 too) made one, ASCII letters in lower case. "Cloak (Green)" and "Cloak
	// (Muted Yellow Green)" give "cloak", and a Japanese name with a colour in full-width brackets
	// gives the name alone. Empty when nothing is left, which matches nothing.
	inline std::string BaseName(std::string_view a_name)
	{
		std::size_t cut = a_name.size();
		for (const auto separator : Detail::kSeparators) {
			cut = (std::min)(cut, a_name.find(separator));
		}
		const auto  bare = Detail::WithoutBrackets(a_name.substr(0, cut));
		std::string name;
		bool        space = false;
		for (std::size_t at = 0; at < bare.size();) {
			if (bare[at] == ' ' || bare[at] == '\t') {
				space = true;
				++at;
				continue;
			}
			if (std::string_view(bare).substr(at).starts_with(Detail::kWideSpace)) {
				space = true;
				at += Detail::kWideSpace.size();
				continue;
			}
			if (space && !name.empty()) {
				name += ' ';
			}
			space = false;
			const char c = bare[at++];
			name += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
		}
		return name;
	}

	// The plugin that defined a form, by its FormID, which an override in another plugin keeps:
	// its load order index, or for a light plugin (FE) FE and its index among those; nullopt for a
	// form made in game (FF).
	inline std::optional<std::uint32_t> PluginOf(std::uint32_t a_formID)
	{
		const std::uint32_t index = a_formID >> 24;
		if (index == 0xFF) {
			return std::nullopt;
		}
		return index == 0xFE ? a_formID >> 12 : index;
	}

	// How `a_other` relates to `a_ticked` (Relation); `a_sameCollection` tells whether a collection
	// holds both. Another armor must share a body slot with it.
	inline Relation Relate(const Armor& a_ticked, const Armor& a_other, bool a_sameCollection)
	{
		if (a_ticked.formID == a_other.formID) {
			return Relation::kSameArmor;
		}
		if ((a_ticked.slots & a_other.slots) == 0) {
			return Relation::kNone;
		}
		if (a_sameCollection) {
			return Relation::kCollection;
		}
		const auto plugin = PluginOf(a_ticked.formID);
		if (plugin && plugin == PluginOf(a_other.formID) && !a_ticked.baseName.empty() && a_ticked.baseName == a_other.baseName) {
			return Relation::kName;
		}
		return Relation::kNone;
	}
}
