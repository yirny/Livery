// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Keeps the outfit items of an NPC Livery dresses, their own or another mod's distributed outfit,
// from going on (docs/design.md §2, Keeping the outfit on), by hooking the call that puts those
// items on in the engine's worn-gear pass, the one SPID hooks for its distributed outfits. Skyrim
// VR and AE before 1.6.640 are not covered: Install() logs that and returns.
namespace OwnOutfitGuard
{
	// Called with an NPC once what they wear changed after the pass: the armor it put on them
	// that Livery keeps off came off, or Livery's pieces that had come off went on again.
	// Contract: game thread.
	using TakenOff = void (*)(RE::FormID a_actor);

	// The call is checked against its byte signature first; one that does not match is left alone.
	// Contract: call once at kDataLoaded. SPID hooks the same call at kPostLoad and its hook never
	// calls what it replaced, so this one has to go in after it, and calls it in turn.
	void Install(TakenOff a_takenOff);
}
