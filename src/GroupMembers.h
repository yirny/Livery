// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Who the NPC groups dress (docs/npc-groups.md §5, §6): an NPC whose 3D loads is judged once
// against the groups that can dress, and one who fits wears the fitting groups' merged rows as
// a member (Assignments::DressMember); a member who fits none any more is released. Nothing is
// polled: the cell-attach and 3D-load events queue the NPCs, and the situation poll resumes
// what a busy moment left waiting. While NPC groups are off, or no group can dress and nobody is
// a member, the events return at once.
namespace GroupMembers
{
	// Contract: call once at kDataLoaded, after GroupStore::Load.
	void RegisterSinks();

	// Nobody is judged from here until OnGameLoaded: the world is being replaced (kPreLoadGame),
	// or everyone was released (the uninstall step), whom no group may dress again in this
	// session. Whoever waited is forgotten. Any thread.
	void Hold();

	// A save was loaded or a new game began: the hold ends, and the NPCs already loaded are
	// judged. Queues an SKSE task. Any thread.
	void OnGameLoaded();

	// The NPC groups settings changed: which groups can dress is read anew, and the NPCs loaded
	// now are judged again. A hold stays. Queues an SKSE task. Any thread.
	void OnSettingsChanged();

	// Judges who still waits, up to the first NPC dressed or released; returns at once when nobody
	// does.
	// Contract: game thread; the situation poll calls it, so the game is not paused or loading.
	void Resume();
}
