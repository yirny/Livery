// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants   - the player's reference, Current Follower's faction
//   State       - the hold, whether any group can dress, the NPCs the events queued (any
//                 thread) and those waiting for their turn (game thread)
//   Judging     - who can be a member, the groups they fit, their merged rows; dressing or
//                 releasing them, and releasing the members whose cell detached
//   Tasks       - the queued NPCs' turn, and the reading anew after a load, a settings change
//                 or a change of the library's outfits
//   Event sinks - TESCellAttachDetachEvent, TESObjectLoadedEvent
//   API         - RegisterSinks / Hold / OnGameLoaded / OnSettingsChanged / OnOutfitsChanged /
//                 Reconsider / Resume / FindGiver
#include "PCH.h"

#include "GroupMembers.h"

#include "Assignments.h"
#include "CaptureWindow.h"
#include "GroupFactions.h"
#include "GroupMerge.h"
#include "GroupRules.h"
#include "GroupStore.h"
#include "GroupTable.h"
#include "Library.h"
#include "OutfitPreview.h"
#include "OutfitRows.h"
#include "Settings.h"
#include "SituationStore.h"
#include "Situations.h"

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	// --- Constants ------------------------------------------------------------

	// Skyrim.esm always loads at index 00, so the player's reference is always 0x14.
	constexpr RE::FormID kPlayerRef = 0x14;

	// Current Follower's FormID (GroupFactions::kCurrentFollower), a Skyrim.esm faction as well.
	static_assert(GroupFactions::kCurrentFollower.plugin == "Skyrim.esm");
	constexpr RE::FormID kCurrentFollower = GroupFactions::kCurrentFollower.localID;

	// --- State ----------------------------------------------------------------

	// Contract: the thread that sends the two events is not documented, so the sinks read only
	// the atomics here (and Settings', Assignments::HasMembers) and touch g_pending under its
	// lock; everything else runs on the game thread, as SKSE tasks or from the situation poll.

	// Nobody is judged: no save is loaded yet, or everyone was released (GroupMembers::Hold).
	std::atomic<bool> g_held{ true };

	// Whether any group can dress (GroupTable::CanDress), as the last reading found (ReadGroups).
	std::atomic<bool> g_anyCanDress{ false };

	// Counts the holds and loads; the game thread forgets who waits when it moved (SyncEpoch).
	std::atomic<std::uint32_t> g_epoch{ 0 };

	// An NPC an event named: their cell detached, or it attached or their 3D loaded.
	struct Pending
	{
		RE::FormID id = 0;
		bool       detached = false;
	};

	std::mutex           g_pendingLock;
	std::vector<Pending> g_pending;              // queued by the sinks, not yet taken by a task
	std::atomic<bool>    g_taskQueued{ false };  // a task that takes g_pending is on its way

	// Whether an NPC may wait for Resume (g_waiting, g_leaving). Contract: written on the game
	// thread, set as an NPC is added and read anew as Process ends; never false while one waits,
	// since the situation poll's thread sleeps on it.
	std::atomic<bool> g_anyWaiting{ false };

	// Contract: game thread only.
	std::uint32_t           g_seenEpoch = 0;
	std::vector<RE::FormID> g_waiting;  // to judge, oldest first
	std::vector<RE::FormID> g_leaving;  // whose cell detached: a member among them is released
	// The members whose rows were merged from the groups since the last reading: a member the
	// co-save brought is merged once more, since the groups' files may have changed under them.
	std::vector<RE::FormID> g_merged;

	// Contract: game thread, before g_waiting, g_leaving or g_merged is read.
	void SyncEpoch()
	{
		if (const auto epoch = g_epoch.load(); epoch != g_seenEpoch) {
			g_seenEpoch = epoch;
			g_waiting.clear();
			g_leaving.clear();
			g_merged.clear();
		}
	}

	// --- Judging --------------------------------------------------------------

	// Who a group may dress: an adult humanoid NPC, alive, in the loaded world with their 3D.
	bool IsCandidate(RE::Actor& a_actor)
	{
		if (a_actor.IsPlayerRef() || !a_actor.IsHumanoid() || a_actor.IsChild() || a_actor.IsDead() || !a_actor.Is3DLoaded()) {
			return false;
		}
		const auto* cell = a_actor.GetParentCell();
		return cell && cell->IsAttached();
	}

	// The keys of the groups that can dress and fit them, in the list's order; none for a member
	// of a hostile faction while the hostile setting is off, whatever else they fit. Current
	// Follower holds for the player's teammate, not by the faction (GroupFactions::kCurrentFollower).
	std::vector<std::string> FittingGroups(RE::Actor& a_actor)
	{
		const auto inFaction = [&a_actor](std::uint32_t a_faction) {
			if (a_faction == kCurrentFollower) {
				return a_actor.IsPlayerTeammate();
			}
			const auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(a_faction);
			return faction && a_actor.IsInFaction(faction);
		};
		std::vector<std::string> fitting;
		const bool               hostile = Settings::HostileGroups();
		if (!hostile && std::ranges::any_of(GroupStore::HostileFactions(), inFaction)) {
			return fitting;
		}
		const auto* base = a_actor.GetActorBase();
		const bool  female = base && base->GetSex() == RE::SEX::kFemale;
		const auto* race = a_actor.GetRace();
		const auto  raceID = race ? race->GetFormID() : 0;
		const auto  level = a_actor.GetLevel();
		const auto& table = GroupStore::Table();
		for (const auto& entry : table.entries) {
			if (GroupTable::CanDress(table, entry, hostile) && GroupRules::Fits(entry.conditions, female, raceID, level, inFaction)) {
				fitting.push_back(entry.key);
			}
		}
		return fitting;
	}

	// The row a group's stored row is for (GroupMerge's `a_rowOf`): a situation this session has
	// and did not remove.
	std::optional<std::size_t> MergedRowOf(std::string_view a_key)
	{
		const auto situation = Situations::FromKey(a_key);
		return situation && !SituationStore::IsRemoved(*situation) ? std::optional{ OutfitRows::RowOf(*situation) } : std::nullopt;
	}

	// A row's outfit a member is dressed from: one in the library, or Nothing.
	bool InLibrary(std::uint32_t a_outfit)
	{
		return Library::IsKnown(a_outfit);
	}

	// The rows a member of `a_fitting` wears: the groups' rows for the situations this session
	// has and did not remove, the outfits gone from the library left out, and the picks their
	// random rows hold kept.
	OutfitRows::Rows MergedRows(RE::FormID a_actor, const std::vector<std::string>& a_fitting)
	{
		const auto choices = Assignments::ChoicesOf(a_actor);
		return GroupMerge::Merge(GroupStore::Table().rows, a_fitting, choices ? choices->rows : OutfitRows::Rows{}, MergedRowOf, Library::IsLayer, InLibrary);
	}

	// Judges one NPC: dresses them as a member of the groups they fit, or releases a member who
	// fits none now, every member while NPC groups are off. An NPC the user assigned by hand is
	// the user's. Returns whether they were dressed or released.
	// Contract: game thread; no preview is on and the window is closed (Process checks).
	bool Judge(RE::FormID a_id)
	{
		auto* actor = RE::TESForm::LookupByID<RE::Actor>(a_id);
		if (!actor || !IsCandidate(*actor)) {
			return false;
		}
		const auto member = Assignments::MemberGroups(a_id);
		if (member && member->empty()) {
			return false;
		}
		const bool on = Settings::NpcGroups();
		if (!on && !member) {
			return false;
		}
		auto       fitting = on ? FittingGroups(*actor) : std::vector<std::string>{};
		const auto merged = std::ranges::find(g_merged, a_id);
		if (member && *member == fitting && merged != g_merged.end()) {
			return false;
		}
		OutfitRows::Rows rows;
		if (!fitting.empty()) {
			rows = MergedRows(a_id, fitting);
			// The groups' outfits all left the library, or their situations this session.
			if (std::ranges::none_of(rows, [](const OutfitRows::Row& a_row) { return OutfitRows::HoldsAny(a_row); })) {
				fitting.clear();
			}
		}
		if (fitting.empty()) {
			if (merged != g_merged.end()) {
				g_merged.erase(merged);
			}
			if (!member || !Assignments::ReleaseMember(*actor)) {
				return false;
			}
			logger::info("Released {:08X}: {}", a_id, on ? "they fit no NPC group now" : "NPC groups are off");
			return true;
		}
		if (merged == g_merged.end()) {
			g_merged.push_back(a_id);
		}
		return Assignments::DressMember(*actor, std::move(fitting), rows);
	}

	// Releases the members whose cell detached, all in this one task: their 3D goes some seconds
	// later (docs/npc-groups.md §11 step 0), and one left for the poll could be out of reach by
	// then. A teammate (a follower) stays dressed: every door detaches their cell, and their 3D
	// loads in the next one.
	// Contract: game thread; no preview is on and the window is closed (Process checks).
	void ReleaseLeaving()
	{
		for (const auto id : std::exchange(g_leaving, {})) {
			const auto member = Assignments::MemberGroups(id);
			if (!member || member->empty()) {
				continue;  // not dressed by Livery, or the user's
			}
			auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!actor) {
				logger::warn("{:08X}, an NPC group's member, could not be found as their cell detached: they keep Livery's items until met again", id);
				continue;
			}
			if (actor->IsPlayerTeammate()) {
				continue;
			}
			std::erase(g_merged, id);
			if (Assignments::ReleaseMember(*actor)) {
				logger::info("Released {:08X}: their cell detached", id);
			}
		}
	}

	// Puts those waiting in Situations::DressPriority's order: on screen first, nearer first.
	// Contract: game thread.
	void SortWaiting()
	{
		if (g_waiting.size() < 2) {
			return;
		}
		std::vector<std::pair<std::pair<bool, float>, RE::FormID>> keyed;
		keyed.reserve(g_waiting.size());
		for (const auto id : g_waiting) {
			const auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
			// One not found is judged last, and dropped (Judge).
			keyed.emplace_back(actor ? Situations::DressPriority(*actor) : std::pair{ true, FLT_MAX }, id);
		}
		std::ranges::stable_sort(keyed, {}, &decltype(keyed)::value_type::first);
		std::ranges::transform(keyed, g_waiting.begin(), &decltype(keyed)::value_type::second);
	}

	// Releases the members whose cell detached, then judges who waits in SortWaiting's order, up
	// to the first NPC dressed or released, so a camp that loads at once is spread out; the rest
	// wait for Resume. Nothing while the window is open or a preview is on: the lists wait too.
	// Returns whether one waiting was dressed or released.
	// Contract: game thread.
	bool ProcessWaiting()
	{
		SyncEpoch();
		if (g_waiting.empty() && g_leaving.empty()) {
			return false;
		}
		if (g_held) {
			g_waiting.clear();
			g_leaving.clear();
			return false;
		}
		if (CaptureWindow::IsOpen() || OutfitPreview::IsActive()) {
			return false;
		}
		ReleaseLeaving();
		SortWaiting();
		std::size_t judged = 0;
		bool        dressed = false;
		while (!dressed && judged < g_waiting.size()) {
			dressed = Judge(g_waiting[judged++]);
		}
		g_waiting.erase(g_waiting.begin(), g_waiting.begin() + static_cast<std::ptrdiff_t>(judged));
		return dressed;
	}

	// Contract: game thread.
	bool Process()
	{
		const bool dressed = ProcessWaiting();
		g_anyWaiting = !g_waiting.empty() || !g_leaving.empty();
		return dressed;
	}

	// Contract: game thread, after SyncEpoch.
	void Wait(RE::FormID a_id)
	{
		if (std::ranges::find(g_waiting, a_id) == g_waiting.end()) {
			g_waiting.push_back(a_id);
		}
		g_anyWaiting = true;
	}

	// --- Tasks ----------------------------------------------------------------

	// The last event for an NPC wins: a member who steps out of reach and back before their turn
	// stays dressed, and one who leaves before they were judged is not dressed.
	// Contract: game thread (SKSE task), queued by the sinks.
	void TakePending()
	{
		g_taskQueued = false;
		std::vector<Pending> pending;
		{
			std::lock_guard lock{ g_pendingLock };
			pending.swap(g_pending);
		}
		SyncEpoch();
		for (const auto& [id, detached] : pending) {
			if (detached) {
				std::erase(g_waiting, id);
				if (std::ranges::find(g_leaving, id) == g_leaving.end()) {
					g_leaving.push_back(id);
				}
				g_anyWaiting = true;
			} else {
				std::erase(g_leaving, id);
				Wait(id);
			}
		}
		Process();
	}

	// Reads which groups can dress, and has everyone loaded now judged again, members merged
	// anew, or released while NPC groups are off. The judging itself is left to Resume: after a
	// load the game is not running yet.
	// Contract: game thread (SKSE task), after GroupStore::Load.
	void ReadGroups()
	{
		SyncEpoch();
		const auto& table = GroupStore::Table();
		const bool  hostile = Settings::HostileGroups();
		const auto  able = std::ranges::count_if(table.entries, [&table, hostile](const GroupTable::Entry& a_entry) { return GroupTable::CanDress(table, a_entry, hostile); });
		g_anyCanDress = able > 0;
		g_merged.clear();
		if (g_held) {
			return;
		}
		const bool on = Settings::NpcGroups();
		if (on) {
			logger::info("NPC groups: {} group(s) can dress", able);
		}
		auto* lists = RE::ProcessLists::GetSingleton();
		if (!lists || ((!on || able == 0) && !Assignments::HasMembers())) {
			return;
		}
		const auto waitAll = [](const RE::BSTArray<RE::ActorHandle>& a_handles) {
			for (const auto& handle : a_handles) {
				const auto actor = handle.get();
				if (actor && !actor->IsPlayerRef()) {
					Wait(actor->GetFormID());
				}
			}
		};
		waitAll(lists->highActorHandles);
		// An NPC further away may be in the middle-high process with their 3D loaded: it stays
		// loaded as they come nearer, so neither event names them again. One without 3D is
		// dropped by Judge (IsCandidate).
		waitAll(lists->middleHighActorHandles);
	}

	// --- Event sinks ----------------------------------------------------------

	// Whether the events have nothing to do: nobody to dress, and no member left to release (a
	// member stays while NPC groups are off until met again). Any thread; no lock, allocation or
	// log.
	bool IsIdle()
	{
		return g_held || !(Assignments::HasMembers() || (Settings::NpcGroups() && g_anyCanDress));
	}

	// Any thread. An NPC already queued keeps their place and takes the newer event (TakePending).
	void Queue(RE::FormID a_id, bool a_detached)
	{
		{
			std::lock_guard lock{ g_pendingLock };
			if (const auto queued = std::ranges::find(g_pending, a_id, &Pending::id); queued != g_pending.end()) {
				queued->detached = a_detached;
				return;
			}
			g_pending.push_back({ .id = a_id, .detached = a_detached });
		}
		if (!g_taskQueued.exchange(true)) {
			SKSE::GetTaskInterface()->AddTask(TakePending);
		}
	}

	class CellAttachSink final : public RE::BSTEventSink<RE::TESCellAttachDetachEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESCellAttachDetachEvent* a_event, RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
		{
			if (IsIdle() || !a_event || !a_event->reference || (!a_event->attached && !Assignments::HasMembers())) {
				return RE::BSEventNotifyControl::kContinue;
			}
			const auto& reference = *a_event->reference;
			if (reference.Is(RE::FormType::ActorCharacter) && reference.GetFormID() != kPlayerRef) {
				Queue(reference.GetFormID(), !a_event->attached);
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static CellAttachSink& Get()
		{
			static CellAttachSink sink;
			return sink;
		}
	};

	// The event names any reference whose 3D loads; Judge drops what is not an NPC.
	class LoadedSink final : public RE::BSTEventSink<RE::TESObjectLoadedEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
		{
			if (IsIdle() || !a_event || !a_event->loaded || a_event->formID == kPlayerRef) {
				return RE::BSEventNotifyControl::kContinue;
			}
			Queue(a_event->formID, false);
			return RE::BSEventNotifyControl::kContinue;
		}

		static LoadedSink& Get()
		{
			static LoadedSink sink;
			return sink;
		}
	};
}

