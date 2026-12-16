// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Situations.h"

#include <optional>
#include <string>
#include <vector>

// Who the NPC groups dress (docs/npc-groups.md §5, §6): an NPC whose 3D loads is judged once
// against the groups that can dress, and one who fits wears the fitting groups' merged rows as
// a member (Assignments::DressMember); a member who fits none any more, or whose cell detaches
// while they are not a follower, is released. The cell-attach, cell-detach and 3D-load events
// queue the NPCs, and the situation poll resumes what a busy moment left waiting; every 2
// seconds it also has the loaded NPCs swept for one not judged yet, since the events do not get
// everyone judged (an NPC who walks in through a load door on their own). While nobody is a
// member and NPC groups are off or no group can dress, the events return at once and nothing is
// swept.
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
	// now are judged again; with NPC groups off, the members among them are released. A hold
	// stays. Queues an SKSE task. Any thread.
	void OnSettingsChanged();

	// An outfit left the library or its layer flag changed: the NPCs loaded now are judged again,
	// members merged anew, so they wear what the groups' rows give without it, or are released.
	// Queues an SKSE task. Any thread.
	void OnOutfitsChanged();

	// A write to groups.json or group-rows.json took (GroupStore's writes): which groups can dress
	// is read anew, and the NPCs loaded now are judged again. Queues an SKSE task. Any thread.
	void OnGroupsChanged();

	// NPC `a_id` waits to be judged as an event would have them (Resume): the window that showed
	// them closed or turned to another target, and may have left them assigned by hand no more.
	// One still assigned by hand is skipped then; 0 and the player are not judged.
	// Contract: game thread.
	void Reconsider(RE::FormID a_id);

	// Has the loaded NPCs not judged since they loaded wait too when a sweep is due (SweepDue),
	// releases the members whose cell detached, then judges who still waits, on screen and
	// nearer first (Situations::DressPriority), up to the first NPC dressed or released; returns
	// whether one was, false at once when nobody waits.
	// Contract: game thread; the situation poll calls it, so the game is not paused or loading
	// and the window is closed.
	bool Resume();

	// False only while no NPC waits for Resume: the situation poll's thread queues no task for
	// them then. Any thread; no lock, allocation or log.
	bool AnyWaiting();

	// Whether Resume would sweep the loaded NPCs now: the last sweep is 2 seconds old, and
	// someone is a member or a group can dress with NPC groups on. The situation poll's thread
	// queues its task for it. Any thread; no lock, allocation or log.
	bool SweepDue();

	// The key of the group of `a_groups` (a member's, Assignments::MemberGroups) that gives row
	// `a_row` its base, or its layer with `a_layer`, as their rows are merged
	// (GroupMerge::FindGiver); nullopt for none. Read from group-rows.json as it is now: rows edited
	// while the window is open are merged anew for the members only after it closes.
	// Contract: game thread.
	std::optional<std::string> FindGiver(const std::vector<std::string>& a_groups, Situations::Situation a_row, bool a_layer);
}
