// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <tuple>
#include <vector>

// The order the window's target dropdown offers the actors in (docs/target-switching.md §3).
// The rules need no game, so the unit tests reach them; Plugin.cpp finds the actors.
namespace TargetOrder
{
	// Where an actor stands in the list, the first first.
	enum class Rank
	{
		kPlayer,
		kOpenedOn,  // the actor the window opened on
		kFull,      // a near NPC with Full management
		kSaveOnly,  // a near NPC with Save only
		kFar,       // a far NPC Livery dresses
		kAway       // an NPC Livery dresses whose 3D is not loaded
	};

	// The hotkey access tiers (Settings::AccessTier), in their order.
	enum class Tier
	{
		kFollowersAndSpouse,
		kFriends,
		kOtherNpcs
	};

	struct Candidate
	{
		Rank  rank = Rank::kFull;
		Tier  tier = Tier::kOtherNpcs;  // counts for kFull and kSaveOnly only
		bool  dressed = false;          // Livery dresses them by the user's assignment
		float distance = 0.0f;          // units from the player; not read for kAway
	};

	// Indices into `a_candidates` in the order offered: by rank, then within kFull and kSaveOnly
	// by tier, those Livery dresses first in each tier, then the nearest first; kFar the nearest
	// first alone; kAway as found; equal ones keep their order. Of the other NPCs Livery does not
	// dress only the `a_othersOffered` nearest are kept, counted apart for kFull and for kSaveOnly.
	inline std::vector<std::size_t> Order(std::span<const Candidate> a_candidates, std::size_t a_othersOffered)
	{
		std::vector<std::size_t> sorted(a_candidates.size());
		for (std::size_t i = 0; i < sorted.size(); ++i) {
			sorted[i] = i;
		}
		const auto key = [&](std::size_t a_index) {
			const auto& candidate = a_candidates[a_index];
			const bool  tiered = candidate.rank == Rank::kFull || candidate.rank == Rank::kSaveOnly;
			return std::tuple(candidate.rank, tiered ? candidate.tier : Tier::kFollowersAndSpouse, tiered && !candidate.dressed,
				candidate.rank == Rank::kAway ? 0.0f : candidate.distance);
		};
		std::ranges::stable_sort(sorted, [&](std::size_t a_left, std::size_t a_right) { return key(a_left) < key(a_right); });

		std::vector<std::size_t> offered;
		offered.reserve(sorted.size());
		std::size_t fullOthers = 0;
		std::size_t saveOnlyOthers = 0;
		for (const auto index : sorted) {
			const auto& candidate = a_candidates[index];
			const bool  npc = candidate.rank == Rank::kFull || candidate.rank == Rank::kSaveOnly;
			if (npc && candidate.tier == Tier::kOtherNpcs && !candidate.dressed) {
				auto& count = candidate.rank == Rank::kFull ? fullOthers : saveOnlyOthers;
				if (++count > a_othersOffered) {
					continue;
				}
			}
			offered.push_back(index);
		}
		return offered;
	}
}