namespace GroupMembers
{
	void RegisterSinks()
	{
		auto* events = RE::ScriptEventSourceHolder::GetSingleton();
		if (!events) {
			logger::error("Script event source missing: NPC groups dress nobody");
			return;
		}
		events->AddEventSink<RE::TESCellAttachDetachEvent>(&CellAttachSink::Get());
		events->AddEventSink<RE::TESObjectLoadedEvent>(&LoadedSink::Get());
	}

	void Hold()
	{
		g_held = true;
		++g_epoch;
		std::lock_guard lock{ g_pendingLock };
		g_pending.clear();
	}

	void OnGameLoaded()
	{
		++g_epoch;
		g_held = false;
		SKSE::GetTaskInterface()->AddTask(ReadGroups);
	}

	void OnSettingsChanged()
	{
		SKSE::GetTaskInterface()->AddTask(ReadGroups);
	}

	void OnOutfitsChanged()
	{
		SKSE::GetTaskInterface()->AddTask(ReadGroups);
	}

	void OnGroupsChanged()
	{
		SKSE::GetTaskInterface()->AddTask(ReadGroups);
	}

	void Reconsider(RE::FormID a_id)
	{
		if (a_id == 0 || a_id == kPlayerRef || IsIdle()) {
			return;
		}
		SyncEpoch();
		Wait(a_id);
	}

	bool Resume()
	{
		return Process();
	}

	bool AnyWaiting()
	{
		return g_anyWaiting;
	}

	std::optional<std::string> FindGiver(const std::vector<std::string>& a_groups, Situations::Situation a_row, bool a_layer)
	{
		return GroupMerge::FindGiver(GroupStore::Table().rows, a_groups, OutfitRows::RowOf(a_row), a_layer, MergedRowOf, Library::IsLayer, InLibrary);
	}
}
