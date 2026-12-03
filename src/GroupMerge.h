// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupTable.h"
#include "OutfitRows.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

// The rows a member of several NPC groups wears (docs/npc-groups.md §5): the groups' rows merged
// per row (the Default and each situation) and per kind (base, layer). The rules need no game, so
// the unit tests reach them; GroupMembers gives them the library and the situation registry.
namespace GroupMerge
{
	namespace Detail
	{
		// Gives `a_merged` the outfits of one kind (`a_layer`) of `a_source`, when it has any:
		// with random off the first one at the default chance, with random on all of them with
		// their chances; each leaves off the items it leaves off on `a_source`. Returns whether it
		// had one.
		template <class IsLayer>
		bool GiveKind(OutfitRows::Row& a_merged, const OutfitRows::Row& a_source, bool a_layer, IsLayer&& a_isLayer)
		{
			bool given = false;
			for (const auto outfit : a_source.outfits) {
				if (a_isLayer(outfit) != a_layer || std::ranges::find(a_merged.outfits, outfit) != a_merged.outfits.end()) {
					continue;
				}
				a_merged.outfits.push_back(outfit);
				OutfitRows::SetExcluded(a_merged, outfit, OutfitRows::ExcludedOf(a_source, outfit));
				given = true;
				if (!a_source.random) {
					break;
				}
				OutfitRows::SetChance(a_merged, outfit, OutfitRows::ChanceOf(a_source, outfit));
			}
			a_merged.random = a_merged.random || (given && a_source.random);
			return given;
		}

		// The first outfit of one kind on the row's list, or 0.
		template <class IsLayer>
		std::uint32_t FirstOf(const OutfitRows::Row& a_row, bool a_layer, IsLayer&& a_isLayer)
		{
			const auto found = std::ranges::find_if(a_row.outfits, [&](std::uint32_t a_outfit) { return a_isLayer(a_outfit) == a_layer; });
			return found != a_row.outfits.end() ? *found : 0;
		}
	}

	// The rows of someone who fits the groups `a_fitting` (their keys, in the list's order top to
	// bottom), from the groups' stored rows `a_rows`. For each row, the lowest group holding a base
	// there gives its base and the lowest holding a layer its layer, each kind's outfits with
	// their chances and the items they leave off there (OutfitRows::Row::excluded, as GroupStore
	// read them). A merged row is random when a row that gave it a kind is; a kind from a row
	// with random off is then its one outfit at the default chance, so it is always worn. With
	// random off the row wears the first base and the first layer; with random on it keeps the
	// picks of `a_previous` (the member's rows before) while they are still on its list. Outfits
	// `a_inLibrary` rejects are left out (OutfitRows::WithoutGone), and so are rows whose
	// situation `a_rowOf(key)` (the row's index, or nullopt) does not know.
	template <class RowOf, class IsLayer, class InLibrary>
	OutfitRows::Rows Merge(const std::vector<GroupTable::StoredRow>& a_rows, const std::vector<std::string>& a_fitting, const OutfitRows::Rows& a_previous,
		RowOf&& a_rowOf, IsLayer&& a_isLayer, InLibrary&& a_inLibrary)
	{
		OutfitRows::Rows                 merged;
		std::vector<std::array<bool, 2>> given;  // per row index: a base, a layer
		for (const auto& group : a_fitting | std::views::reverse) {
			for (const auto& stored : a_rows) {
				const std::optional<std::size_t> index = stored.group == group ? a_rowOf(stored.situation) : std::nullopt;
				if (!index) {
					continue;
				}
				const auto source = OutfitRows::WithoutGone(stored.row, a_inLibrary);
				if (given.size() <= *index) {
					given.resize(*index + 1);
				}
				for (const std::size_t kind : { std::size_t{ 0 }, std::size_t{ 1 } }) {
					const bool layer = kind == 1;
					if (!given[*index][kind] && Detail::FirstOf(source, layer, a_isLayer) != 0) {
						given[*index][kind] = Detail::GiveKind(merged[*index], source, layer, a_isLayer);
					}
				}
			}
		}
		for (std::size_t i = 0; i < merged.size(); ++i) {
			auto& row = merged[i];
			if (!row.random) {
				row.chosen = Detail::FirstOf(row, false, a_isLayer);
				row.chosenLayer = Detail::FirstOf(row, true, a_isLayer);
				continue;
			}
			const auto keeps = [&](std::uint32_t a_outfit, bool a_layer) {
				return a_outfit != 0 && a_isLayer(a_outfit) == a_layer && std::ranges::find(row.outfits, a_outfit) != row.outfits.end();
			};
			const auto& before = a_previous[i];
			row.chosen = keeps(before.chosen, false) ? before.chosen : 0;
			row.chosenLayer = keeps(before.chosenLayer, true) ? before.chosenLayer : 0;
		}
		return merged;
	}

	// The group of `a_fitting` that gives row `a_index` its outfits of one kind (`a_layer`) in
	// Merge's rows, with the same arguments: the lowest group holding one there; nullopt for none.
	template <class RowOf, class IsLayer, class InLibrary>
	std::optional<std::string> FindGiver(const std::vector<GroupTable::StoredRow>& a_rows, const std::vector<std::string>& a_fitting, std::size_t a_index, bool a_layer,
		RowOf&& a_rowOf, IsLayer&& a_isLayer, InLibrary&& a_inLibrary)
	{
		for (const auto& group : a_fitting | std::views::reverse) {
			for (const auto& stored : a_rows) {
				if (stored.group == group && a_rowOf(stored.situation) == a_index &&
					Detail::FirstOf(OutfitRows::WithoutGone(stored.row, a_inLibrary), a_layer, a_isLayer) != 0) {
					return group;
				}
			}
		}
		return std::nullopt;
	}
}
