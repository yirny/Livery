// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

namespace RE
{
	class Actor;
	class TESObjectARMO;
}

// Dresses the captured character in a set of armor pieces while the capture
// window is open, and puts back exactly what they had (see OutfitPreview.cpp).
// Everyone is dressed through their inventory, as Tailor 3.0's player preview
// does; an NPC's outfit record is never touched. A piece shown on an NPC is
// locked while it is shown, and the locks Livery itself put on an assigned NPC
// are off for the preview and back on at End (Assignments).
//
// Contract: every function runs on the game thread (SKSE task). One preview at
// a time: Begin before SetPiece or Show; End or Abandon ends it. Children are
// refused before the window opens.
namespace OutfitPreview
{
	// Snapshots the character and dresses them in `pieces`. Returns "" when the
	// preview is on, or why it is off (shown over the greyed Live Preview tick).
	std::string Begin(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& pieces);

	// Adds or removes one piece of the current set (a tick in the window). Does
	// nothing without Begin.
	void SetPiece(RE::TESObjectARMO* armor, bool on);

	// Dresses them in exactly these pieces (an outfit selected on the outfit
	// pages). Does nothing without Begin.
	void Show(const std::vector<RE::TESObjectARMO*>& pieces);

	// After the engine's worn-gear pass on this NPC (OwnOutfitGuard), whose
	// best-armor step can put on armor the preview does not show (a hat the ticks
	// took off, their outfit boots): when the preview shows them, dresses them
	// in its pieces again, which takes that armor off. Returns whether the
	// preview shows them; false leaves them to Assignments.
	bool Reapply(RE::FormID actor);

	// Rebuilds the player's model once more when armor went on or came off in the frames after a
	// preview change rebuilt it: another mod answers the change with an equip the engine queues,
	// which that rebuild did not show (docs/design.md §6). Does nothing without such a change.
	// Contract: game thread, once a frame while the window is open (Overlay::Config::advance).
	void FollowLateEquips();

	// Puts back what Begin found, the same copies, so an NPC's pieces rolled from
	// leveled lists stay as rolled: the window closes or leaves the actor, Livery dresses them
	// with the window open, or the preview on a far target's actor in view goes off.
	// Does nothing without Begin. With `gameHalts` the game is about to freeze (Live Preview goes
	// off, the window turns to a target it shows with the preview off), so an NPC's model is
	// rebuilt now: the frozen game skips the actor update that would show what was put back.
	void End(bool gameHalts = false);

	// Drops the preview without dressing anyone: the world is about to be
	// replaced (kPreLoadGame, kNewGame), inventories included. Does nothing
	// without Begin.
	void Abandon();

	bool IsActive();

	// Whether the preview shows this NPC now (never the player), for OwnOutfitGuard: their
	// outfit items must not take the pieces shown off.
	// Contract: any thread; the only function here that is not game-thread only.
	bool IsPreviewedNpc(RE::FormID actor);
}
