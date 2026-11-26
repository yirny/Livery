#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

#include "TargetOrder.h"

namespace
{
	using TargetOrder::Candidate;
	using TargetOrder::Rank;
	using TargetOrder::Tier;

	Candidate Npc(Rank a_rank, Tier a_tier, float a_distance, bool a_dressed = false)
	{
		return { .rank = a_rank, .tier = a_tier, .dressed = a_dressed, .distance = a_distance };
	}
}

TEST_CASE("TargetOrder: the player, the actor opened on, then Full management before Save only", "[target-order]")
{
	const std::vector<Candidate> candidates{
		Npc(Rank::kSaveOnly, Tier::kFollowersAndSpouse, 10.0f),  // 0
		Npc(Rank::kFull, Tier::kOtherNpcs, 10.0f),               // 1
		{ .rank = Rank::kOpenedOn, .distance = 500.0f },         // 2
		{ .rank = Rank::kPlayer },                               // 3
	};
	CHECK(TargetOrder::Order(candidates, 10) == std::vector<std::size_t>{ 3, 2, 1, 0 });
}

TEST_CASE("TargetOrder: by tier, those Livery dresses first, then the nearest", "[target-order]")
{
	const std::vector<Candidate> candidates{
		Npc(Rank::kFull, Tier::kOtherNpcs, 50.0f),                 // 0
		Npc(Rank::kFull, Tier::kFriends, 300.0f),                  // 1
		Npc(Rank::kFull, Tier::kFriends, 200.0f, true),            // 2
		Npc(Rank::kFull, Tier::kFollowersAndSpouse, 900.0f),       // 3
		Npc(Rank::kFull, Tier::kFriends, 100.0f),                  // 4
		Npc(Rank::kFull, Tier::kFollowersAndSpouse, 950.0f, true)  // 5
	};
	CHECK(TargetOrder::Order(candidates, 10) == std::vector<std::size_t>{ 5, 3, 2, 4, 1, 0 });
}

TEST_CASE("TargetOrder: only the nearest other NPCs not dressed, counted for each access", "[target-order]")
{
	std::vector<Candidate> candidates;
	for (int i = 0; i < 4; ++i) {
		candidates.push_back(Npc(Rank::kFull, Tier::kOtherNpcs, 400.0f - 100.0f * static_cast<float>(i)));  // 0-3, nearest last
	}
	candidates.push_back(Npc(Rank::kFull, Tier::kOtherNpcs, 999.0f, true));  // 4: dressed, never cut
	candidates.push_back(Npc(Rank::kFull, Tier::kFriends, 999.0f));          // 5: a friend, never cut
	for (int i = 0; i < 3; ++i) {
		candidates.push_back(Npc(Rank::kSaveOnly, Tier::kOtherNpcs, 10.0f * static_cast<float>(i + 1)));  // 6-8
	}
	CHECK(TargetOrder::Order(candidates, 2) == std::vector<std::size_t>{ 5, 4, 3, 2, 6, 7 });
}

TEST_CASE("TargetOrder: far NPCs after the near ones, the nearest first, never cut", "[target-order]")
{
	const std::vector<Candidate> candidates{
		Npc(Rank::kFar, Tier::kFollowersAndSpouse, 9000.0f, true),  // 0
		Npc(Rank::kSaveOnly, Tier::kOtherNpcs, 3000.0f),            // 1
		Npc(Rank::kFar, Tier::kOtherNpcs, 5000.0f),                 // 2: not dressed, not cut
		Npc(Rank::kFar, Tier::kFriends, 7000.0f, true),             // 3
		Npc(Rank::kFull, Tier::kOtherNpcs, 4000.0f),                // 4
	};
	CHECK(TargetOrder::Order(candidates, 0) == std::vector<std::size_t>{ 2, 3, 0 });
	CHECK(TargetOrder::Order(candidates, 1) == std::vector<std::size_t>{ 4, 1, 2, 3, 0 });
}

TEST_CASE("TargetOrder: NPCs without 3D last, as found", "[target-order]")
{
	const std::vector<Candidate> candidates{
		Npc(Rank::kAway, Tier::kOtherNpcs, 9000.0f, true),         // 0
		Npc(Rank::kFar, Tier::kOtherNpcs, 8000.0f, true),          // 1
		Npc(Rank::kAway, Tier::kFollowersAndSpouse, 10.0f, true),  // 2: its distance is not read
		{ .rank = Rank::kPlayer },                                 // 3
	};
	CHECK(TargetOrder::Order(candidates, 0) == std::vector<std::size_t>{ 3, 1, 0, 2 });
}

TEST_CASE("TargetOrder: equal ones keep their order", "[target-order]")
{
	const std::vector<Candidate> candidates{
		Npc(Rank::kFull, Tier::kFriends, 100.0f),  // 0
		Npc(Rank::kFull, Tier::kFriends, 100.0f),  // 1
	};
	CHECK(TargetOrder::Order(candidates, 10) == std::vector<std::size_t>{ 0, 1 });
	CHECK(TargetOrder::Order({}, 10).empty());
}
