// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Which armor the Dress page's Variations lists beside an item ticked (docs/wardrobe-storage.md
// §8.6): armor that looks different, related by a collection or by the name of its look. The
// rules need no game, so the unit tests reach them; CaptureWindow.cpp applies them to the
// window's pieces, VariationWords.cpp reads each plugin's names.
namespace VariationRules
{
	// How an armor relates to one ticked, the closest first: the order Variations lists them in.
	enum class Relation
	{
		kCollection,    // in a collection with it
		kSameName,      // the same name, ASCII case ignored
		kSameBaseName,  // the same base name (BaseName), a word in it that tells (Detail::BaseNameTells)
		kWordsInOrder,  // the shorter base name's words in the longer's in order, the last the same, a strong one among them
		kSharedWords,   // from the same plugin and of the same armor class, sharing most of their strong words (Detail::SharesWords)
		kNone
	};

	// The name of an armor's look as the rules read it (ReadNames): the name of the armor it takes
	// its look from (its template), else its own, never one the player gave an item.
	struct Names
	{
		std::string              name;         // ASCII letters in lower case
		std::string              baseName;     // BaseName
		std::vector<std::string> words;        // Words of the whole name, in order
		std::vector<std::string> baseWords;    // Words of the base name, in order
		std::vector<std::string> frequent;     // those of `words` its plugin uses often (FrequentWords), ascending
		std::vector<std::string> strong;       // its strong words (ReadNames), ascending
		std::string              firstStrong;  // the first of `words` that is strong; "" for none
	};

	// An armor as the rules read it.
	struct Armor
	{
		std::uint32_t                  formID = 0;
		std::uint32_t                  slots = 0;        // its body slot mask
		std::uint32_t                  armorClass = 0;   // light, heavy or clothing, as the game numbers them
		std::span<const std::uint32_t> look;             // its ArmorAddons' FormIDs, ascending: armor with the same ones looks the same
		const Names*                   names = nullptr;  // nullptr relates through a collection only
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

		// The word a modifier follows too, a space on each side, ASCII case ignored ("Common Robes
		// with Scarf").
		inline constexpr std::string_view kWith = " with ";

		inline constexpr std::string_view kWideSpace = "\xE3\x80\x80";  // U+3000

		// What ends a word besides the bytes that are no part of one (Words): an en dash, a
		// full-width colon and a full-width space, in UTF-8.
		inline constexpr std::array<std::string_view, 3> kWideBreaks{ "\xE2\x80\x93", "\xEF\xBC\x9A", kWideSpace };

		// Words too common in armor names to relate two by: the parts' names, the words joining
		// others and the colours, ascending. One counts only where a name has nothing else (ReadNames).
		inline constexpr auto kCommonWords = std::to_array<std::string_view>({ "a", "amulet", "and", "armor", "armour", "black", "blue", "boot", "boots",
			"bracers", "brown", "cape", "circlet", "cloak", "clothes", "cuirass", "dark", "dress", "gauntlets", "glove", "gloves", "gold", "gray", "green",
			"grey", "hat", "helm", "helmet", "hood", "light", "mask", "necklace", "of", "outfit", "red", "ring", "robe", "robes", "shield", "shoe", "shoes",
			"silver", "the", "white", "with" });
		static_assert(std::ranges::is_sorted(kCommonWords));

		inline char Lower(char a_char)
		{
			return a_char >= 'A' && a_char <= 'Z' ? static_cast<char>(a_char - 'A' + 'a') : a_char;
		}

		inline bool Holds(std::span<const std::string> a_words, std::string_view a_word)
		{
			return std::ranges::find(a_words, a_word) != a_words.end();
		}

		inline bool Common(std::string_view a_word)
		{
			return std::ranges::binary_search(kCommonWords, a_word);
		}

		// `a_words` sorted, each once.
		inline void SortOnce(std::vector<std::string>& a_words)
		{
			std::ranges::sort(a_words);
			const auto repeated = std::ranges::unique(a_words);
			a_words.erase(repeated.begin(), repeated.end());
		}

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

	// A name without what tells one variant from another: the bracketed parts (Detail::kBrackets),
	// then what follows the first separator left (Detail::kSeparators, Detail::kWith), spaces trimmed and each
	// run of them (U+3000 too) made one, ASCII letters in lower case. "Cloak (Green)" and "Cloak
	// (Muted Yellow Green)" give "cloak", and a Japanese name with a colour in full-width brackets
	// gives the name alone. Empty when nothing is left, which matches nothing.
	inline std::string BaseName(std::string_view a_name)
	{
		// Brackets first: a separator inside them ("[CoS - Winter] Burlap Cloak") cuts nothing.
		const auto  whole = Detail::WithoutBrackets(a_name);
		std::size_t cut = whole.size();
		for (const auto separator : Detail::kSeparators) {
			cut = (std::min)(cut, whole.find(separator));
		}
		std::string lowered;
		for (const char c : whole) {
			lowered += Detail::Lower(c);
		}
		cut = (std::min)(cut, lowered.find(Detail::kWith));
		const auto  bare = std::string_view{ whole }.substr(0, cut);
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
			name += Detail::Lower(bare[at++]);
		}
		return name;
	}

	// The words of `a_name` the rules compare: its bracketed parts (Detail::kBrackets) left out,
	// split at each byte that is no ASCII letter, digit or apostrophe and at Detail::kWideBreaks,
	// ASCII letters in lower case. A byte past ASCII is part of a word, so a name in a language
	// without spaces is one word.
	inline std::vector<std::string> Words(std::string_view a_name)
	{
		auto text = Detail::WithoutBrackets(a_name);
		for (const auto mark : Detail::kWideBreaks) {
			for (auto at = text.find(mark); at != std::string::npos; at = text.find(mark, at + 1)) {
				text.replace(at, mark.size(), " ");
			}
		}
		std::vector<std::string> words;
		std::string              word;
		for (const char c : text) {
			const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '\'';
			if (letter || static_cast<unsigned char>(c) >= 0x80) {
				word += Detail::Lower(c);
			} else if (!word.empty()) {
				words.push_back(std::move(word));
				word.clear();
			}
		}
		if (!word.empty()) {
			words.push_back(std::move(word));
		}
		return words;
	}

	// The words in a fifth or more of `a_names` (Words, each name's once), ascending, for a plugin
	// with 20 or more of them, none for fewer: the words its own names share, as a plugin of
	// cloaks has "cloak" in most of them.
	inline std::vector<std::string> FrequentWords(std::span<const std::string> a_names)
	{
		constexpr std::size_t kFewestNames = 20;  // fewer tell no convention
		constexpr std::size_t kShareDivisor = 5;  // in a fifth of the names
		if (a_names.size() < kFewestNames) {
			return {};
		}
		std::map<std::string, std::size_t> counts;
		for (const auto& name : a_names) {
			auto words = Words(name);
			Detail::SortOnce(words);
			for (auto& word : words) {
				++counts[std::move(word)];
			}
		}
		std::vector<std::string> frequent;
		for (const auto& [word, count] : counts) {
			if (count * kShareDivisor >= a_names.size()) {
				frequent.push_back(word);
			}
		}
		return frequent;
	}

	// `a_name`, the name of an armor's look, as the rules read it; `a_frequent` holds words its
	// plugin uses often (FrequentWords). A strong word is in neither Detail::kCommonWords nor
	// `a_frequent`; a name with none takes its words not in kCommonWords, so "Cloak - Brown
	// Linen" from a plugin of linen cloaks keeps "linen".
	inline Names ReadNames(std::string_view a_name, std::span<const std::string> a_frequent)
	{
		Names names;
		for (const char c : a_name) {
			names.name += Detail::Lower(c);
		}
		names.baseName = BaseName(a_name);
		names.words = Words(a_name);
		names.baseWords = Words(names.baseName);
		std::ranges::copy_if(names.words, std::back_inserter(names.frequent), [a_frequent](const std::string& a_word) { return Detail::Holds(a_frequent, a_word); });
		Detail::SortOnce(names.frequent);
		std::ranges::copy_if(names.words, std::back_inserter(names.strong),
			[&names](const std::string& a_word) { return !Detail::Common(a_word) && !Detail::Holds(names.frequent, a_word); });
		if (names.strong.empty()) {
			std::ranges::copy_if(names.words, std::back_inserter(names.strong), [](const std::string& a_word) { return !Detail::Common(a_word); });
		}
		Detail::SortOnce(names.strong);
		const auto first = std::ranges::find_if(names.words, [&names](const std::string& a_word) { return std::ranges::binary_search(names.strong, a_word); });
		if (first != names.words.end()) {
			names.firstStrong = *first;
		}
		return names;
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

	namespace Detail
	{
		// Whether `a_word` tells nothing for the armor named `a_names`: a common word, or one its
		// plugin uses often.
		inline bool Weak(const Names& a_names, std::string_view a_word)
		{
			return Common(a_word) || Holds(a_names.frequent, a_word);
		}

		// Whether one of `a_words` is weak for neither armor.
		inline bool HasStrongWord(std::span<const std::string> a_words, const Names& a_one, const Names& a_other)
		{
			return std::ranges::any_of(a_words, [&](const std::string& a_word) { return !Weak(a_one, a_word) && !Weak(a_other, a_word); });
		}

		// Relation::kSameBaseName: whether the words of a base name two armors share tell enough: one
		// weak for neither, or, where each is weak for both, one that is no common word ("Common
		// Robes" in a plugin of common clothes, never "Cloak").
		inline bool BaseNameTells(std::span<const std::string> a_words, const Names& a_one, const Names& a_other)
		{
			if (HasStrongWord(a_words, a_one, a_other)) {
				return true;
			}
			const bool allWeak = std::ranges::all_of(a_words, [&](const std::string& a_word) { return Weak(a_one, a_word) && Weak(a_other, a_word); });
			return allWeak && std::ranges::any_of(a_words, [](const std::string& a_word) { return !Common(a_word); });
		}

		// Relation::kWordsInOrder: "Orcish Helmet" and "Orcish Crested Helmet", never "Steel
		// Helmet" and "Steel Wolf Skin Hood".
		inline bool WordsInOrder(const Names& a_one, const Names& a_other)
		{
			const bool  oneShorter = a_one.baseWords.size() < a_other.baseWords.size();
			const auto& shorter = oneShorter ? a_one.baseWords : a_other.baseWords;
			const auto& longer = oneShorter ? a_other.baseWords : a_one.baseWords;
			if (shorter.empty() || shorter.size() == longer.size() || shorter.back() != longer.back()) {
				return false;
			}
			std::size_t found = 0;
			for (const auto& word : longer) {
				if (found < shorter.size() && word == shorter[found]) {
					++found;
				}
			}
			return found == shorter.size() && HasStrongWord(shorter, a_one, a_other);
		}

		// Relation::kSharedWords: two thirds or more of the strong words of the one with fewer, or
		// half with the same first strong word ("Vagabond Crimson Armor" and "Vagabond Leather
		// Armor", never "Hedge Knight Helmet" and "Imperial Knight Helmet").
		inline bool SharesWords(const Names& a_one, const Names& a_other)
		{
			const auto fewer = (std::min)(a_one.strong.size(), a_other.strong.size());
			const auto shared = static_cast<std::size_t>(
				std::ranges::count_if(a_one.strong, [&a_other](const std::string& a_word) { return std::ranges::binary_search(a_other.strong, a_word); }));
			if (shared == 0) {
				return false;
			}
			return 3 * shared >= 2 * fewer || (2 * shared >= fewer && a_one.firstStrong == a_other.firstStrong);
		}
	}

	// How `a_other` relates to `a_base` (Relation); `a_sameCollection` tells whether a collection
	// holds both. It must share a body slot with it and look different. From another plugin only a
	// name, a base name or words in order relate it, as shared words there join unlike armor; so
	// they do across armor classes ("Leather Clothes" and "Leather Armor").
	inline Relation Relate(const Armor& a_base, const Armor& a_other, bool a_sameCollection)
	{
		const bool sameLook = a_base.look.empty() || a_other.look.empty() ? a_base.formID == a_other.formID : std::ranges::equal(a_base.look, a_other.look);
		if (sameLook || (a_base.slots & a_other.slots) == 0) {
			return Relation::kNone;
		}
		if (a_sameCollection) {
			return Relation::kCollection;
		}
		const auto plugin = PluginOf(a_base.formID);
		const auto otherPlugin = PluginOf(a_other.formID);
		if (!a_base.names || !a_other.names || !plugin || !otherPlugin) {
			return Relation::kNone;
		}
		const auto& base = *a_base.names;
		const auto& other = *a_other.names;
		if (!base.name.empty() && base.name == other.name) {
			return Relation::kSameName;
		}
		if (!base.baseName.empty() && base.baseName == other.baseName && Detail::BaseNameTells(base.baseWords, base, other)) {
			return Relation::kSameBaseName;
		}
		if (Detail::WordsInOrder(base, other)) {
			return Relation::kWordsInOrder;
		}
		if (plugin == otherPlugin && a_base.armorClass == a_other.armorClass && Detail::SharesWords(base, other)) {
			return Relation::kSharedWords;
		}
		return Relation::kNone;
	}
}
